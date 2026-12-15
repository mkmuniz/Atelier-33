#include "UI/Paint.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <imgui_internal.h>

namespace e33::ui::paint
{
namespace
{
constexpr int kGrain = 128;       // ladrilho; múltiplo de 4 e de 16 para emendar
constexpr int kStrokeW = 256;
constexpr int kStrokeH = 64;
constexpr int kGlow = 64;

ImFontAtlasRectId g_grain{ImFontAtlasRectId_Invalid};
ImFontAtlasRectId g_stroke{ImFontAtlasRectId_Invalid};
ImFontAtlasRectId g_glow{ImFontAtlasRectId_Invalid};

// Ruído determinístico: as texturas saem iguais em toda máquina e todo frame.
float hash(int x, int y, std::uint32_t seed)
{
    auto h = static_cast<std::uint32_t>(x) * 374761393u
             + static_cast<std::uint32_t>(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFu) / 65535.0f;
}

float smooth(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Ruído de valor com retícula `cell`, que se repete a cada `wrap` células.
float value_noise(float x, float y, int wrap, std::uint32_t seed)
{
    const int x0 = static_cast<int>(std::floor(x));
    const int y0 = static_cast<int>(std::floor(y));
    const float fx = smooth(x - static_cast<float>(x0));
    const float fy = smooth(y - static_cast<float>(y0));
    const auto at = [&](int ix, int iy) {
        return hash(((ix % wrap) + wrap) % wrap, ((iy % wrap) + wrap) % wrap, seed);
    };
    const float top = at(x0, y0) + (at(x0 + 1, y0) - at(x0, y0)) * fx;
    const float bottom = at(x0, y0 + 1) + (at(x0 + 1, y0 + 1) - at(x0, y0 + 1)) * fx;
    return top + (bottom - top) * fy;
}

// Tela: trama de fios (o que dá a direção) + poro fino + manchas largas (o que
// tira o ar de padrão repetido).
float grain_alpha(int x, int y)
{
    const float tau = 6.2831853f;
    const float weave = 0.5f
                        + 0.25f * std::sin(static_cast<float>(x) * tau / 4.0f)
                              * std::sin(static_cast<float>(y) * tau / 4.0f);
    const float pore = hash(x, y, 11u);
    const float blotch = value_noise(static_cast<float>(x) / 16.0f,
                                     static_cast<float>(y) / 16.0f, kGrain / 16, 23u);
    return std::clamp(0.30f * weave + 0.40f * pore + 0.45f * blotch - 0.15f, 0.0f, 1.0f);
}

// Pincelada seca: cada linha é uma cerda, com carga de tinta própria, que
// começa e acaba em ponto diferente; perto do fim a tinta falha.
float stroke_alpha(int x, int y)
{
    const auto fy = static_cast<float>(y);
    const auto fx = static_cast<float>(x);
    const float v = (fy + 0.5f) / static_cast<float>(kStrokeH);

    // Borda de cima e de baixo irregular, não um retângulo esfumado.
    const float edge_noise = value_noise(fx / 18.0f, fy / 3.0f, 64, 31u);
    const float edge = std::min(v, 1.0f - v) * 2.0f; // 0 na borda, 1 no meio
    const float band = smooth((edge - 0.10f - 0.22f * edge_noise) / 0.30f);

    const float bristle = 0.55f + 0.45f * value_noise(3.0f, fy / 1.6f, 64, 47u);
    const float start = 26.0f * value_noise(7.0f, fy / 2.5f, 64, 59u);
    const float end = static_cast<float>(kStrokeW)
                      - 90.0f * value_noise(11.0f, fy / 2.0f, 64, 61u);

    const float head = smooth((fx - start) / 7.0f);
    const float tail = smooth((end - fx) / 70.0f);

    // Falhas de tinta: raras no começo, frequentes no fim do gesto.
    const float dryness = fx / static_cast<float>(kStrokeW);
    const float streak = value_noise(fx / 22.0f, fy / 1.2f, 128, 73u);
    const float gap = smooth((streak - (dryness * 0.75f - 0.10f)) / 0.18f);

    const float tooth = 0.82f + 0.18f * hash(x, y, 89u);
    return std::clamp(band * bristle * head * tail * gap * tooth, 0.0f, 1.0f);
}

float glow_alpha(int x, int y)
{
    const float half = static_cast<float>(kGlow) * 0.5f;
    const float dx = (static_cast<float>(x) + 0.5f - half) / half;
    const float dy = (static_cast<float>(y) + 0.5f - half) / half;
    const float r = std::sqrt(dx * dx + dy * dy);
    const float falloff = std::clamp(1.0f - r, 0.0f, 1.0f);
    return falloff * falloff;
}

template <typename Fn>
ImFontAtlasRectId bake(ImFontAtlas* atlas, int w, int h, Fn alpha)
{
    ImFontAtlasRect rect;
    const auto id = atlas->AddCustomRect(w, h, &rect);
    if (id == ImFontAtlasRectId_Invalid || atlas->TexData == nullptr
        || atlas->TexData->Pixels == nullptr)
    {
        return ImFontAtlasRectId_Invalid;
    }
    auto* tex = atlas->TexData;
    for (int y = 0; y < h; ++y)
    {
        auto* row = static_cast<unsigned char*>(tex->GetPixelsAt(rect.x, rect.y + y));
        for (int x = 0; x < w; ++x)
        {
            const auto a = static_cast<unsigned char>(alpha(x, y) * 255.0f + 0.5f);
            if (tex->BytesPerPixel == 4)
            {
                // Branco com alfa: a cor vem do tint de quem desenha.
                row[x * 4 + 0] = row[x * 4 + 1] = row[x * 4 + 2] = 255;
                row[x * 4 + 3] = a;
            }
            else
            {
                row[x] = a;
            }
        }
    }
    // Se a textura já foi enviada à GPU, este bloco precisa subir de novo.
    ImFontAtlasTextureBlockQueueUpload(atlas, tex, rect.x, rect.y, w, h);
    return id;
}

// UVs atuais do retângulo, meio pixel para dentro: o atlas é amostrado com
// filtro bilinear e a borda sangraria para o vizinho. false = sem textura.
bool lookup(ImFontAtlasRectId id, ImVec2& uv0, ImVec2& uv1)
{
    if (id == ImFontAtlasRectId_Invalid)
    {
        return false;
    }
    // O atlas pode crescer e mover os retângulos: os UVs não se guardam.
    ImFontAtlasRect rect;
    auto* atlas = ImGui::GetIO().Fonts;
    if (!atlas->GetCustomRect(id, &rect) || rect.w == 0 || rect.h == 0)
    {
        return false;
    }
    const ImVec2 texel{(rect.uv1.x - rect.uv0.x) / static_cast<float>(rect.w),
                       (rect.uv1.y - rect.uv0.y) / static_cast<float>(rect.h)};
    uv0 = ImVec2{rect.uv0.x + texel.x * 0.5f, rect.uv0.y + texel.y * 0.5f};
    uv1 = ImVec2{rect.uv1.x - texel.x * 0.5f, rect.uv1.y - texel.y * 0.5f};
    return true;
}
} // namespace

void init()
{
    auto* atlas = ImGui::GetIO().Fonts;
    g_grain = bake(atlas, kGrain, kGrain, grain_alpha);
    g_stroke = bake(atlas, kStrokeW, kStrokeH, stroke_alpha);
    g_glow = bake(atlas, kGlow, kGlow, glow_alpha);
}

void canvas(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 tint)
{
    ImVec2 uv0;
    ImVec2 uv1;
    if (!lookup(g_grain, uv0, uv1))
    {
        return;
    }
    const auto tex = ImGui::GetIO().Fonts->TexRef;
    const auto tile = static_cast<float>(kGrain);
    for (float y = min.y; y < max.y; y += tile)
    {
        for (float x = min.x; x < max.x; x += tile)
        {
            // O último ladrilho de cada linha/coluna é cortado no UV, não
            // esticado.
            const float w = std::min(tile, max.x - x);
            const float h = std::min(tile, max.y - y);
            const ImVec2 cut{uv0.x + (uv1.x - uv0.x) * (w / tile),
                             uv0.y + (uv1.y - uv0.y) * (h / tile)};
            draw->AddImage(tex, ImVec2{x, y}, ImVec2{x + w, y + h}, uv0, cut, tint);
        }
    }
}

void stroke(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 tint, bool flip)
{
    ImVec2 uv0;
    ImVec2 uv1;
    if (!lookup(g_stroke, uv0, uv1))
    {
        return;
    }
    if (flip)
    {
        std::swap(uv0.x, uv1.x);
    }
    draw->AddImage(ImGui::GetIO().Fonts->TexRef, min, max, uv0, uv1, tint);
}

void glow(ImDrawList* draw, ImVec2 center, float radius, ImU32 tint)
{
    ImVec2 uv0;
    ImVec2 uv1;
    if (!lookup(g_glow, uv0, uv1))
    {
        return;
    }
    draw->AddImage(ImGui::GetIO().Fonts->TexRef, ImVec2{center.x - radius, center.y - radius},
                   ImVec2{center.x + radius, center.y + radius}, uv0, uv1, tint);
}
} // namespace e33::ui::paint
