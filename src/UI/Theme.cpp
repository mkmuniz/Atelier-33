#include "UI/Theme.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

#include <imgui_internal.h>

#include "Support/Log.hpp"
#include "UI/Paint.hpp"

namespace e33::ui::theme
{
namespace
{
ImFont* g_display{nullptr};
ImFont* g_body{nullptr};
ImFont* g_small{nullptr};   // itálico quando a fonte existe: nota de margem

constexpr float kLetterSpacing = 2.5f;   // caixa alta sem espaçamento fica apertada
constexpr float kFleuronRadius = 3.5f;

ImU32 u32(const ImVec4& color)
{
    return ImGui::ColorConvertFloat4ToU32(color);
}

ImU32 u32(const ImVec4& color, float alpha)
{
    return ImGui::ColorConvertFloat4ToU32(ImVec4{color.x, color.y, color.z, color.w * alpha});
}

// Tudo que é medida fixa acompanha a escala da fonte: em 4K com fonte 2x um
// losango de 3 px some.
float unit()
{
    return ImGui::GetFontSize() / 17.0f;
}

void diamond(ImDrawList* draw, ImVec2 center, float radius, ImU32 fill)
{
    const ImVec2 points[4] = {
        ImVec2{center.x, center.y - radius},
        ImVec2{center.x + radius, center.y},
        ImVec2{center.x, center.y + radius},
        ImVec2{center.x - radius, center.y},
    };
    draw->AddConvexPolyFilled(points, 4, fill);
}

void diamond_outline(ImDrawList* draw, ImVec2 center, float radius, ImU32 line, float thickness)
{
    const ImVec2 points[4] = {
        ImVec2{center.x, center.y - radius},
        ImVec2{center.x + radius, center.y},
        ImVec2{center.x, center.y + radius},
        ImVec2{center.x - radius, center.y},
    };
    draw->AddPolyline(points, 4, line, ImDrawFlags_Closed, thickness);
}

// Fio que some numa ponta: ouro não acaba em corte seco, apaga.
void fading_line(ImDrawList* draw, ImVec2 solid_end, ImVec2 faded_end, ImU32 color)
{
    const ImU32 clear = color & ~IM_COL32_A_MASK;
    const float half = 0.5f;
    if (solid_end.x <= faded_end.x)
    {
        draw->AddRectFilledMultiColor(ImVec2{solid_end.x, solid_end.y - half},
                                      ImVec2{faded_end.x, faded_end.y + half}, color, clear,
                                      clear, color);
    }
    else
    {
        draw->AddRectFilledMultiColor(ImVec2{faded_end.x, faded_end.y - half},
                                      ImVec2{solid_end.x, solid_end.y + half}, clear, color,
                                      color, clear);
    }
}

float spaced_width(std::string_view text, float spacing)
{
    float width = 0.0f;
    for (const char raw : text)
    {
        const char glyph[2] = {
            static_cast<char>(std::toupper(static_cast<unsigned char>(raw))), '\0'};
        width += ImGui::CalcTextSize(glyph).x + spacing;
    }
    return width > 0.0f ? width - spacing : 0.0f;
}

// Caixa alta com espaçamento manual (o ImGui não tem letter-spacing) e um
// gradiente vertical: ouro metálico é claro em cima e fundo embaixo.
void spaced_text(ImDrawList* draw, ImVec2 pos, std::string_view text, float spacing, ImU32 top,
                 ImU32 bottom)
{
    const int first = draw->VtxBuffer.Size;
    float x = pos.x;
    for (const char raw : text)
    {
        const char glyph[2] = {
            static_cast<char>(std::toupper(static_cast<unsigned char>(raw))), '\0'};
        draw->AddText(ImVec2{x, pos.y}, IM_COL32_WHITE, glyph, glyph + 1);
        x += ImGui::CalcTextSize(glyph).x + spacing;
    }
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(
        draw, first, draw->VtxBuffer.Size, pos, ImVec2{pos.x, pos.y + ImGui::GetFontSize()},
        top, bottom);
}

// Metal: quase marfim no topo, ouro velho na base.
constexpr ImVec4 kMetalTop{0.980f, 0.925f, 0.745f, 1.00f};
constexpr ImVec4 kMetalBottom{0.722f, 0.561f, 0.239f, 1.00f};
} // namespace

void apply_style()
{
    auto& style = ImGui::GetStyle();

    // Quinas vivas em tudo: moldura da Belle Époque é esquadriada, e o raio
    // arredondado padrão do ImGui é o que mais denuncia "isto é um overlay".
    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 0.0f;
    style.PopupRounding = 0.0f;
    style.ScrollbarRounding = 0.0f;
    style.GrabRounding = 0.0f;
    style.TabRounding = 0.0f;

    style.WindowBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.PopupBorderSize = 1.0f;
    style.TabBorderSize = 0.0f;

    // Respiro generoso: a UI do jogo é espaçada, não densa.
    style.WindowPadding = ImVec2{16.0f, 14.0f};
    style.FramePadding = ImVec2{10.0f, 6.0f};
    style.CellPadding = ImVec2{10.0f, 6.0f};
    style.ItemSpacing = ImVec2{10.0f, 8.0f};
    style.ItemInnerSpacing = ImVec2{8.0f, 6.0f};
    style.IndentSpacing = 20.0f;
    style.ScrollbarSize = 10.0f;
    style.GrabMinSize = 10.0f;

    style.WindowTitleAlign = ImVec2{0.5f, 0.5f}; // título centrado, como placa

    auto* c = style.Colors;
    c[ImGuiCol_Text] = color::kBone;
    c[ImGuiCol_TextDisabled] = color::kAsh;
    c[ImGuiCol_WindowBg] = color::kVoid;
    c[ImGuiCol_ChildBg] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
    c[ImGuiCol_PopupBg] = color::kObsidian;

    c[ImGuiCol_Border] = color::kGoldDim;
    c[ImGuiCol_BorderShadow] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};

    c[ImGuiCol_FrameBg] = color::kMarble;
    c[ImGuiCol_FrameBgHovered] = color::kMarbleLit;
    c[ImGuiCol_FrameBgActive] = color::kMarbleLit;

    c[ImGuiCol_TitleBg] = color::kObsidian;
    c[ImGuiCol_TitleBgActive] = color::kObsidian;
    c[ImGuiCol_TitleBgCollapsed] = color::kVoid;
    c[ImGuiCol_MenuBarBg] = color::kObsidian;

    c[ImGuiCol_ScrollbarBg] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
    c[ImGuiCol_ScrollbarGrab] = color::kGoldDim;
    c[ImGuiCol_ScrollbarGrabHovered] = color::kGold;
    c[ImGuiCol_ScrollbarGrabActive] = color::kGoldBright;

    c[ImGuiCol_CheckMark] = color::kGold;
    c[ImGuiCol_SliderGrab] = color::kGold;
    c[ImGuiCol_SliderGrabActive] = color::kGoldBright;

    // Botão sem preenchimento: só a borda. O ouro entra no hover.
    c[ImGuiCol_Button] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
    c[ImGuiCol_ButtonHovered] = color::kGoldGhost;
    c[ImGuiCol_ButtonActive] = ImVec4{color::kGold.x, color::kGold.y, color::kGold.z, 0.32f};

    c[ImGuiCol_Header] = color::kGoldGhost;
    c[ImGuiCol_HeaderHovered] = ImVec4{color::kGold.x, color::kGold.y, color::kGold.z, 0.24f};
    c[ImGuiCol_HeaderActive] = ImVec4{color::kGold.x, color::kGold.y, color::kGold.z, 0.32f};

    c[ImGuiCol_Separator] = color::kGoldDim;
    c[ImGuiCol_SeparatorHovered] = color::kGold;
    c[ImGuiCol_SeparatorActive] = color::kGoldBright;

    c[ImGuiCol_ResizeGrip] = color::kGoldDim;
    c[ImGuiCol_ResizeGripHovered] = color::kGold;
    c[ImGuiCol_ResizeGripActive] = color::kGoldBright;

    // Aba ativa marcada por sublinhado em ouro (desenhado à mão), não por
    // retângulo preenchido: o ImGui preenchido parece software, não moldura.
    c[ImGuiCol_Tab] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
    c[ImGuiCol_TabHovered] = color::kGoldGhost;
    c[ImGuiCol_TabSelected] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
    c[ImGuiCol_TabDimmed] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
    c[ImGuiCol_TabDimmedSelected] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};

    c[ImGuiCol_TableHeaderBg] = color::kObsidian;
    c[ImGuiCol_TableBorderStrong] = color::kGoldDim;
    c[ImGuiCol_TableBorderLight] = ImVec4{color::kGoldDim.x, color::kGoldDim.y,
                                          color::kGoldDim.z, 0.45f};
    c[ImGuiCol_TableRowBg] = ImVec4{0.0f, 0.0f, 0.0f, 0.0f};
    c[ImGuiCol_TableRowBgAlt] = ImVec4{1.0f, 1.0f, 1.0f, 0.02f};

    c[ImGuiCol_PlotHistogram] = color::kGold;
    c[ImGuiCol_PlotHistogramHovered] = color::kGoldBright;
    c[ImGuiCol_TextSelectedBg] = color::kGoldGhost;
    c[ImGuiCol_NavCursor] = color::kGold;
}

bool load_fonts(const std::filesystem::path& assets_dir, float base_size)
{
    const auto regular = assets_dir / "fonts" / "EBGaramond.ttf";
    std::error_code ec;
    if (!std::filesystem::exists(regular, ec))
    {
        log::warn("fonte nao encontrada em {}; usando a fonte padrao do ImGui",
                  regular.string());
        return false;
    }

    auto& io = ImGui::GetIO();

    // Latin-1 e Latin Extended-A: os nomes do jogo sao franceses, e sem este
    // range "Sirène" sai como "Sirne". Foi o risco anotado quando o overlay
    // nasceu; a fonte propria e o que o resolve.
    static const ImWchar ranges[] = {
        0x0020, 0x00FF, // Latin basico + suplemento
        0x0100, 0x017F, // Latin Extended-A
        0x2010, 0x2027, // travessoes e aspas tipograficas
        0,
    };

    ImFontConfig config;
    config.OversampleH = 3; // serifa fina precisa de oversampling para nao sumir
    config.OversampleV = 2;
    config.PixelSnapH = false;

    const auto path = regular.string();
    g_body = io.Fonts->AddFontFromFileTTF(path.c_str(), base_size, &config, ranges);
    g_display = io.Fonts->AddFontFromFileTTF(path.c_str(), base_size * 1.35f, &config, ranges);
    // Notas em itálico, como legenda de gravura. Sem o arquivo, romano menor.
    const auto italic = assets_dir / "fonts" / "EBGaramond-Italic.ttf";
    const auto small_path = std::filesystem::exists(italic, ec) ? italic.string() : path;
    g_small = io.Fonts->AddFontFromFileTTF(small_path.c_str(), base_size * 0.90f, &config,
                                           ranges);

    if (g_body == nullptr)
    {
        log::warn("falha ao carregar {}", path);
        return false;
    }
    io.FontDefault = g_body;
    log::info("fonte carregada: {}", path);
    return true;
}

bool fonts_loaded()
{
    return g_body != nullptr;
}

void push_display_font()
{
    if (g_display != nullptr)
    {
        ImGui::PushFont(g_display);
    }
}

void push_small_font()
{
    if (g_small != nullptr)
    {
        ImGui::PushFont(g_small);
    }
}

void push_hero_font()
{
    // Fonte escalável (ImGui 1.92): o mesmo arquivo, bem maior. Com g_display
    // nulo cai na fonte padrão, ampliada.
    ImGui::PushFont(g_display, ImGui::GetStyle().FontSizeBase * 2.7f);
}

void pop_font()
{
    if (g_body != nullptr)
    {
        ImGui::PopFont();
    }
}

void backdrop()
{
    auto* draw = ImGui::GetWindowDrawList();
    const auto min = ImGui::GetWindowPos();
    const auto size = ImGui::GetWindowSize();
    const ImVec2 max{min.x + size.x, min.y + size.y};
    const float u = unit();

    // O fundo cobre a janela inteira, inclusive o padding: sem isto o clip do
    // conteúdo cortaria a moldura.
    draw->PushClipRect(min, max, false);

    // Luz de cima: sépia quente que morre no preto, como verniz sob uma lâmpada.
    const ImU32 warm = IM_COL32(74, 54, 26, 70);
    const ImU32 none = IM_COL32(74, 54, 26, 0);
    draw->AddRectFilledMultiColor(min, ImVec2{max.x, min.y + size.y * 0.55f}, warm, warm, none,
                                  none);

    paint::canvas(draw, min, max, u32(color::kBone, 0.055f));

    // Duas pinceladas largas e quase apagadas, uma atrás do título e outra
    // subindo do canto de baixo: os menus do jogo são tela com tinta, não
    // painel liso.
    paint::stroke(draw, ImVec2{min.x - size.x * 0.05f, min.y + 4.0f * u},
                  ImVec2{min.x + size.x * 0.80f, min.y + std::min(size.y * 0.30f, 150.0f * u)},
                  u32(color::kGold, 0.085f));
    paint::stroke(draw, ImVec2{max.x - size.x * 0.70f, max.y - std::min(size.y * 0.26f, 130.0f * u)},
                  ImVec2{max.x + size.x * 0.05f, max.y - 6.0f * u}, u32(color::kBone, 0.05f),
                  true);

    // Vinheta: as bordas afundam, o centro fica com a luz.
    const float edge = std::min(70.0f * u, std::min(size.x, size.y) * 0.25f);
    const ImU32 dark = IM_COL32(0, 0, 0, 120);
    const ImU32 clear = IM_COL32(0, 0, 0, 0);
    draw->AddRectFilledMultiColor(min, ImVec2{min.x + edge, max.y}, dark, clear, clear, dark);
    draw->AddRectFilledMultiColor(ImVec2{max.x - edge, min.y}, max, clear, dark, dark, clear);
    draw->AddRectFilledMultiColor(ImVec2{min.x, max.y - edge}, max, clear, clear, dark, dark);

    // Moldura: fio interno fino e cantoneiras em degrau, o motivo Art Déco das
    // molduras do jogo. O fio externo é a própria borda da janela.
    const float inset = 5.0f * u;
    const ImVec2 a{min.x + inset, min.y + inset};
    const ImVec2 b{max.x - inset, max.y - inset};
    draw->AddRect(a, b, u32(color::kGoldDim, 0.55f), 0.0f, 0, 1.0f);

    const float arm = std::min(26.0f * u, std::min(size.x, size.y) * 0.2f);
    const float step = 4.0f * u;
    const ImU32 gold = u32(color::kGold);
    const auto corner = [&](ImVec2 p, float sx, float sy) {
        // Haste longa na moldura, haste curta um degrau para dentro, e o
        // losango no encontro.
        draw->AddLine(p, ImVec2{p.x + sx * arm, p.y}, gold, 1.5f);
        draw->AddLine(p, ImVec2{p.x, p.y + sy * arm}, gold, 1.5f);
        const ImVec2 q{p.x + sx * step, p.y + sy * step};
        draw->AddLine(q, ImVec2{q.x + sx * arm * 0.5f, q.y}, u32(color::kGoldDim), 1.0f);
        draw->AddLine(q, ImVec2{q.x, q.y + sy * arm * 0.5f}, u32(color::kGoldDim), 1.0f);
        diamond(draw, p, 3.0f * u, u32(color::kGoldBright));
    };
    corner(a, 1.0f, 1.0f);
    corner(ImVec2{b.x, a.y}, -1.0f, 1.0f);
    corner(ImVec2{a.x, b.y}, 1.0f, -1.0f);
    corner(b, -1.0f, -1.0f);

    draw->PopClipRect();
}

void title(std::string_view text, bool* open)
{
    auto* draw = ImGui::GetWindowDrawList();
    push_display_font();
    const float u = unit();
    const float spacing = 5.0f * u;
    const float font = ImGui::GetFontSize();
    const float width = spaced_width(text, spacing);
    const auto origin = ImGui::GetCursorScreenPos();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float close = open != nullptr ? font : 0.0f;

    // Centrado na janela quando cabe; senão encosta à esquerda e o fio some.
    const float text_x = std::max(origin.x, origin.x + (avail - width) * 0.5f);
    spaced_text(draw, ImVec2{text_x, origin.y}, text, spacing, u32(kMetalTop),
                u32(kMetalBottom));
    pop_font();

    const float y = origin.y + font * 0.55f;
    const float gap = 12.0f * u;
    const ImU32 line = u32(color::kGold, 0.85f);
    if (text_x - gap > origin.x + gap)
    {
        fading_line(draw, ImVec2{text_x - gap, y}, ImVec2{origin.x, y}, line);
        diamond(draw, ImVec2{text_x - gap, y}, 2.5f * u, u32(color::kGoldBright));
    }
    const float right = origin.x + avail - close;
    if (text_x + width + gap < right - gap)
    {
        fading_line(draw, ImVec2{text_x + width + gap, y}, ImVec2{right, y}, line);
        diamond(draw, ImVec2{text_x + width + gap, y}, 2.5f * u, u32(color::kGoldBright));
    }

    if (open != nullptr)
    {
        ImGui::SetCursorScreenPos(ImVec2{origin.x + avail - close, origin.y});
        if (ImGui::InvisibleButton("##close", ImVec2{close, font}))
        {
            *open = false;
        }
        const bool hovered = ImGui::IsItemHovered();
        if (hovered)
        {
            ImGui::SetTooltip("Fechar");
        }
        const ImVec2 c{origin.x + avail - close * 0.5f, origin.y + font * 0.55f};
        const float r = 4.5f * u;
        const ImU32 ink = u32(hovered ? color::kGoldBright : color::kBoneDim);
        draw->AddLine(ImVec2{c.x - r, c.y - r}, ImVec2{c.x + r, c.y + r}, ink, 1.5f);
        draw->AddLine(ImVec2{c.x - r, c.y + r}, ImVec2{c.x + r, c.y - r}, ink, 1.5f);
        ImGui::SetCursorScreenPos(origin);
    }
    ImGui::Dummy(ImVec2{avail, font + 4.0f * u});
}

int tab_bar(const char* const* labels, int count, int active)
{
    auto* draw = ImGui::GetWindowDrawList();
    const float u = unit();
    const float spacing = 2.0f * u;
    const float pad_x = 14.0f * u;
    const float height = ImGui::GetFontSize() + 12.0f * u;
    int selected = active;

    for (int i = 0; i < count; ++i)
    {
        const std::string_view label{labels[i]};
        const float width = spaced_width(label, spacing) + pad_x * 2.0f;
        if (i > 0 && ImGui::GetContentRegionAvail().x > 0.0f)
        {
            // Mesma linha só se a aba cabe inteira; senão desce.
            ImGui::SameLine(0.0f, 2.0f * u);
            if (ImGui::GetContentRegionAvail().x < width)
            {
                ImGui::NewLine();
            }
        }

        const auto origin = ImGui::GetCursorScreenPos();
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##tab", ImVec2{width, height}))
        {
            selected = i;
        }
        ImGui::PopID();
        const bool hovered = ImGui::IsItemHovered();
        const bool on = i == active;

        if (on)
        {
            // A pincelada é a seleção do jogo: tinta por trás do texto.
            paint::stroke(draw, ImVec2{origin.x - 4.0f * u, origin.y + 1.0f * u},
                          ImVec2{origin.x + width + 10.0f * u, origin.y + height - 1.0f * u},
                          u32(color::kGold, 0.42f));
        }
        const ImVec2 text_pos{origin.x + pad_x, origin.y + 6.0f * u};
        if (on)
        {
            spaced_text(draw, text_pos, label, spacing, u32(color::kBone), u32(color::kBone));
        }
        else
        {
            const ImU32 ink = u32(hovered ? color::kGoldBright : color::kBoneDim);
            spaced_text(draw, text_pos, label, spacing, ink, ink);
        }
    }
    ImGui::Dummy(ImVec2{0.0f, 2.0f * u});
    return selected;
}

void heading(std::string_view text)
{
    auto* draw = ImGui::GetWindowDrawList();
    const auto origin = ImGui::GetCursorScreenPos();
    const float u = unit();
    const float font = ImGui::GetFontSize();
    const float spacing = kLetterSpacing * u;
    const float mark = 10.0f * u;

    diamond(draw, ImVec2{origin.x + 3.0f * u, origin.y + font * 0.55f}, 3.0f * u,
            u32(color::kGold));
    spaced_text(draw, ImVec2{origin.x + mark, origin.y}, text, spacing, u32(kMetalTop),
                u32(kMetalBottom));

    const float width = mark + spaced_width(text, spacing);
    ImGui::Dummy(ImVec2{width, font});

    // O fio só entra se o heading estiver sozinho na linha: desenhado aqui ele
    // atravessaria o que vier depois de um SameLine.
    const float avail = ImGui::GetContentRegionAvail().x;
    const float start = origin.x + width + 10.0f * u;
    const float end = origin.x + avail;
    if (end - start > 24.0f * u)
    {
        fading_line(draw, ImVec2{start, origin.y + font * 0.55f},
                    ImVec2{end, origin.y + font * 0.55f}, u32(color::kGoldDim, 0.8f));
    }
}

void rule(float fraction)
{
    auto* draw = ImGui::GetWindowDrawList();
    const float u = unit();
    const auto available = ImGui::GetContentRegionAvail().x;
    const auto width = available * std::clamp(fraction, 0.05f, 1.0f);
    const auto origin = ImGui::GetCursorScreenPos();
    const auto y = origin.y + 7.0f * u;
    const auto left = origin.x;
    const auto right = origin.x + width;
    const auto middle = (left + right) * 0.5f;
    const float r = kFleuronRadius * u;

    // Dois fios que somem nas pontas, losango ao centro ladeado por dois
    // menores: o fio simples parece divisor de formulário.
    const ImU32 line = u32(color::kGold, 0.70f);
    fading_line(draw, ImVec2{middle - r * 4.2f, y}, ImVec2{left, y}, line);
    fading_line(draw, ImVec2{middle + r * 4.2f, y}, ImVec2{right, y}, line);
    diamond(draw, ImVec2{middle, y}, r, u32(color::kGoldBright));
    diamond(draw, ImVec2{middle - r * 2.6f, y}, r * 0.45f, u32(color::kGold));
    diamond(draw, ImVec2{middle + r * 2.6f, y}, r * 0.45f, u32(color::kGold));

    ImGui::Dummy(ImVec2{width, 14.0f * u});
}

void hero(double value, const char* fmt)
{
    char text[48]{};
    ImFormatString(text, sizeof(text), fmt, value);

    auto* draw = ImGui::GetWindowDrawList();
    const float u = unit(); // antes de trocar a fonte: a sombra não cresce com o número
    push_hero_font();
    const auto origin = ImGui::GetCursorScreenPos();
    const auto size = ImGui::CalcTextSize(text);

    // Halo e pincelada por trás: o número fica "pintado", não impresso.
    const ImVec2 center{origin.x + size.x * 0.5f, origin.y + size.y * 0.55f};
    paint::glow(draw, center, size.x * 0.85f, u32(color::kGold, 0.13f));
    paint::stroke(draw, ImVec2{origin.x - size.y * 0.25f, origin.y + size.y * 0.30f},
                  ImVec2{origin.x + size.x + size.y * 0.9f, origin.y + size.y * 0.92f},
                  u32(color::kGold, 0.30f));

    // Sombra curta para destacar do fundo do jogo quando a janela é translúcida.
    draw->AddText(ImVec2{origin.x + 1.0f * u, origin.y + 1.5f * u}, IM_COL32(0, 0, 0, 200), text);
    const int first = draw->VtxBuffer.Size;
    draw->AddText(origin, IM_COL32_WHITE, text);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(
        draw, first, draw->VtxBuffer.Size, ImVec2{origin.x, origin.y + size.y * 0.15f},
        ImVec2{origin.x, origin.y + size.y * 0.90f}, u32(kMetalTop), u32(kMetalBottom));
    ImGui::PopFont();

    ImGui::Dummy(size);
}

void ledger(std::string_view label, std::string_view value, bool emphasis)
{
    auto* draw = ImGui::GetWindowDrawList();
    const float u = unit();
    const auto origin = ImGui::GetCursorScreenPos();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float font = ImGui::GetFontSize();
    const float value_width = ImGui::CalcTextSize(value.data(), value.data() + value.size()).x;
    const float label_width = ImGui::CalcTextSize(label.data(), label.data() + label.size()).x;

    draw->AddText(origin, u32(emphasis ? color::kBone : color::kBoneDim), label.data(),
                  label.data() + label.size());
    draw->AddText(ImVec2{origin.x + avail - value_width, origin.y},
                  u32(emphasis ? color::kGoldBright : color::kBone), value.data(),
                  value.data() + value.size());

    // Pontilhado na linha de base, entre o rótulo e o valor.
    const float y = origin.y + font * 0.78f;
    const float from = origin.x + label_width + 8.0f * u;
    const float to = origin.x + avail - value_width - 8.0f * u;
    for (float x = from; x < to; x += 6.0f * u)
    {
        draw->AddCircleFilled(ImVec2{x, y}, 0.8f * u, u32(color::kGoldDim, 0.75f), 6);
    }
    ImGui::Dummy(ImVec2{avail, font + 3.0f * u});
}

void medallion(char glyph)
{
    auto* draw = ImGui::GetWindowDrawList();
    const float u = unit();
    const float side = ImGui::GetFrameHeight() * 1.35f;
    const auto origin = ImGui::GetCursorScreenPos();
    const ImVec2 center{origin.x + side * 0.5f, origin.y + side * 0.5f};
    const float r = side * 0.5f - 1.0f;

    if (glyph == '\0')
    {
        // Engaste vazio: só o contorno apagado.
        diamond_outline(draw, center, r, u32(color::kGoldDim, 0.7f), 1.0f);
        diamond(draw, center, 1.8f * u, u32(color::kGoldDim, 0.7f));
    }
    else
    {
        diamond(draw, center, r, u32(color::kMarble));
        paint::glow(draw, center, r * 1.1f, u32(color::kGold, 0.22f));
        diamond_outline(draw, center, r, u32(color::kGold), 1.5f);
        diamond_outline(draw, center, r - 3.5f * u, u32(color::kGoldDim), 1.0f);

        const char text[2] = {static_cast<char>(std::toupper(static_cast<unsigned char>(glyph))),
                              '\0'};
        const auto size = ImGui::CalcTextSize(text);
        const ImVec2 pos{center.x - size.x * 0.5f, center.y - size.y * 0.5f};
        const int first = draw->VtxBuffer.Size;
        draw->AddText(pos, IM_COL32_WHITE, text);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(draw, first, draw->VtxBuffer.Size, pos,
                                                      ImVec2{pos.x, pos.y + size.y},
                                                      u32(kMetalTop), u32(kMetalBottom));
    }
    ImGui::Dummy(ImVec2{side, side});
}

void gauge(int spent, int budget)
{
    auto* draw = ImGui::GetWindowDrawList();
    const float u = unit();
    const auto origin = ImGui::GetCursorScreenPos();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float y = origin.y + 5.0f * u;
    const bool over = spent > budget;
    const float fraction =
        budget > 0 ? std::clamp(static_cast<float>(spent) / static_cast<float>(budget), 0.0f, 1.0f)
                   : 0.0f;
    const float fill = origin.x + avail * fraction;
    const ImVec4& ink = over ? color::kBlood : color::kGold;

    draw->AddLine(ImVec2{origin.x, y}, ImVec2{origin.x + avail, y}, u32(color::kGoldDim, 0.5f),
                  1.0f);
    if (fraction > 0.0f)
    {
        draw->AddRectFilled(ImVec2{origin.x, y - 1.5f * u}, ImVec2{fill, y + 1.5f * u}, u32(ink));
        diamond(draw, ImVec2{fill, y}, 4.0f * u, u32(over ? color::kBlood : color::kGoldBright));
    }
    ImGui::Dummy(ImVec2{avail, 11.0f * u});
}

void bullet(const ImVec4& tint)
{
    auto* draw = ImGui::GetWindowDrawList();
    const float u = unit();
    const auto origin = ImGui::GetCursorScreenPos();
    const float font = ImGui::GetFontSize();
    diamond(draw, ImVec2{origin.x + 8.0f * u, origin.y + font * 0.55f}, 3.0f * u, u32(tint));
    ImGui::Dummy(ImVec2{16.0f * u, font});
}

void text_dim(std::string_view text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, color::kBoneDim);
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
    ImGui::PopStyleColor();
}

void text_gold(std::string_view text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, color::kGold);
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
    ImGui::PopStyleColor();
}

void text_value(double value, const char* fmt)
{
    ImGui::PushStyleColor(ImGuiCol_Text, color::kGoldBright);
    ImGui::Text(fmt, value);
    ImGui::PopStyleColor();
}

bool button(const char* label, const ImVec2& size)
{
    auto* draw = ImGui::GetWindowDrawList();
    const float u = unit();
    const auto& style = ImGui::GetStyle();
    const char* label_end = ImGui::FindRenderedTextEnd(label);
    const auto text = ImGui::CalcTextSize(label, label_end);
    const ImVec2 box{size.x > 0.0f ? size.x : text.x + style.FramePadding.x * 2.0f + 12.0f * u,
                     size.y > 0.0f ? size.y : text.y + style.FramePadding.y * 2.0f};
    const auto min = ImGui::GetCursorScreenPos();
    const ImVec2 max{min.x + box.x, min.y + box.y};

    const bool pressed = ImGui::InvisibleButton(label, box);
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();

    if (hovered || held)
    {
        paint::stroke(draw, ImVec2{min.x + 2.0f * u, min.y + 2.0f * u},
                      ImVec2{max.x + 6.0f * u, max.y - 2.0f * u},
                      u32(color::kGold, held ? 0.55f : 0.34f));
    }

    // Cantos chanfrados: o octógono alongado das placas Art Déco.
    const float c = 5.0f * u;
    const ImVec2 outline[8] = {
        ImVec2{min.x + c, min.y}, ImVec2{max.x - c, min.y}, ImVec2{max.x, min.y + c},
        ImVec2{max.x, max.y - c}, ImVec2{max.x - c, max.y}, ImVec2{min.x + c, max.y},
        ImVec2{min.x, max.y - c}, ImVec2{min.x, min.y + c},
    };
    draw->AddPolyline(outline, 8, u32(hovered ? color::kGoldBright : color::kGoldDim),
                      ImDrawFlags_Closed, 1.0f);
    // Losangos nas pontas, sobre o chanfro lateral.
    diamond(draw, ImVec2{min.x, (min.y + max.y) * 0.5f}, 2.2f * u, u32(color::kGold));
    diamond(draw, ImVec2{max.x, (min.y + max.y) * 0.5f}, 2.2f * u, u32(color::kGold));

    draw->AddText(ImVec2{min.x + (box.x - text.x) * 0.5f, min.y + (box.y - text.y) * 0.5f},
                  u32(hovered ? color::kBone : color::kGold), label, label_end);
    return pressed;
}

bool checkbox(const char* label, bool* value)
{
    const auto box = ImGui::GetFrameHeight() * 0.78f;
    const auto origin = ImGui::GetCursorScreenPos();
    const auto id = std::string{"##"} + label;

    const bool pressed = ImGui::InvisibleButton(id.c_str(), ImVec2{box, box});
    if (pressed)
    {
        *value = !*value;
    }
    const bool hovered = ImGui::IsItemHovered();

    auto* draw = ImGui::GetWindowDrawList();
    const ImVec2 min = origin;
    const ImVec2 max{origin.x + box, origin.y + box};
    draw->AddRectFilled(min, max, u32(hovered ? color::kMarbleLit : color::kMarble));
    draw->AddRect(min, max, u32(hovered ? color::kGold : color::kGoldDim), 0.0f, 0, 1.0f);

    if (*value)
    {
        const auto cx = (min.x + max.x) * 0.5f;
        const auto cy = (min.y + max.y) * 0.5f;
        const auto r = box * 0.28f;
        const ImVec2 diamond[4] = {
            ImVec2{cx, cy - r}, ImVec2{cx + r, cy}, ImVec2{cx, cy + r}, ImVec2{cx - r, cy},
        };
        draw->AddConvexPolyFilled(diamond, 4, u32(color::kGoldBright));
    }

    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    return pressed;
}

bool row(const char* id, bool selected, float height)
{
    const auto line = height > 0.0f ? height : ImGui::GetTextLineHeightWithSpacing();
    const auto origin = ImGui::GetCursorScreenPos();

    ImGui::PushStyleColor(ImGuiCol_Header, ImVec4{1.0f, 1.0f, 1.0f, 0.04f});
    const bool clicked = ImGui::Selectable(id, selected,
                                           ImGuiSelectableFlags_AllowOverlap,
                                           ImVec2{0.0f, line});
    ImGui::PopStyleColor();

    if (selected)
    {
        // Barra dourada à esquerda em vez do preenchimento azul: marca a
        // seleção sem cobrir o texto de cor.
        auto* draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(ImVec2{origin.x - 4.0f, origin.y},
                            ImVec2{origin.x - 1.0f, origin.y + line},
                            u32(color::kGoldBright));
    }
    return clicked;
}
} // namespace e33::ui::theme
