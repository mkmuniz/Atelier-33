#include <doctest/doctest.h>

#include <chrono>
#include <map>
#include <memory>
#include <thread>

#include "Core/AppController.hpp"
#include "Data/DataSync.hpp"
#include "Data/Sha256.hpp"
#include "Support/Json.hpp"
#include "TempDir.hpp"

using namespace e33;

namespace
{
// Servidor em memória: URL -> resposta. Conta os pedidos para provar que o
// "ja atualizado" não baixa as tabelas de novo.
class FakeTransport final : public IHttpTransport
{
public:
    std::map<std::string, HttpResponse> routes{};
    int requests{0};

    std::optional<HttpResponse> get(std::string_view url, std::size_t) override
    {
        ++requests;
        const auto it = routes.find(std::string{url});
        if (it == routes.end())
        {
            return std::nullopt;
        }
        return it->second;
    }
};

const std::map<std::string, std::string> kTables = {
    {"pictos.json", R"({"pictos": [{"id": "p1", "name": "Lame", "lumina_cost": 3,
                                    "stats": {"attack": 100}}]})"},
    {"luminas.json", R"({"luminas": [{"id": "l1", "name": "Forca", "cost": 4,
                                      "stats": {"damage_bonus": 0.25}}]})"},
    {"weapons.json", R"({"weapons": [{"id": "w1", "name": "Epee", "stats": {"attack": 250}}]})"},
    {"skills.json", R"({"skills": [{"id": "s1", "name": "Coup", "power": 1.0}]})"},
    {"enemies.json", R"({"enemies": [{"id": "e1", "name": "Sirene", "defense": 300}]})"},
    {"formula.json", R"({"global_scale": 1.0})"},
};

constexpr const char* kBase = "http://127.0.0.1:8787/v1";

std::string manifest_json(int revision, const std::map<std::string, std::string>& tables = kTables,
                          std::string_view version = "1.5.0")
{
    Json files = Json::array();
    for (const auto& [name, body] : tables)
    {
        files.push_back({{"name", name}, {"sha256", sha256_hex(body)}, {"size", body.size()}});
    }
    return Json{{"format", 1}, {"version", version}, {"revision", revision}, {"files", files}}
        .dump();
}

void publish(FakeTransport& http, int revision, const std::map<std::string, std::string>& tables = kTables)
{
    const std::string prefix = std::string{kBase} + "/versions/1.5.0/";
    http.routes[prefix + "manifest.json"] = {200, manifest_json(revision, tables)};
    for (const auto& [name, body] : tables)
    {
        http.routes[prefix + name] = {200, body};
    }
}
} // namespace

TEST_CASE("sha256 bate com os vetores conhecidos")
{
    CHECK(sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256_hex("abc")
          == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256_hex(std::string(1000, 'a'))
          == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");
}

TEST_CASE("so https, ou http de loopback")
{
    CHECK(is_allowed_api_url("https://api.example.com/v1"));
    CHECK(is_allowed_api_url("http://127.0.0.1:8787/v1"));
    CHECK(is_allowed_api_url("http://localhost/v1"));
    CHECK_FALSE(is_allowed_api_url("http://api.example.com/v1"));
    CHECK_FALSE(is_allowed_api_url("http://127.0.0.1.evil.com/v1"));
    CHECK_FALSE(is_allowed_api_url("http://localhost.evil.com"));
    CHECK_FALSE(is_allowed_api_url("http://localhost@evil.com/v1"));
    CHECK_FALSE(is_allowed_api_url("http://localhost:80@evil.com/v1"));
    CHECK_FALSE(is_allowed_api_url("http://localhost:/v1"));
    CHECK_FALSE(is_allowed_api_url("https://x/'; rm -rf ~; '"));
    CHECK_FALSE(is_allowed_api_url(""));
}

TEST_CASE("sincronizar baixa, valida e instala o cache")
{
    test::TempDir dir;
    FakeTransport http;
    publish(http, 1);

    const auto report = sync_game_data(http, kBase, "1.5.0", dir.file("cache"));
    REQUIRE(report.outcome == SyncReport::Outcome::Updated);
    CHECK(report.revision == 1);

    const auto resolved = resolve_data_dir(dir.path(), "1.5.0");
    CHECK(resolved == dir.file("cache") / "1.5.0");
    GameData data;
    CHECK(data.load(resolved).ok());
    CHECK(data.pictos().size() == 1);
    CHECK_FALSE(std::filesystem::exists(dir.file("cache") / "1.5.0.staging"));
}

TEST_CASE("mesma revisao nao baixa as tabelas de novo")
{
    test::TempDir dir;
    FakeTransport http;
    publish(http, 1);
    REQUIRE(sync_game_data(http, kBase, "1.5.0", dir.file("cache")).outcome
            == SyncReport::Outcome::Updated);

    http.requests = 0;
    CHECK(sync_game_data(http, kBase, "1.5.0", dir.file("cache")).outcome
          == SyncReport::Outcome::UpToDate);
    CHECK(http.requests == 1); // só o manifesto
}

TEST_CASE("arquivo adulterado nao entra no cache e o anterior fica")
{
    test::TempDir dir;
    FakeTransport http;
    publish(http, 1);
    REQUIRE(sync_game_data(http, kBase, "1.5.0", dir.file("cache")).outcome
            == SyncReport::Outcome::Updated);

    publish(http, 2);
    http.routes[std::string{kBase} + "/versions/1.5.0/pictos.json"].body = R"({"pictos": []})";
    const auto report = sync_game_data(http, kBase, "1.5.0", dir.file("cache"));
    CHECK(report.outcome == SyncReport::Outcome::Failed);

    GameData data;
    REQUIRE(data.load(resolve_data_dir(dir.path(), "1.5.0")).ok());
    CHECK(data.pictos().size() == 1); // a revisão 1 continua valendo
}

TEST_CASE("queda no meio do download nao deixa cache pela metade")
{
    test::TempDir dir;
    FakeTransport http;
    publish(http, 1);
    http.routes.erase(std::string{kBase} + "/versions/1.5.0/enemies.json");

    CHECK(sync_game_data(http, kBase, "1.5.0", dir.file("cache")).outcome
          == SyncReport::Outcome::Failed);
    CHECK(resolve_data_dir(dir.path(), "1.5.0") == dir.file("data") / "1.5.0");
    CHECK_FALSE(std::filesystem::exists(dir.file("cache") / "1.5.0"));
}

TEST_CASE("manifesto de outra versao ou sem tabela e recusado")
{
    test::TempDir dir;
    FakeTransport http;
    publish(http, 1);
    http.routes[std::string{kBase} + "/versions/1.5.0/manifest.json"].body =
        manifest_json(1, kTables, "1.4.0");
    CHECK(sync_game_data(http, kBase, "1.5.0", dir.file("cache")).outcome
          == SyncReport::Outcome::Failed);

    auto partial = kTables;
    partial.erase("skills.json");
    publish(http, 1, partial);
    CHECK(sync_game_data(http, kBase, "1.5.0", dir.file("cache")).outcome
          == SyncReport::Outcome::Failed);
}

TEST_CASE("manifesto com campo de tipo errado falha sem lancar")
{
    // nlohmann::json::value() lança com tipo errado; numa thread de sync isso
    // derrubaria o jogo.
    test::TempDir dir;
    FakeTransport http;
    publish(http, 1);
    const auto manifest = std::string{kBase} + "/versions/1.5.0/manifest.json";
    for (const auto* body : {R"({"format": "1", "version": "1.5.0", "revision": 1, "files": []})",
                             R"({"format": 1, "version": 15, "revision": "2", "files": []})",
                             R"({"format": 1, "version": "1.5.0", "revision": 1,
                                 "files": [{"name": 5}, {"name": "pictos.json", "sha256": null}]})"})
    {
        http.routes[manifest].body = body;
        SyncReport report;
        CHECK_NOTHROW(report = sync_game_data(http, kBase, "1.5.0", dir.file("cache")));
        CHECK(report.outcome == SyncReport::Outcome::Failed);
    }
}

TEST_CASE("data_version que sai da pasta de cache e recusada")
{
    test::TempDir dir;
    std::filesystem::create_directories(dir.file("data/1.5.0"));
    REQUIRE(write_text_file_atomic(dir.file("data/1.5.0/pictos.json"), kTables.at("pictos.json")));
    FakeTransport http;
    publish(http, 1);
    for (const auto* version : {"../data/1.5.0", "..", "", ".hidden", "1.5/0", "a\\b"})
    {
        CHECK_FALSE(is_valid_data_version(version));
        CHECK(sync_game_data(http, kBase, version, dir.file("cache")).outcome
              == SyncReport::Outcome::Failed);
    }
    CHECK(http.requests == 0);
    CHECK(read_text_file(dir.file("data/1.5.0/pictos.json")).has_value());
    CHECK(is_valid_data_version("1.5.0"));
    CHECK(is_valid_data_version("1.5.0-beta_2"));

    Settings settings;
    REQUIRE(settings.apply_json(R"({"data_version": "../data/1.5.0"})"));
    CHECK(settings.data_version == "1.5.0");
}

TEST_CASE("sem rede, 404 e url insegura falham sem tocar no cache")
{
    test::TempDir dir;
    FakeTransport http;
    CHECK(sync_game_data(http, kBase, "1.5.0", dir.file("cache")).outcome
          == SyncReport::Outcome::Failed);

    http.routes[std::string{kBase} + "/versions/1.5.0/manifest.json"] = {404, ""};
    CHECK(sync_game_data(http, kBase, "1.5.0", dir.file("cache")).message.find("1.5.0")
          != std::string::npos);

    CHECK(sync_game_data(http, "http://evil.example/v1", "1.5.0", dir.file("cache")).outcome
          == SyncReport::Outcome::Failed);
}

TEST_CASE("controller usa os dados da API quando chegam, sem travar a abertura")
{
    test::TempDir dir;
    REQUIRE(write_text_file_atomic(dir.file("settings.json"),
                                   std::string{R"({"api_url": ")"} + kBase + R"("})"));
    auto http = std::make_shared<FakeTransport>();
    publish(*http, 1);

    AppController app{std::make_unique<MockPartySource>(PartySnapshot{})};
    app.set_transport(http);
    app.initialize(dir.path());
    // Sem dados locais: o mod abre incompleto e a API completa depois.
    CHECK_FALSE(app.load_report().ok());

    for (int i = 0; i < 400 && app.data().pictos().empty(); ++i)
    {
        app.tick(static_cast<double>(i));
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
    CHECK(app.data().pictos().size() == 1);
    CHECK(app.load_report().ok());
    CHECK(app.selected_skill() == "s1");
}

TEST_CASE("settings: modo de exibicao, opacidade e compat com compact_mode")
{
    Settings s;
    CHECK(s.display_mode == DisplayMode::Expanded);

    REQUIRE(s.apply_json(R"({"compact_mode": true})"));
    CHECK(s.display_mode == DisplayMode::Mini); // settings.json antigo

    REQUIRE(s.apply_json(R"({"display_mode": "summary", "opacity": 0.01})"));
    CHECK(s.display_mode == DisplayMode::Summary);
    CHECK(s.opacity == doctest::Approx(Settings::kMinOpacity)); // limitada

    REQUIRE(s.apply_json(R"({"display_mode": "lixo"})"));
    CHECK(s.display_mode == DisplayMode::Summary); // desconhecido não muda

    Settings round;
    REQUIRE(round.apply_json(s.to_json_string()));
    CHECK(round.display_mode == DisplayMode::Summary);
}
