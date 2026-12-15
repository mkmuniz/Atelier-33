#pragma once

#include <cstddef>

namespace e33::ui
{
// Abas do modo completo, na ordem em que aparecem.
enum class Tab
{
    Build,
    Optimize,
    Compare,
    Settings,
    None
};

struct OverlayState
{
    bool open{false};
    int selected_result{0};
    bool show_breakdown{true};

    // Aba aberta no modo completo. Outro painel a troca diretamente (o resumo
    // leva ao Comparar).
    Tab active_tab{Tab::Build};

    // Ao trocar de modo a nova janela nasce onde a anterior estava, em vez de
    // voltar à posição da última vez que esse modo foi usado.
    bool has_anchor{false};
    float anchor_x{0.0f};
    float anchor_y{0.0f};
};
} // namespace e33::ui
