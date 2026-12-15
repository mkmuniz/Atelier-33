#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace e33
{
struct HttpResponse
{
    int status{0};
    std::string body{};
};

// GET e nada mais: o mod só lê dados públicos e não envia nada do usuário.
// Atrás de uma interface para o teste da sincronização não precisar de rede.
class IHttpTransport
{
public:
    virtual ~IHttpTransport() = default;

    // nullopt = falha de rede (DNS, timeout, TLS) ou resposta maior que
    // `max_bytes`. Um status HTTP de erro NÃO é nullopt: vem em `status`.
    [[nodiscard]] virtual std::optional<HttpResponse> get(std::string_view url,
                                                          std::size_t max_bytes) = 0;
};

// Windows: WinHTTP, que já vem com o sistema e usa a pilha TLS dele.
// Outros SOs (só desenvolvimento, o jogo é Windows): delega para o `curl`.
class SystemHttpTransport final : public IHttpTransport
{
public:
    std::optional<HttpResponse> get(std::string_view url, std::size_t max_bytes) override;
};

// HTTPS sempre; HTTP só para loopback, para o servidor de desenvolvimento.
// Dados que alimentam um otimizador não podem viajar adulteráveis.
[[nodiscard]] bool is_allowed_api_url(std::string_view url);
} // namespace e33
