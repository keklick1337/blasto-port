#include "editor/ui/widgets.h"

#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <sstream>

namespace blasto::editor {
namespace {

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

}  // namespace

std::string chord_name(int key) { return key == 0 ? std::string() : ImGui::GetKeyChordName(key); }

bool fits_search(const std::string& search, const std::string& text) {
    if (search.empty()) return true;
    const std::string where = lower(text);
    std::istringstream words(lower(search));
    for (std::string word; words >> word;)
        if (where.find(word) == std::string::npos) return false;
    return true;
}

bool choice_field(const char* id, std::string& value, const std::vector<Choice>& choices, bool mixed, bool free_text,
                  const char* empty) {
    static std::array<char, 64> search{};
    static int at = 0;
    ImGui::PushID(id);
    const float width = ImGui::CalcItemWidth();
    bool changed = false;
    const std::string shown = mixed ? "\xE2\x80\x94" : value.empty() ? empty : value;
    ImGui::SetNextItemWidth(width);
    ImGui::SetNextWindowSizeConstraints({std::max(width, style::px(260.f)), 0.f}, {style::px(520.f), style::px(420.f)});
    if (ImGui::BeginCombo("##field", shown.c_str(), ImGuiComboFlags_HeightLargest)) {
        const bool appears = ImGui::IsWindowAppearing();
        if (appears) search[0] = 0, at = 0, ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-1.f);
        if (ImGui::InputTextWithHint("##search", tr("editor.search"), search.data(), search.size())) at = 0;
        std::vector<const Choice*> found;
        for (const Choice& c : choices)
            if (fits_search(search.data(), c.name + " " + c.note)) found.push_back(&c);
        if (appears && search[0] == 0)
            for (std::size_t i = 0; i < found.size(); ++i)
                if (found[i]->name == value) at = static_cast<int>(i);
        const int count = static_cast<int>(found.size());
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) at = std::min(at + 1, count - 1);
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) at = std::max(at - 1, 0);
        const bool moved = appears || ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_UpArrow);
        const bool enter = ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter);
        const auto take = [&](const std::string& name) {
            changed = value != name || mixed;
            value = name;
            ImGui::CloseCurrentPopup();
        };
        if (enter && count > 0)
            take(found[static_cast<std::size_t>(std::clamp(at, 0, count - 1))]->name);
        else if (enter && free_text && search[0] != 0)
            take(search.data());
        if (ImGui::BeginChild("list", {0.f, style::px(320.f)})) {
            ImGuiListClipper clipper;
            clipper.Begin(count);
            if (moved && count > 0) clipper.IncludeItemByIndex(std::clamp(at, 0, count - 1));
            while (clipper.Step())
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                    const Choice& c = *found[static_cast<std::size_t>(i)];
                    ImGui::PushID(i);
                    if (ImGui::Selectable("##row", i == at, ImGuiSelectableFlags_AllowOverlap)) take(c.name);
                    if (moved && i == at) ImGui::SetScrollHereY();
                    ImGui::SameLine(style::px(6.f));
                    ImGui::PushStyleColor(ImGuiCol_Text, c.ink != 0 ? c.ink : style::kText);
                    ImGui::TextUnformatted(c.name.empty() ? empty : c.name.c_str());
                    ImGui::PopStyleColor();
                    if (!c.note.empty()) {
                        const float w = ImGui::CalcTextSize(c.note.c_str()).x;
                        ImGui::SameLine(std::max(ImGui::GetWindowWidth() - w - style::px(20.f), style::px(110.f)));
                        ImGui::PushStyleColor(ImGuiCol_Text, style::kDisabled);
                        ImGui::TextUnformatted(c.note.c_str());
                        ImGui::PopStyleColor();
                    }
                    ImGui::PopID();
                }
            if (count == 0) style::note("%s", tr(free_text ? "editor.choice.enter" : "editor.choice.none"));
        }
        ImGui::EndChild();
        ImGui::EndCombo();
    }
    ImGui::PopID();
    return changed;
}

bool colour_field(const char* id, std::uint8_t& r, std::uint8_t& g, std::uint8_t& b) {
    std::array<float, 3> c{static_cast<float>(r) / 255.f, static_cast<float>(g) / 255.f, static_cast<float>(b) / 255.f};
    if (!ImGui::ColorEdit3(id, c.data(), ImGuiColorEditFlags_Uint8)) return false;
    const auto byte = [](float v) { return static_cast<std::uint8_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
    r = byte(c[0]), g = byte(c[1]), b = byte(c[2]);
    return true;
}

bool text_field(const char* id, std::string& value, std::size_t most, const char* hint) {
    // What is typed belongs to the field that is active until it is left.
    static std::array<char, 256> typed{};
    static ImGuiID active = 0;
    const ImGuiID own = ImGui::GetID(id);
    std::array<char, 256> shown{};
    std::snprintf(shown.data(), shown.size(), "%s", value.c_str());
    char* buffer = active == own ? typed.data() : shown.data();
    ImGui::InputTextWithHint(id, hint, buffer, std::min(most + 1, shown.size()), ImGuiInputTextFlags_AutoSelectAll);
    if (ImGui::IsItemActivated())
        typed = shown, active = own;
    else if (active != own && ImGui::IsItemActive())
        typed = shown, active = own;
    if (!ImGui::IsItemDeactivatedAfterEdit()) {
        if (active == own && !ImGui::IsItemActive()) active = 0;
        return false;
    }
    active = 0;
    if (value == typed.data() && buffer == typed.data()) return false;
    value = buffer;
    return true;
}

}  // namespace blasto::editor
