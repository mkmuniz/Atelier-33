#include "UI/Panels.hpp"

#include <cstdio>

#include <imgui.h>

#include "UI/Layout.hpp"
#include "UI/Theme.hpp"

namespace e33::ui
{
void draw_settings_panel(AppController& app, OverlayState& state)
{
    auto& settings = app.settings();

    char hotkey[32]{};
    std::snprintf(hotkey, sizeof(hotkey), "%s", settings.hotkey.c_str());
    layout::field_width(ImGui::GetFontSize() * 7.0f);
    if (ImGui::InputText("Hotkey", hotkey, sizeof(hotkey)))
    {
        if (virtual_key_from_name(hotkey))
        {
            settings.hotkey = hotkey;
            static_cast<void>(settings.save());
        }
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("Evite J: e do Gramophone Everywhere.");
    ImGui::PopTextWrapPos();

    layout::field_width(ImGui::GetFontSize() * 13.0f);
    if (ImGui::SliderFloat("Escala da fonte", &settings.font_scale, Settings::kMinFontScale,
                           Settings::kMaxFontScale, "%.2fx"))
    {
        static_cast<void>(settings.save());
    }

    layout::field_width(ImGui::GetFontSize() * 13.0f);
    if (ImGui::SliderFloat("Opacidade do fundo", &settings.opacity, Settings::kMinOpacity, 1.0f,
                           "%.2f"))
    {
        static_cast<void>(settings.save());
    }

    // Os três modos também estão no clique direito e nos botões do topo; aqui
    // é o lugar de achar quando se perdeu o caminho de volta.
    const auto mode_label = [](DisplayMode mode) {
        switch (mode)
        {
        case DisplayMode::Expanded: return "Completo";
        case DisplayMode::Summary: return "Resumo";
        case DisplayMode::Mini: return "Mini (so o numero)";
        }
        return "";
    };
    if (layout::begin_combo("Tamanho do overlay", mode_label(settings.display_mode)))
    {
        for (const auto mode : {DisplayMode::Expanded, DisplayMode::Summary, DisplayMode::Mini})
        {
            if (ImGui::Selectable(mode_label(mode), mode == settings.display_mode))
            {
                settings.display_mode = mode;
                static_cast<void>(settings.save());
            }
        }
        ImGui::EndCombo();
    }
    if (theme::checkbox("Abrir o overlay ao iniciar", &settings.start_open))
    {
        static_cast<void>(settings.save());
    }
    if (theme::checkbox("Log verboso", &settings.verbose_log))
    {
        static_cast<void>(settings.save());
    }

    theme::rule();
    ImGui::Text("Dados: versao %s", app.data().version().c_str());
    ImGui::TextDisabled("%zu pictos, %zu luminas, %zu skills, %zu inimigos",
                        app.data().pictos().size(), app.data().luminas().size(),
                        app.data().skills().size(), app.data().enemies().size());

    // A taxa de erro da formula e o que separa "ferramenta" de "chute
    // bem-apresentado". Enquanto nao houver fixtures medidas, dizer isso.
    theme::rule();
    ImGui::TextWrapped("Coeficientes da formula: escala %.3f, expoente de ataque %.3f, "
                       "critico base x%.2f.",
                       app.coefficients().global_scale, app.coefficients().attack_exponent,
                       app.coefficients().crit_base);
    ImGui::TextColored(theme::color::kGold,
                       "Ainda nao calibrados contra dano medido em jogo (M4).");

    static_cast<void>(state);
}
} // namespace e33::ui
