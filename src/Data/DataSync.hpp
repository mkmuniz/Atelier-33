#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "Data/HttpTransport.hpp"

namespace e33
{
struct SyncReport
{
    enum class Outcome
    {
        Updated,   // baixou e trocou o cache
        UpToDate,  // o cache já está na revisão do servidor
        Failed     // rede, manifesto ou arquivo inválido; o cache anterior ficou intacto
    };

    Outcome outcome{Outcome::Failed};
    int revision{0};
    std::string message{};
};

// Nomes que a API tem de servir para uma versão. Fixos de propósito: o nome
// vem do servidor e vira caminho de arquivo, então só entra o que é conhecido.
inline constexpr std::string_view kDataFiles[] = {"pictos.json", "luminas.json",
                                                   "weapons.json", "skills.json",
                                                   "enemies.json", "formula.json"};

// Versão do jogo vira nome de pasta (e de `.staging`/`.old`, que são apagadas):
// só letras, dígitos, '.', '_' e '-', começando por letra ou dígito, sem "..".
[[nodiscard]] bool is_valid_data_version(std::string_view version);

// Baixa as tabelas de `version` de `base_url` para `cache_dir/<version>/`.
//
// Contrato em docs/API.md. A troca é tudo-ou-nada: os arquivos são baixados e
// validados (tamanho, SHA-256, carregáveis) numa pasta de staging, e só então
// ela substitui o cache. Uma queda no meio do download nunca deixa tabelas
// pela metade. Não lança: qualquer erro volta como Outcome::Failed.
[[nodiscard]] SyncReport sync_game_data(IHttpTransport& http, std::string_view base_url,
                                        std::string_view version,
                                        const std::filesystem::path& cache_dir);

// Pasta que o jogo deve ler: o cache baixado, se houver um completo, senão a
// pasta que acompanha o mod.
[[nodiscard]] std::filesystem::path resolve_data_dir(const std::filesystem::path& mod_dir,
                                                     std::string_view version);
} // namespace e33
