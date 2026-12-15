#pragma once

#include <imgui.h>

// Texturas do overlay: grão de tela, pincelada e halo.
//
// O jogo é pintado — telas, pinceladas secas, ouro sobre preto — e fio vetorial
// sozinho não chega nisso. Mas a arte do jogo não pode ser redistribuída num
// mod, e carregar imagem numa DLL injetada pede código por backend (DX11, DX12,
// e o GL do harness). Então as texturas são GERADAS aqui, em tempo de carga, e
// gravadas em retângulos do próprio atlas de fontes do ImGui: uma textura só,
// nenhum arquivo, nenhum código de backend, nenhum pixel de terceiros.
namespace e33::ui::paint
{
// Gera as texturas. Chamar uma vez, depois de carregar as fontes. Sem esta
// chamada as funções abaixo não desenham nada (o overlay fica só vetorial).
void init();

// Grão de tela ladrilhado sobre a área. `tint` com alfa baixo (3–8%).
void canvas(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 tint);

// Pincelada seca esticada sobre o retângulo: entra cheia à esquerda e morre
// em cerdas à direita. `flip` inverte o sentido.
void stroke(ImDrawList* draw, ImVec2 min, ImVec2 max, ImU32 tint, bool flip = false);

// Halo radial suave.
void glow(ImDrawList* draw, ImVec2 center, float radius, ImU32 tint);
} // namespace e33::ui::paint
