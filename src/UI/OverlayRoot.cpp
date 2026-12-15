#include "UI/Panels.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>

#include <imgui.h>

#include "UI/Layout.hpp"
#include "UI/Theme.hpp"

namespace e33::ui
{
namespace
{
void apply_font_scale(float scale)
{
#if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM >= 19200
    ImGui::GetStyle().FontScaleMain = scale;
#else
    ImGui::GetIO().FontGlobalScale = scale;
#endif
}

void set_mode(AppController& app, OverlayState& state, DisplayMode mode)
{
    auto& settings = app.settings();
    if (settings.display_mode == mode)
    {
        return;
    }
    // Leva a posição junto: o usuário encolhe a janela no lugar em que ela está.
    const auto pos = ImGui::GetWindowPos();
    state.has_anchor = true;
    state.anchor_x = pos.x;
    state.anchor_y = pos.y;
    settings.display_mode = mode;
    static_cast<void>(settings.save());
}

// Posiciona a janela do modo que acabou de abrir sobre a anterior. Chamar antes
// do Begin.
void place_from_anchor(OverlayState& state)
{
    if (state.has_anchor)
    {
        ImGui::SetNextWindowPos(ImVec2{state.anchor_x, state.anchor_y}, ImGuiCond_Always);
        state.has_anchor = false;
    }
}

void nudge_font(AppController& app, float delta)
{
    auto& settings = app.settings();
    settings.font_scale = std::clamp(std::round((settings.font_scale + delta) * 20.0f) / 20.0f,
                                     Settings::kMinFontScale, Settings::kMaxFontScale);
    static_cast<void>(settings.save());
}

// Botão pequeno em ouro, sem moldura: controle de janela, não de conteúdo.
bool chrome_button(const char* label, const char* tip)
{
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4{0, 0, 0, 0});
    ImGui::PushStyleColor(ImGuiCol_Text, theme::color::kGold);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
    const bool pressed = ImGui::SmallButton(label);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("%s", tip);
    }
    return pressed;
}

// Clique direito em qualquer ponto de qualquer modo: o jeito de voltar do Mini,
// que não tem espaço para botões.
void mode_context_menu(AppController& app, OverlayState& state)
{
    if (!ImGui::BeginPopupContextWindow("##modes"))
    {
        return;
    }
    const auto current = app.settings().display_mode;
    if (ImGui::MenuItem("Completo", nullptr, current == DisplayMode::Expanded))
    {
        set_mode(app, state, DisplayMode::Expanded);
    }
    if (ImGui::MenuItem("Resumo", nullptr, current == DisplayMode::Summary))
    {
        set_mode(app, state, DisplayMode::Summary);
    }
    if (ImGui::MenuItem("Mini (so o numero)", nullptr, current == DisplayMode::Mini))
    {
        set_mode(app, state, DisplayMode::Mini);
    }
    ImGui::Separator();
    if (ImGui::MenuItem("Fechar"))
    {
        state.open = false;
    }
    ImGui::EndPopup();
}

// Linha de controle de janela: tamanho da fonte e troca de modo, alinhados à
// direita. Some sozinha em janelas muito estreitas (o menu de contexto basta).
void draw_chrome(AppController& app, OverlayState& state, bool after_text)
{
    const auto mode = app.settings().display_mode;
    const char* const first = mode == DisplayMode::Expanded ? "Resumo" : "Completo";
    const DisplayMode first_mode =
        mode == DisplayMode::Expanded ? DisplayMode::Summary : DisplayMode::Expanded;

    const auto& style = ImGui::GetStyle();
    const float pad = style.FramePadding.x * 2.0f + style.ItemSpacing.x;
    const float width = ImGui::CalcTextSize("A-").x + ImGui::CalcTextSize("A+").x
                        + ImGui::CalcTextSize(first).x + ImGui::CalcTextSize("Mini").x
                        + pad * 4.0f;
    if (layout::avail() < width)
    {
        return;
    }

    const float x = ImGui::GetWindowContentRegionMax().x - width;
    if (after_text)
    {
        ImGui::SameLine(x);
    }
    else
    {
        ImGui::SetCursorPosX(x);
    }
    if (chrome_button("A-", "Diminuir o texto"))
    {
        nudge_font(app, -0.1f);
    }
    ImGui::SameLine();
    if (chrome_button("A+", "Aumentar o texto"))
    {
        nudge_font(app, 0.1f);
    }
    ImGui::SameLine();
    if (chrome_button(first, "Trocar de modo"))
    {
        set_mode(app, state, first_mode);
    }
    ImGui::SameLine();
    if (chrome_button("Mini", "So o numero de dano"))
    {
        set_mode(app, state, DisplayMode::Mini);
    }
}

// Mini: só o número pintado sobre o jogo, sem moldura nem fundo — como o dano
// aparece em combate. O ImGui só pede o mouse com o cursor sobre a janela,
// então fora dela o clique vai para o jogo.
void draw_mini(AppController& app, OverlayState& state)
{
    place_from_anchor(state);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    const bool visible =
        ImGui::Begin("##mini", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize
                         | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoScrollbar
                         | ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar();
    if (visible)
    {
        if (const auto damage = app.current_damage())
        {
            theme::hero(damage->expected(), "%.0f");
        }
        else
        {
            theme::text_dim("--");
        }
        ImGui::SameLine();
        if (chrome_button("+", "Expandir (ou clique direito)"))
        {
            set_mode(app, state, DisplayMode::Summary);
        }
        mode_context_menu(app, state);
    }
    ImGui::End();
}

// Resumo: o que se olha no meio de um combate — o número, a skill e a sugestão
// da última busca — sem as abas.
void draw_summary(AppController& app, OverlayState& state)
{
    place_from_anchor(state);
    ImGui::SetNextWindowBgAlpha(app.settings().opacity);
    ImGui::SetNextWindowPos(ImVec2{20.0f, 20.0f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2{ImGui::GetFontSize() * 17.0f, 0.0f},
                                        ImVec2{FLT_MAX, FLT_MAX});
    if (!ImGui::Begin("###summary", nullptr,
                      ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize
                          | ImGuiWindowFlags_NoFocusOnAppearing))
    {
        ImGui::End();
        return;
    }
    mode_context_menu(app, state);
    theme::backdrop();
    theme::title("Atelier", &state.open);
    draw_chrome(app, state, false);

    const auto& party = app.party();
    if (!party.characters.empty())
    {
        const auto index = app.selected_character();
        if (layout::begin_combo("Personagem", party.characters[index].name.c_str()))
        {
            for (std::size_t i = 0; i < party.characters.size(); ++i)
            {
                if (ImGui::Selectable(party.characters[i].name.c_str(), i == index))
                {
                    app.select_character(i);
                }
            }
            ImGui::EndCombo();
        }
    }
    else
    {
        theme::text_dim(party.error.empty() ? "Nenhum personagem lido." : party.error);
    }

    const auto* skill = app.data().find_skill(app.selected_skill());
    if (layout::begin_combo("Skill", skill != nullptr ? skill->name.c_str() : "(nenhuma)"))
    {
        for (const auto& option : app.data().skills())
        {
            if (ImGui::Selectable(option.name.c_str(), option.id == app.selected_skill()))
            {
                app.select_skill(option.id);
            }
        }
        ImGui::EndCombo();
    }

    theme::rule();

    const auto damage = app.current_damage();
    if (damage)
    {
        theme::hero(damage->expected(), "%.0f");
        theme::push_small_font();
        ImGui::TextDisabled("min %.0f  -  crit %.0f", damage->minimum(), damage->maximum());
        theme::pop_font();
    }
    else
    {
        theme::text_dim("Sem dano calculavel.");
    }

    // A sugestão da última busca, em uma linha: o suficiente para decidir se
    // vale abrir o Comparar.
    const auto& result = app.last_result();
    if (result && !result->top.empty() && damage)
    {
        const auto diff = app.diff_against_current(result->top.front());
        ImGui::TextColored(diff.delta() >= 0.0 ? theme::color::kVerdigris : theme::color::kBlood,
                           "Melhor build: %.0f (%+.1f%%)", diff.suggested_damage,
                           diff.delta_percent());
        if (!diff.empty() && theme::button("Ver o que trocar"))
        {
            state.selected_result = 0;
            state.active_tab = Tab::Compare;
            set_mode(app, state, DisplayMode::Expanded);
        }
    }

    auto& job = app.job();
    if (job.running())
    {
        ImGui::ProgressBar(static_cast<float>(job.progress()), ImVec2{-FLT_MIN, 0.0f});
        if (theme::button("Cancelar"))
        {
            app.cancel_optimization();
        }
    }
    else if (theme::button("Otimizar"))
    {
        app.start_optimization();
    }

    if (!app.load_report().ok())
    {
        ImGui::TextColored(theme::color::kBlood, "Dados incompletos.");
    }
    ImGui::End();
}
} // namespace

void draw_overlay(AppController& app, OverlayState& state)
{
    if (!state.open)
    {
        return;
    }

    apply_font_scale(app.settings().font_scale);

    switch (app.settings().display_mode)
    {
    case DisplayMode::Mini:
        draw_mini(app, state);
        return;
    case DisplayMode::Summary:
        draw_summary(app, state);
        return;
    case DisplayMode::Expanded:
        break;
    }

    place_from_anchor(state);
    ImGui::SetNextWindowBgAlpha(app.settings().opacity);
    ImGui::SetNextWindowPos(ImVec2{20.0f, 20.0f}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2{860.0f, 720.0f}, ImGuiCond_FirstUseEver);
    // Piso para o conteúdo não virar ilegível; teto na tela para a janela não
    // crescer além do que se alcança.
    const auto screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSizeConstraints(
        ImVec2{ImGui::GetFontSize() * 14.0f, ImGui::GetFontSize() * 10.0f},
        ImVec2{std::max(screen.x, 1.0f), std::max(screen.y, 1.0f)});
    // Sem a barra do ImGui: a placa de título é desenhada pelo tema, e a janela
    // continua arrastável por qualquer área vazia. Recolher virou o modo Mini.
    if (!ImGui::Begin("###expanded", nullptr, ImGuiWindowFlags_NoTitleBar))
    {
        ImGui::End();
        return;
    }
    mode_context_menu(app, state);

    theme::backdrop();
    theme::title("Atelier", &state.open);

    const bool has_subtitle = !layout::narrow();
    if (has_subtitle)
    {
        theme::push_small_font();
        theme::text_dim("pictos, luminas e o dano que eles rendem");
        theme::pop_font();
    }
    draw_chrome(app, state, has_subtitle);

    theme::rule();

    if (!app.load_report().ok())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::color::kBlood);
        ImGui::TextWrapped("Dados incompletos: os resultados estariam errados, nao so piores.");
        ImGui::PopStyleColor();
        theme::push_small_font();
        ImGui::PushTextWrapPos(0.0f);
        for (const auto& error : app.load_report().errors)
        {
            theme::text_dim(error);
        }
        ImGui::PopTextWrapPos();
        theme::pop_font();
        theme::rule();
    }

    if (!app.party().valid)
    {
        ImGui::PushStyleColor(ImGuiCol_Text, theme::color::kGold);
        ImGui::TextWrapped("Estado do jogo indisponivel: %s", app.party().error.c_str());
        ImGui::PopStyleColor();
        theme::rule();
    }

    static constexpr const char* kTabs[] = {"Build", "Otimizar", "Comparar", "Ajustes"};
    state.active_tab = static_cast<Tab>(
        theme::tab_bar(kTabs, 4, static_cast<int>(state.active_tab)));
    switch (state.active_tab)
    {
    case Tab::Optimize:
        draw_optimize_panel(app, state);
        break;
    case Tab::Compare:
        draw_compare_panel(app, state);
        break;
    case Tab::Settings:
        draw_settings_panel(app, state);
        break;
    case Tab::Build:
    case Tab::None:
        draw_build_panel(app, state);
        break;
    }

    theme::rule();
    theme::push_small_font();
    ImGui::PushTextWrapPos(0.0f);
    theme::text_dim(app.status_line());
    ImGui::PopTextWrapPos();
    theme::pop_font();

    ImGui::End();
}
} // namespace e33::ui
