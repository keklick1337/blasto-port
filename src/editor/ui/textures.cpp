// The pictures of the levels, to paint with.
#include "editor/ui/workspace.h"
#include "formats/common/json.h"

#include <imgui.h>

#include <algorithm>
#include <set>

namespace blasto::editor {

const std::vector<Workspace::Picture>& Workspace::all_pictures() {
    if (!pictures_.empty()) return pictures_;
    const auto text = e_.host.data().read("textures/index.json");
    if (!text) return pictures_;
    const auto index = sh::json::parse(*text);
    if (!index || !index.value().is_array()) return pictures_;
    constexpr std::string_view kFolder = "LEVEL1/BLF/";
    for (const auto& item : index.value().array()) {
        const auto *path = item.find("path"), *name = item.find("name"), *w = item.find("width"),
                   *h = item.find("height");
        if (path == nullptr || name == nullptr || w == nullptr || h == nullptr || !path->string().starts_with(kFolder))
            continue;
        const std::string rest = path->string().substr(kFolder.size());
        pictures_.push_back({path->string(), name->string(), rest.substr(0, rest.find('/')),
                             static_cast<int>(w->integer()), static_cast<int>(h->integer())});
    }
    return pictures_;
}

void Workspace::textures() {
    OpenLevel* l = e_.level();
    if (l == nullptr) return;
    const Document& d = *l->doc;
    const auto& all = all_pictures();
    // Which ones: those of this level, of another one, or all.
    ImGui::SetNextItemWidth(style::px(170.f));
    const std::string shown = texture_level_.empty()  ? tr("editor.textures.here")
                              : texture_level_ == "*" ? tr("editor.textures.all")
                                                      : texture_level_;
    if (ImGui::BeginCombo("##level", shown.c_str(), ImGuiComboFlags_HeightLarge)) {
        if (style::combo_item(tr("editor.textures.here"), texture_level_.empty())) texture_level_.clear();
        if (style::combo_item(tr("editor.textures.all"), texture_level_ == "*")) texture_level_ = "*";
        ImGui::Separator();
        std::set<std::string> levels;
        for (const Picture& p : all) levels.insert(p.level);
        for (const std::string& name : levels)
            if (style::combo_item(name.c_str(), texture_level_ == name)) texture_level_ = name;
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (style::icon_button("own", Icon::Add, false, tr("editor.textures.own"))) ask_to_import({});
    ImGui::SameLine();
    const bool can_paint = !l->chosen.no_geometry() && !e_.texture.empty();
    std::string label = tr("editor.do.paint_chosen");
    // In a narrow window only its icon.
    if (style::button_width(label.c_str(), {.icon = Icon::Paint}) + style::px(110.f) > ImGui::GetContentRegionAvail().x)
        label = "##" + label;
    const float button = style::button_width(label.c_str(), {.icon = Icon::Paint});
    const float room = ImGui::GetContentRegionAvail().x - button - style::px(8.f);
    if (ImGui::BeginChild("find", {std::max(room, style::px(80.f)), ImGui::GetFrameHeight()}))
        style::search("##search", tr("editor.search"), texture_search_.data(), texture_search_.size());
    ImGui::EndChild();
    ImGui::SameLine();
    if (style::button(label.c_str(), {.weight = style::Weight::Primary,
                                      .icon = Icon::Paint,
                                      .key = "Shift+T",
                                      .tip = tr("editor.do.paint_chosen.tip"),
                                      .blocked = can_paint ? nullptr : tr("editor.textures.choose_both")}))
        e_.run_action("paint_chosen");

    struct Entry {
        const std::string* name;
        int width, height;
    };
    std::vector<Entry> list;
    const std::string search = texture_search_.data();
    if (texture_level_.empty()) {
        d.textures().each([&](Id, const TextureEntry& t) {
            if (fits_search(search, t.name)) list.push_back({&t.name, t.width(), t.height()});
        });
    } else {
        std::set<std::string_view> seen;  // most pictures are there again in the next levels
        for (const Picture& p : all)
            if ((texture_level_ == "*" || p.level == texture_level_) && fits_search(search, p.name) &&
                seen.insert(p.name).second)
                list.push_back({&p.name, p.width, p.height});
    }
    std::sort(list.begin(), list.end(), [](const Entry& a, const Entry& b) { return *a.name < *b.name; });
    if (!ImGui::BeginChild("pictures")) return ImGui::EndChild();
    const float side = style::px(76.f), line = ImGui::GetTextLineHeight() + style::px(4.f), gap = style::px(6.f);
    const int columns = std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x + gap) / (side + gap)));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
    ImGuiListClipper clipper;
    clipper.Begin((static_cast<int>(list.size()) + columns - 1) / columns, side + line + gap);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    while (clipper.Step())
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
            for (int column = 0; column < columns; ++column) {
                const std::size_t i = static_cast<std::size_t>(row * columns + column);
                if (i >= list.size()) break;
                const Entry& t = list[i];
                if (column > 0) ImGui::SameLine();
                ImGui::PushID(static_cast<int>(i));
                const ImVec2 at = ImGui::GetCursorScreenPos();
                const bool pressed = ImGui::InvisibleButton("picture", {side, side + line});
                const bool on = e_.texture == *t.name, lit = ImGui::IsItemHovered();
                draw->AddRectFilled(at, {at.x + side, at.y + side}, style::kField, style::px(3.f));
                if (const view::Texture picture = e_.host.textures().level_texture(d.name(), *t.name)) {
                    const float k =
                        side / static_cast<float>(std::max({picture.width, picture.height, std::uint16_t{1}}));
                    const ImVec2 size{static_cast<float>(picture.width) * k, static_cast<float>(picture.height) * k};
                    const ImVec2 from{at.x + (side - size.x) * 0.5f, at.y + (side - size.y) * 0.5f};
                    draw->AddImage(static_cast<ImTextureID>(picture.id.value), from,
                                   {from.x + size.x, from.y + size.y});
                }
                if (on || lit)
                    draw->AddRect(at, {at.x + side, at.y + side}, on ? style::kAccentHover : style::kSecondary,
                                  style::px(3.f), style::px(on ? 2.5f : 1.f));
                draw->AddText({at.x, at.y + side + style::px(1.f)}, on ? style::kText : style::kSecondary,
                              style::shortened(*t.name, side).c_str());
                if (pressed) e_.texture = *t.name;
                if (lit) {
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                        e_.texture = *t.name;
                        if (!l->chosen.no_geometry()) e_.run_action("paint_chosen");
                    }
                    style::item_tip((*t.name + "   " + std::to_string(t.width) + " x " + std::to_string(t.height) +
                                     "\n" + tr("editor.textures.tip"))
                                        .c_str());
                }
                if (ImGui::BeginPopupContextItem("menu")) {
                    if (ImGui::MenuItem(tr("editor.textures.select_faces"))) {
                        Selection faces;
                        const Id id = d.texture_by_name(*t.name);
                        d.polygons().each([&](Id p, const Polygon& polygon) {
                            if (id != kNone && polygon.texture == id && polygon.textured()) faces.polygons.insert(p);
                        });
                        e_.set_mode(Mode::Faces);
                        e_.choose(faces);
                    }
                    ImGui::EndPopup();
                }
                ImGui::PopID();
            }
    ImGui::PopStyleVar();
    if (list.empty())
        style::empty_state(
            tr(!search.empty() || !texture_level_.empty() ? "editor.textures.none" : "editor.textures.empty"));
    ImGui::EndChild();
}

}  // namespace blasto::editor
