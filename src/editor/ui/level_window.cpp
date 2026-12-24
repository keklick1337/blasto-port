// What a level has only once: background, fog, lights, the plane below, the water, the groups, the numbers of scripts.
#include "editor/ui/workspace.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <functional>

namespace blasto::editor {

void Workspace::level_window() {
    OpenLevel* l = e_.level();
    if (l == nullptr) return;
    Document& d = *l->doc;
    const Environment& now = d.environment();
    const auto change = [&](const std::function<void(Environment&)>& what) {
        Document::Edit edit(d, tr("editor.step.level"), gesture());
        what(d.change_environment());
    };
    if (style::section(tr("editor.section.level"), true, Icon::World)) {
        style::value_row(tr("editor.level.number"), std::to_string(l->number));
        std::string title;
        for (const std::string& line : now.title) title += (title.empty() ? "" : " / ") + line;
        style::row(tr("editor.level.title"), tr("editor.level.title.tip"));
        if (text_field("##title", title, 120, tr("editor.level.no_title")))
            change([&](Environment& e) {
                e.title.clear();
                for (std::size_t from = 0; from <= title.size();) {
                    const std::size_t end = std::min(title.find('/', from), title.size());
                    std::string line = title.substr(from, end - from);
                    line.erase(0, line.find_first_not_of(' '));
                    line.erase(line.find_last_not_of(' ') + 1);
                    if (!line.empty() && e.title.size() < 8) e.title.push_back(std::move(line));
                    from = end + 1;
                }
            });
        std::vector<Choice> levels{{"", tr("editor.level.own_sounds"), style::kSecondary}};
        for (const open::LevelEntry& other : e_.host.levels().levels())
            if (other.sounds.empty() && other.name != d.name()) levels.push_back({other.name, "", 0});
        std::string sounds = now.sounds;
        style::row(tr("editor.level.sounds"), tr("editor.level.sounds.tip"));
        if (choice_field("sounds", sounds, levels, false, false, tr("editor.level.own_sounds")))
            change([&](Environment& e) { e.sounds = sounds; });
    }
    if (style::section(tr("editor.section.air"), true, Icon::Fog)) {
        style::row(tr("editor.level.background"), tr("editor.level.background.tip"));
        if (ImGui::BeginCombo("##background", now.background.c_str())) {
            for (const std::string_view name : view::kBackgroundNames)
                if (style::combo_item(std::string(name).c_str(), now.background == name))
                    change([&](Environment& e) { e.background = name; });
            ImGui::EndCombo();
        }
        std::array<std::uint8_t, 3> c{static_cast<std::uint8_t>(now.background_colour.x),
                                      static_cast<std::uint8_t>(now.background_colour.y),
                                      static_cast<std::uint8_t>(now.background_colour.z)};
        style::row(tr("editor.level.fog_colour"), tr("editor.level.fog_colour.tip"));
        if (colour_field("##fog", c[0], c[1], c[2]))
            change([&](Environment& e) { e.background_colour = {c[0], c[1], c[2]}; });
        double distance = now.draw_distance != 0 ? now.draw_distance : 3500;
        if (style::number_row(tr("editor.level.fog_start"), &distance, 20.f, "%.0f", tr("editor.level.fog_start.tip")))
            change([&](Environment& e) {
                e.draw_distance = static_cast<std::int32_t>(std::clamp(distance, 1.0, 60000.0));
            });
        style::check_row(tr("editor.level.show_fog"), &e_.setup.look.fog, tr("editor.do.fog.tip"));
    }
    if (style::section(tr("editor.section.lights"), true, Icon::Light)) {
        style::note("%s", tr("editor.level.lights_note"));
        for (std::size_t i = 0; i < 3; ++i) {
            ImGui::PushID(static_cast<int>(i));
            const fmt::Vec3s way = now.lights.directions[i];
            std::array<double, 3> v{static_cast<double>(way.x), static_cast<double>(way.y), static_cast<double>(way.z)};
            const std::string name = tr("editor.level.light", {std::to_string(i + 1)});
            if (style::vector_row(name.c_str(), v.data(), 3, 16.f, "%.0f", false, 0, tr("editor.level.light.tip")))
                change([&](Environment& e) {
                    const auto s = [](double x) { return static_cast<std::int16_t>(std::clamp(x, -32768.0, 32767.0)); };
                    e.lights.directions[i] = {s(v[0]), s(v[1]), s(v[2])};
                });
            const auto& rgb = now.lights.colours[i];
            // 4096 = full.
            std::array<float, 3> colour{static_cast<float>(rgb[0]) / 4096.f, static_cast<float>(rgb[1]) / 4096.f,
                                        static_cast<float>(rgb[2]) / 4096.f};
            style::row(tr("editor.colour"));
            if (ImGui::ColorEdit3("##colour", colour.data(), ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR))
                change([&](Environment& e) {
                    for (std::size_t k = 0; k < 3; ++k)
                        e.lights.colours[i][k] =
                            static_cast<std::uint16_t>(std::clamp(colour[k] * 4096.f, 0.f, 65535.f));
                });
            ImGui::PopID();
        }
    }
    if (style::section(tr("editor.section.horizon"), true, Icon::World)) {
        fmt::HorizonPlane h = now.horizon;
        bool changed = style::check_row(tr("editor.level.horizon"), &h.enabled, tr("editor.level.horizon.tip"));
        if (h.enabled) {
            double y = h.y;
            if (style::number_row(tr("editor.level.horizon_y"), &y, 20.f, "%.0f", tr("editor.level.horizon_y.tip")))
                h.y = static_cast<std::int32_t>(y), changed = true;
            style::row(tr("editor.colour"));
            changed |= colour_field("##horizon", h.colour.r, h.colour.g, h.colour.b);
            changed |= style::check_row(tr("editor.face.translucent"), &h.translucent);
            int blend = static_cast<int>(h.blend);
            const std::string blends = std::string(tr("editor.blend.average")) + '\0' + tr("editor.blend.add") + '\0' +
                                       tr("editor.blend.subtract") + '\0' + tr("editor.blend.quarter") + '\0';
            if (h.translucent && style::combo_row(tr("editor.blend"), &blend, blends.c_str()))
                h.blend = static_cast<fmt::BlendMode>(blend), changed = true;
            changed |= style::integer_row(tr("editor.level.horizon_scroll"), &h.scroll_shift, 0, 12,
                                          tr("editor.level.horizon_scroll.tip"));
        }
        if (changed) change([&](Environment& e) { e.horizon = h; });
    }
    if (style::section(tr("editor.section.water"), true, Icon::Weather)) {
        fmt::UnderwaterTint w = now.underwater;
        style::row(tr("editor.level.water_colour"), tr("editor.level.water_colour.tip"));
        bool changed = colour_field("##water", w.colour.r, w.colour.g, w.colour.b);
        int blend = static_cast<int>(w.blend);
        const std::string blends = std::string(tr("editor.blend.average")) + '\0' + tr("editor.blend.add") + '\0' +
                                   tr("editor.blend.subtract") + '\0' + tr("editor.blend.quarter") + '\0';
        if (style::combo_row(tr("editor.blend"), &blend, blends.c_str()))
            w.blend = static_cast<fmt::BlendMode>(blend), changed = true;
        style::check_row(tr("editor.level.show_water"), &e_.show_under_water, tr("editor.level.show_water.tip"));
        if (changed) change([&](Environment& e) { e.underwater = w; });
    }
    if (style::section(tr("editor.section.groups"), false, Icon::Layers)) {
        style::note("%s", tr("editor.level.groups_note"));
        std::map<std::int32_t, int> used;
        d.placements().each([&](Id, const Placement& p) {
            if (p.get(fmt::placement_parameter::kVisibilityGroup) != 0)
                ++used[p.get(fmt::placement_parameter::kVisibilityGroup)];
        });
        for (const std::int16_t g : now.visible_groups)
            if (g != 0) used.try_emplace(g, 0);
        for (const auto& [number, count] : used) {
            ImGui::PushID(number);
            const auto it =
                std::find(now.visible_groups.begin(), now.visible_groups.end(), static_cast<std::int16_t>(number));
            bool on = it != now.visible_groups.end();
            const std::size_t slot = static_cast<std::size_t>(it - now.visible_groups.begin());
            if (style::checkbox(tr("editor.level.group", {std::to_string(number), std::to_string(count)}).c_str(), &on))
                change([&](Environment& e) {
                    if (!on) return void(e.visible_groups[slot] = 0);
                    const auto free = std::find(e.visible_groups.begin(), e.visible_groups.end(), std::int16_t{0});
                    if (free != e.visible_groups.end()) *free = static_cast<std::int16_t>(number);
                });
            ImGui::SameLine();
            if (style::icon_button("choose", Icon::Select, false, tr("editor.level.choose_group"))) {
                Selection things;
                d.placements().each([&](Id id, const Placement& p) {
                    if (p.get(fmt::placement_parameter::kVisibilityGroup) == number)
                        things.things.insert({Kind::Placement, id});
                });
                e_.set_mode(Mode::Things);
                e_.choose(things);
            }
            ImGui::PopID();
        }
        if (used.empty()) style::note("%s", tr("editor.level.no_groups"));
    }
    if (style::quiet_section(tr("editor.section.values"))) {
        style::note("%s", tr("editor.level.values_note"));
        for (int i = 0; i < static_cast<int>(now.values.size()); ++i) {
            int value = now.values[static_cast<std::size_t>(i)];
            const std::string name = std::to_string(i);
            ImGui::PushID(i);
            if (style::integer_row(name.c_str(), &value, -32768, 32767))
                change(
                    [&](Environment& e) { e.values[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(value); });
            ImGui::PopID();
        }
    }
    if (style::quiet_section(tr("editor.section.effects"))) {
        style::note("%s", tr("editor.level.effects_note"));
        for (std::size_t i = 0; i < now.effect_names.size(); ++i) {
            if (now.effect_names[i].empty()) continue;
            int faces = 0;
            d.polygons().each(
                [&](Id, const Polygon& p) { faces += static_cast<int>(p.effect() == static_cast<int>(i) + 1); });
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Selectable((std::to_string(i + 1) + "  " + now.effect_names[i] + "   " +
                                   tr("editor.status.faces", {std::to_string(faces)}))
                                      .c_str())) {
                Selection chosen;
                d.polygons().each([&](Id id, const Polygon& p) {
                    if (p.effect() == static_cast<int>(i) + 1) chosen.polygons.insert(id);
                });
                e_.set_mode(Mode::Faces);
                e_.choose(chosen);
            }
            ImGui::PopID();
        }
    }
}

}  // namespace blasto::editor
