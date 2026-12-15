#include "Data/HttpTransport.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <Windows.h>
#include <winhttp.h>
#endif

namespace e33
{
namespace
{
constexpr std::string_view kUserAgent = "Atelier33-Mod";
constexpr int kTimeoutMs = 10'000;

bool starts_with(std::string_view text, std::string_view prefix)
{
    return text.substr(0, prefix.size()) == prefix;
}

// Só caracteres de URL "comuns": a URL vem de um settings.json que o usuário
// edita, e no caminho do curl ela vira argumento de linha de comando.
bool url_chars_are_plain(std::string_view url)
{
    return std::ranges::all_of(url, [](unsigned char c) {
        return std::isalnum(c) != 0 || std::string_view{"-._~:/?&=%@+,"}.contains(
                                           static_cast<char>(c));
    });
}
// O host inteiro, não o começo da URL: "http://localhost.evil.com" e
// "http://localhost@evil.com" começam igual e vão para outro lugar.
bool is_loopback_http(std::string_view url)
{
    constexpr std::string_view scheme = "http://";
    if (!starts_with(url, scheme))
    {
        return false;
    }
    const auto rest = url.substr(scheme.size());
    const auto authority = rest.substr(0, rest.find_first_of("/?"));
    if (authority.contains('@'))
    {
        return false;
    }
    const auto colon = authority.find(':');
    const auto host = authority.substr(0, colon);
    if (host != "127.0.0.1" && host != "localhost")
    {
        return false;
    }
    if (colon == std::string_view::npos)
    {
        return true;
    }
    const auto port = authority.substr(colon + 1);
    return !port.empty() && port.size() <= 5
           && std::ranges::all_of(port, [](unsigned char c) { return std::isdigit(c) != 0; });
}
} // namespace

bool is_allowed_api_url(std::string_view url)
{
    if (!url_chars_are_plain(url))
    {
        return false;
    }
    if (starts_with(url, "https://"))
    {
        return url.size() > 8;
    }
    return is_loopback_http(url);
}

#if defined(_WIN32)

namespace
{
struct Handle
{
    HINTERNET h{nullptr};
    explicit Handle(HINTERNET handle) : h{handle} {}
    ~Handle()
    {
        if (h != nullptr)
        {
            WinHttpCloseHandle(h);
        }
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};

std::wstring widen(std::string_view text)
{
    if (text.empty())
    {
        return {};
    }
    const int n = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                      nullptr, 0);
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), n);
    return out;
}
} // namespace

std::optional<HttpResponse> SystemHttpTransport::get(std::string_view url, std::size_t max_bytes)
{
    if (!is_allowed_api_url(url))
    {
        return std::nullopt;
    }
    const auto wide_url = widen(url);

    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwSchemeLength = parts.dwHostNameLength = parts.dwUrlPathLength =
        parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(wide_url.c_str(), 0, 0, &parts))
    {
        return std::nullopt;
    }
    const std::wstring host{parts.lpszHostName, parts.dwHostNameLength};
    const std::wstring path = std::wstring{parts.lpszUrlPath, parts.dwUrlPathLength}
                              + std::wstring{parts.lpszExtraInfo, parts.dwExtraInfoLength};

    Handle session{WinHttpOpen(widen(kUserAgent).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                               WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
    if (session.h == nullptr)
    {
        return std::nullopt;
    }
    WinHttpSetTimeouts(session.h, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
    // Um redirecionamento levaria a outro host sem passar por is_allowed_api_url.
    DWORD redirects = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(session.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirects, sizeof(redirects));

    Handle connection{WinHttpConnect(session.h, host.c_str(), parts.nPort, 0)};
    if (connection.h == nullptr)
    {
        return std::nullopt;
    }
    const DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
    Handle request{WinHttpOpenRequest(connection.h, L"GET", path.c_str(), nullptr,
                                      WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags)};
    if (request.h == nullptr)
    {
        return std::nullopt;
    }
    if (!WinHttpSendRequest(request.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA,
                            0, 0, 0)
        || !WinHttpReceiveResponse(request.h, nullptr))
    {
        return std::nullopt;
    }

    DWORD status = 0;
    DWORD status_size = sizeof(status);
    if (!WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                             WINHTTP_NO_HEADER_INDEX))
    {
        return std::nullopt;
    }

    HttpResponse response;
    response.status = static_cast<int>(status);
    for (;;)
    {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request.h, &available))
        {
            return std::nullopt;
        }
        if (available == 0)
        {
            break;
        }
        if (response.body.size() + available > max_bytes)
        {
            return std::nullopt;
        }
        std::string chunk(available, '\0');
        DWORD read = 0;
        if (!WinHttpReadData(request.h, chunk.data(), available, &read))
        {
            return std::nullopt;
        }
        response.body.append(chunk, 0, read);
    }
    return response;
}

#else

std::optional<HttpResponse> SystemHttpTransport::get(std::string_view url, std::size_t max_bytes)
{
    if (!is_allowed_api_url(url))
    {
        return std::nullopt;
    }
    // curl existe em todo macOS/Linux de desenvolvimento. Aspas simples são
    // seguras aqui: a URL já passou pelo filtro de caracteres acima.
    const std::string command = "curl -sS --max-time 10 --max-filesize "
                                + std::to_string(max_bytes) + " -A " + std::string{kUserAgent}
                                + " -w '\\n%{http_code}' '" + std::string{url} + "' 2>/dev/null";
    FILE* pipe = popen(command.c_str(), "r");
    if (pipe == nullptr)
    {
        return std::nullopt;
    }
    std::string output;
    std::vector<char> buffer(8192);
    while (const auto n = std::fread(buffer.data(), 1, buffer.size(), pipe))
    {
        output.append(buffer.data(), n);
        if (output.size() > max_bytes + 16)
        {
            pclose(pipe);
            return std::nullopt;
        }
    }
    if (pclose(pipe) != 0)
    {
        return std::nullopt;
    }
    const auto split = output.rfind('\n');
    if (split == std::string::npos)
    {
        return std::nullopt;
    }
    HttpResponse response;
    response.status = std::atoi(output.c_str() + split + 1);
    response.body = output.substr(0, split);
    return response;
}

#endif
} // namespace e33
