#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace e33
{
// Quanto do overlay fica na tela. Cada modo é uma janela própria, com posição
// e tamanho lembrados, para o usuário ter o mini no canto e o completo no meio.
enum class DisplayMode
{
    Expanded,  // abas completas
    Summary,   // dano, troca de skill/alvo e a sugestão da última busca
    Mini       // só o número
};

[[nodiscard]] std::string_view display_mode_name(DisplayMode mode);
[[nodiscard]] DisplayMode next_smaller(DisplayMode mode);

// Preferências do mod. A mesma classe existe no Boss Music Swapper: as duas
// devem convergir para o e33-modkit quando ele existir.
struct Settings
{
    std::string hotkey{"F8"};     // padrão do plano; J é do Gramophone Everywhere
    float font_scale{1.0f};       // essencial em 4K
    bool verbose_log{false};
    bool start_open{false};
    DisplayMode display_mode{DisplayMode::Expanded};
    float opacity{0.92f};         // fundo das janelas: baixo = enxerga o jogo por trás
    bool include_unowned{false};  // considerar pictos ainda não obtidos
    std::string data_version{"1.5.0"};
    // Base da API das tabelas do jogo (docs/API.md). Vazio = só os dados que
    // acompanham o mod; o padrão é definido quando a API for publicada.
    std::string api_url{};
    bool auto_update{true};       // baixar as tabelas ao abrir o jogo

    static constexpr float kMinFontScale = 0.5f;
    static constexpr float kMaxFontScale = 3.0f;
    static constexpr float kMinOpacity = 0.25f;

    void load(std::filesystem::path path);
    [[nodiscard]] bool save() const;

    [[nodiscard]] std::string to_json_string() const;
    bool apply_json(std::string_view text);
    [[nodiscard]] std::optional<int> hotkey_virtual_key() const;
    [[nodiscard]] const std::filesystem::path& path() const { return m_path; }

private:
    void clamp_values();
    std::filesystem::path m_path{};
};

[[nodiscard]] std::optional<int> virtual_key_from_name(std::string_view name);
[[nodiscard]] std::string_view name_from_virtual_key(int vk);
} // namespace e33
