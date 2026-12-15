#include "UI/Panels.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#include <imgui.h>

#include "UI/Layout.hpp"
#include "UI/Theme.hpp"

namespace e33::ui
{
namespace
{
// O breakdown é o motivo de o painel existir: o número final sozinho é
// indistinguível de um chute, e o usuário não tem como conferir.
void draw_breakdown(const calc::DamageResult& damage)
{
    const auto line = [](const char* label, double value, const char* fmt) {
        char text[32]{};
        std::snprintf(text, sizeof(text), fmt, value);
        theme::ledger(label, text);
    };

    const auto& b = damage.breakdown;
    const bool short_labels = layout::narrow();
    line(short_labels ? "base" : "base (ataque x skill x mitigacao)", b.base, "%.1f");
    line("bonus de dano", b.damage_bonus, "x%.3f");
    line("afinidade elemental", b.element_bonus, "x%.3f");
    line("fraqueza do alvo", b.weakness, "x%.3f");
    line("break", b.brk, "x%.3f");
    line("golpes", b.hits, "x%.0f");
    line("critico (taxa)", damage.crit_rate * 100.0, "%.1f%%");
    line(short_labels ? "critico (mult.)" : "critico (multiplicador)", damage.crit_multiplier,
         "x%.3f");
}

// O que está equipado, na forma em que o jogo mostra: pictos em losango, um
// engaste vazio por slot livre, e os pontos de lumina como um trilho.
void draw_loadout(const AppController& app, const CharacterSnapshot& character)
{
    theme::heading("Pictos");
    const int slots = std::max(character.picto_slots,
                               static_cast<int>(character.equipped_picto_ids.size()));
    for (int i = 0; i < slots; ++i)
    {
        const Picto* picto = nullptr;
        const bool filled = i < static_cast<int>(character.equipped_picto_ids.size());
        if (filled)
        {
            picto = app.data().find_picto(
                character.equipped_picto_ids[static_cast<std::size_t>(i)]);
        }
        // Id que o jogo tem e as tabelas não: mostra o id cru em vez de sumir
        // com o picto — é o sinal de que dados e jogo divergiram.
        const std::string name =
            picto != nullptr ? picto->name
                             : filled ? character.equipped_picto_ids[static_cast<std::size_t>(i)]
                                      : std::string{};

        ImGui::BeginGroup();
        theme::medallion(name.empty() ? '\0' : name.front());
        ImGui::SameLine();
        ImGui::BeginGroup();
        if (name.empty())
        {
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("slot livre");
        }
        else
        {
            ImGui::TextUnformatted(name.c_str());
            theme::push_small_font();
            if (picto != nullptr)
            {
                ImGui::TextDisabled("%d pts como lumina", picto->lumina_cost);
            }
            else
            {
                ImGui::TextColored(theme::color::kBlood, "fora das tabelas");
            }
            theme::pop_font();
        }
        ImGui::EndGroup();
        ImGui::EndGroup();

        // Lado a lado enquanto couber; em janela estreita, um por linha.
        if (i + 1 < slots)
        {
            layout::same_line_if_fits(ImGui::GetItemRectSize().x + ImGui::GetFontSize());
        }
    }

    theme::heading("Luminas");
    // Somado das tabelas, como o otimizador faz: é o número que a busca usa
    // para decidir se uma lumina cabe.
    int spent = 0;
    for (const auto& id : character.active_lumina_ids)
    {
        if (const auto* lumina = app.data().find_lumina(id))
        {
            spent += lumina->cost;
        }
    }
    ImGui::Text("%d / %d pontos", spent, character.lumina_budget);
    theme::gauge(spent, character.lumina_budget);
    if (character.active_lumina_ids.empty())
    {
        ImGui::TextDisabled("nenhuma ativa");
    }
    for (const auto& id : character.active_lumina_ids)
    {
        const auto* lumina = app.data().find_lumina(id);
        char cost[16]{};
        std::snprintf(cost, sizeof(cost), "%d", lumina != nullptr ? lumina->cost : 0);
        theme::ledger(lumina != nullptr ? lumina->name : id, cost);
    }
}
} // namespace

void draw_build_panel(AppController& app, OverlayState& state)
{
    const auto& party = app.party();
    if (party.characters.empty())
    {
        ImGui::TextWrapped("Nenhum personagem lido do jogo.");
        return;
    }

    const auto current_index = app.selected_character();
    if (layout::begin_combo("Personagem", party.characters[current_index].name.c_str()))
    {
        for (std::size_t i = 0; i < party.characters.size(); ++i)
        {
            if (ImGui::Selectable(party.characters[i].name.c_str(), i == current_index))
            {
                app.select_character(i);
            }
        }
        ImGui::EndCombo();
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

    const auto* enemy = app.data().find_enemy(app.selected_enemy());
    if (layout::begin_combo("Alvo", enemy != nullptr ? enemy->name.c_str() : "(generico)"))
    {
        for (const auto& option : app.data().enemies())
        {
            if (ImGui::Selectable(option.name.c_str(), option.id == app.selected_enemy()))
            {
                app.select_enemy(option.id);
            }
        }
        ImGui::EndCombo();
    }

    bool broken = app.target_broken();
    if (theme::checkbox("Alvo em break", &broken))
    {
        app.set_target_broken(broken);
    }

    theme::rule();

    const auto damage = app.current_damage();
    if (!damage)
    {
        ImGui::TextDisabled("Sem dano calculavel: faltam skill, personagem ou dados.");
        return;
    }

    const auto draw_summary = [&] {
        theme::heading("Dano esperado");
        theme::hero(damage->expected(), "%.0f");
        theme::push_small_font();
        ImGui::TextDisabled("min %.0f  -  crit %.0f", damage->minimum(), damage->maximum());
        theme::pop_font();

        if (const auto* character = app.character())
        {
            ImGui::Spacing();
            draw_loadout(app, *character);
        }
    };

    // Janela larga: a build à esquerda e a conta à direita, lado a lado. Uma
    // coluna só deixaria o pontilhado do breakdown atravessar a tela inteira.
    const bool two_columns = layout::avail() > ImGui::GetFontSize() * 46.0f;
    if (two_columns
        && ImGui::BeginTable("##build", 2, ImGuiTableFlags_SizingStretchSame
                                               | ImGuiTableFlags_NoSavedSettings))
    {
        ImGui::TableNextColumn();
        draw_summary();
        ImGui::TableNextColumn();
        // Respiro entre as colunas.
        ImGui::Indent(ImGui::GetFontSize());
        theme::heading("De onde vem");
        draw_breakdown(*damage);
        ImGui::Unindent(ImGui::GetFontSize());
        ImGui::EndTable();
    }
    else
    {
        draw_summary();
        ImGui::Spacing();
        theme::checkbox("Mostrar de onde vem o numero", &state.show_breakdown);
        if (state.show_breakdown)
        {
            draw_breakdown(*damage);
        }
    }

    theme::rule();
    if (theme::button("Copiar build como texto"))
    {
        ImGui::SetClipboardText(app.export_build_text().c_str());
    }
    if (ImGui::IsItemHovered())
    {
        ImGui::SetTooltip("Formato de colar no Discord");
    }
}
} // namespace e33::ui
