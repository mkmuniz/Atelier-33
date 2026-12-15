#pragma once

#include <algorithm>
#include <cfloat>
#include <string>

#include <imgui.h>

// Layout que responde à largura da janela. O usuário redimensiona o overlay à
// vontade (ou o troca por um modo menor), então nada aqui assume 860 px.
//
// Os limites são em múltiplos do tamanho da fonte, não em pixels: com a escala
// da fonte em 2x (4K) a mesma janela em pixels é "estreita" para o conteúdo.
namespace e33::ui::layout
{
[[nodiscard]] inline float avail() { return ImGui::GetContentRegionAvail().x; }

// Abaixo disso as linhas "rótulo valor valor" empilham em vez de quebrar feio.
[[nodiscard]] inline bool narrow() { return avail() < ImGui::GetFontSize() * 26.0f; }

// Abaixo disso nem empilhar resolve: some o que é secundário.
[[nodiscard]] inline bool tiny() { return avail() < ImGui::GetFontSize() * 15.0f; }

// SameLine só se o próximo item cabe na linha; senão fica na de baixo.
inline void same_line_if_fits(float next_width)
{
    if (avail() > next_width + ImGui::GetStyle().ItemSpacing.x)
    {
        ImGui::SameLine();
    }
}

// Combo cujo rótulo acompanha a largura: ao lado quando cabe, em cima quando
// não, sempre com o campo ocupando o que sobra (até um máximo).
inline bool begin_combo(const char* label, const char* preview, float max_width = 0.0f)
{
    const float cap = max_width > 0.0f ? max_width : ImGui::GetFontSize() * 17.0f;
    if (narrow())
    {
        ImGui::TextUnformatted(label);
        ImGui::SetNextItemWidth(-FLT_MIN);
        return ImGui::BeginCombo((std::string{"##"} + label).c_str(), preview);
    }
    ImGui::SetNextItemWidth(std::min(cap, avail() * 0.62f));
    return ImGui::BeginCombo(label, preview);
}

// Largura de um campo avulso (slider, input): o preferido, limitado ao espaço.
inline void field_width(float preferred)
{
    ImGui::SetNextItemWidth(std::min(preferred, avail() * 0.62f));
}
} // namespace e33::ui::layout
