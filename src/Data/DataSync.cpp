#include "Data/DataSync.hpp"

#include <algorithm>
#include <format>
#include <map>

#include "Data/GameData.hpp"
#include "Data/Sha256.hpp"
#include "Support/Json.hpp"
#include "Support/Log.hpp"

namespace e33
{
namespace
{
namespace fs = std::filesystem;

constexpr std::size_t kMaxManifestBytes = 64 * 1024;
constexpr std::size_t kMaxTableBytes = 8 * 1024 * 1024;

SyncReport failed(std::string message)
{
    SyncReport report;
    report.outcome = SyncReport::Outcome::Failed;
    report.message = std::move(message);
    return report;
}

struct RemoteFile
{
    std::string sha256{};
    std::size_t size{0};
};

struct Manifest
{
    int revision{0};
    std::map<std::string, RemoteFile> files{};
};

// Leitura sem exceção. O `value()` do nlohmann lança quando a chave existe com
// outro tipo, e o manifesto vem da rede: um tipo errado vira "campo ausente".
std::string string_field(const Json& object, const char* key)
{
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

long long int_field(const Json& object, const char* key)
{
    const auto it = object.find(key);
    return it != object.end() && it->is_number_integer() ? it->get<long long>() : 0;
}

// nullopt + motivo. Exige versão igual à pedida: um servidor que responde com
// outra versão está desalinhado, e misturar tabelas de versões do jogo
// diferentes é o erro silencioso que este mod existe para não cometer.
std::optional<Manifest> parse_manifest(std::string_view text, std::string_view version,
                                       std::string& why)
{
    const auto root = parse_json(text);
    if (!root || !root->is_object())
    {
        why = "manifesto nao e JSON";
        return std::nullopt;
    }
    if (int_field(*root, "format") != 1)
    {
        why = "formato de manifesto nao suportado";
        return std::nullopt;
    }
    if (string_field(*root, "version") != version)
    {
        why = "manifesto de outra versao do jogo";
        return std::nullopt;
    }

    Manifest manifest;
    manifest.revision = static_cast<int>(int_field(*root, "revision"));
    const auto files = root->find("files");
    if (manifest.revision <= 0 || files == root->end() || !files->is_array())
    {
        why = "manifesto sem revision ou files";
        return std::nullopt;
    }
    for (const auto& entry : *files)
    {
        if (!entry.is_object())
        {
            continue;
        }
        const auto name = string_field(entry, "name");
        // Só nomes conhecidos: nada de "../" vindo do servidor.
        if (std::ranges::find(kDataFiles, name) == std::end(kDataFiles))
        {
            continue;
        }
        const auto size = int_field(entry, "size");
        manifest.files[name] = RemoteFile{string_field(entry, "sha256"),
                                          static_cast<std::size_t>(std::max<long long>(size, 0))};
    }
    for (const auto required : kDataFiles)
    {
        const auto it = manifest.files.find(std::string{required});
        if (it == manifest.files.end() || it->second.sha256.size() != 64)
        {
            why = std::format("manifesto sem {}", required);
            return std::nullopt;
        }
    }
    return manifest;
}

int cached_revision(const fs::path& dir)
{
    const auto text = read_text_file(dir / "manifest.json");
    if (!text)
    {
        return 0;
    }
    const auto root = parse_json(*text);
    return root && root->is_object() ? static_cast<int>(int_field(*root, "revision")) : 0;
}

// Sem pasta, sem permissão ou antivírus no meio: tudo vira "incompleto", e o
// mod cai nos dados que acompanham o zip em vez de lançar.
bool cache_is_complete(const fs::path& dir)
{
    const auto present = [&](const fs::path& file) {
        std::error_code ec;
        return fs::exists(file, ec) && !ec;
    };
    return std::ranges::all_of(kDataFiles, [&](std::string_view name) {
        return present(dir / std::string{name});
    }) && present(dir / "manifest.json");
}

SyncReport sync_unchecked(IHttpTransport& http, std::string_view base_url,
                          std::string_view version, const fs::path& cache_dir)
{
    if (!is_valid_data_version(version))
    {
        return failed("data_version invalida");
    }
    if (!is_allowed_api_url(base_url))
    {
        return failed("api_url precisa ser https (ou http local)");
    }
    while (base_url.ends_with('/'))
    {
        base_url.remove_suffix(1);
    }
    const auto prefix = std::format("{}/versions/{}", base_url, version);

    const auto manifest_response = http.get(prefix + "/manifest.json", kMaxManifestBytes);
    if (!manifest_response)
    {
        return failed("sem conexao com a API");
    }
    if (manifest_response->status == 404)
    {
        return failed(std::format("a API nao tem dados da versao {}", version));
    }
    if (manifest_response->status != 200)
    {
        return failed(std::format("API respondeu HTTP {}", manifest_response->status));
    }

    std::string why;
    const auto manifest = parse_manifest(manifest_response->body, version, why);
    if (!manifest)
    {
        return failed(why);
    }

    const auto live = cache_dir / std::string{version};
    if (cache_is_complete(live) && cached_revision(live) == manifest->revision)
    {
        SyncReport report;
        report.outcome = SyncReport::Outcome::UpToDate;
        report.revision = manifest->revision;
        report.message = std::format("dados {} ja na revisao {}", version, manifest->revision);
        return report;
    }

    const auto staging = cache_dir / (std::string{version} + ".staging");
    std::error_code ec;
    fs::remove_all(staging, ec);
    fs::create_directories(staging, ec);
    if (ec)
    {
        return failed("nao foi possivel criar a pasta de cache");
    }

    for (const auto& [name, expected] : manifest->files)
    {
        const auto response = http.get(prefix + "/" + name, kMaxTableBytes);
        if (!response || response->status != 200)
        {
            fs::remove_all(staging, ec);
            return failed(std::format("falha ao baixar {}", name));
        }
        if ((expected.size != 0 && response->body.size() != expected.size)
            || sha256_hex(response->body) != expected.sha256)
        {
            fs::remove_all(staging, ec);
            return failed(std::format("{} nao confere com o manifesto", name));
        }
        if (!write_text_file_atomic(staging / name, response->body))
        {
            fs::remove_all(staging, ec);
            return failed(std::format("nao foi possivel gravar {}", name));
        }
    }

    // Conferir o hash prova que o arquivo é o que o servidor publicou, não que
    // ele serve para o mod. Carregar de verdade pega o servidor publicando uma
    // tabela vazia ou num formato que o mod não entende.
    GameData probe;
    const auto loaded = probe.load(staging);
    if (!loaded.ok() || loaded.pictos == 0 || loaded.skills == 0)
    {
        fs::remove_all(staging, ec);
        return failed(loaded.ok() ? "tabelas baixadas estao vazias" : loaded.errors.front());
    }

    // Só grava o manifesto depois de tudo validado: é ele que marca o cache
    // como completo.
    if (!write_text_file_atomic(staging / "manifest.json", manifest_response->body))
    {
        fs::remove_all(staging, ec);
        return failed("nao foi possivel gravar o manifesto");
    }

    const auto old = cache_dir / (std::string{version} + ".old");
    fs::remove_all(old, ec);
    if (fs::exists(live, ec))
    {
        fs::rename(live, old, ec);
        if (ec)
        {
            fs::remove_all(staging, ec);
            return failed("nao foi possivel substituir o cache anterior");
        }
    }
    fs::rename(staging, live, ec);
    if (ec)
    {
        // Devolve o cache anterior: melhor dado velho completo do que nenhum.
        std::error_code ignored;
        fs::rename(old, live, ignored);
        return failed("nao foi possivel instalar o novo cache");
    }
    fs::remove_all(old, ec);

    SyncReport report;
    report.outcome = SyncReport::Outcome::Updated;
    report.revision = manifest->revision;
    report.message = std::format("dados {} atualizados para a revisao {}", version,
                                 manifest->revision);
    log::info("{}", report.message);
    return report;
}
} // namespace

bool is_valid_data_version(std::string_view version)
{
    const auto plain = [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
               || c == '.' || c == '_' || c == '-';
    };
    return !version.empty() && version.size() <= 32 && plain(version.front())
           && version.front() != '.' && version.front() != '-' && version.front() != '_'
           && std::ranges::all_of(version, plain) && !version.contains("..");
}

SyncReport sync_game_data(IHttpTransport& http, std::string_view base_url,
                          std::string_view version, const fs::path& cache_dir)
{
    // Roda numa thread própria: uma exceção que escapasse daqui derrubaria o
    // jogo. Qualquer falha inesperada vira uma falha comum, com o cache intacto.
    try
    {
        return sync_unchecked(http, base_url, version, cache_dir);
    }
    catch (const std::exception& e)
    {
        return failed(std::format("erro inesperado: {}", e.what()));
    }
    catch (...)
    {
        return failed("erro inesperado");
    }
}

fs::path resolve_data_dir(const fs::path& mod_dir, std::string_view version)
{
    const auto cached = mod_dir / "cache" / std::string{version};
    if (is_valid_data_version(version) && cache_is_complete(cached))
    {
        return cached;
    }
    return mod_dir / "data" / std::string{version};
}
} // namespace e33
