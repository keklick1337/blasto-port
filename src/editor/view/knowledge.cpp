#include "editor/view/knowledge.h"

#include "game/actors/actors.h"
#include "game/level/level_system.h"
#include "game/level/level_table.h"
#include "game/script/script_system.h"

#include <algorithm>
#include <set>

namespace blasto::editor {

Knowledge::Knowledge(DataSource data, std::int32_t level)
    : data_(data), world_(std::make_unique<World>(std::move(data))) {
    // A new level is not in the table before it is saved; the characters are the same in every level.
    const LevelTable& table = world_->level_table();
    const bool known = !table.name(level).empty();
    if (known || !table.levels().empty()) levels(*world_).begin_level(known ? level : table.levels().front().number);
    // The table of characters is filled by a script, and the scripts of the level are asked for by others.
    constexpr int kSettled = 20;
    for (int i = 0; i < kSettled; ++i) world_->tick({});

    ActorSystem& system = actors(*world_);
    std::set<std::string> names;
    for (const CharacterDef& c : system.characters()) {
        const std::string name(c.name.view());
        if (name.empty() || !names.insert(name).second) continue;
        Character out;
        out.name = name;
        out.in_table = true;
        out.health = c.health, out.active_range = c.active_range, out.view_range = c.view_range;
        out.size = {c.size.x, c.size.y, c.size.z};
        out.frame = std::max(c.first_frame(0), 0);
        characters_.push_back(std::move(out));
    }
    for (const char* directory : {"raw/LEVEL1/BOF", "raw/LEVEL1/BLO", "raw/LEVEL1/PRELOAD", "models"})
        for (const std::string& file : data_.list(directory)) {
            const std::size_t dot = file.rfind('.');
            const std::string kind = dot == std::string::npos ? std::string() : file.substr(dot);
            if (kind != ".BOF" && kind != ".BLO" && kind != ".glb") continue;
            const std::string name = file.substr(0, dot);
            if (name.size() > 8 || name[0] < 'A' || name[0] > 'Z' || !names.insert(name).second) continue;
            Character out;
            out.name = name;
            characters_.push_back(std::move(out));
        }
    std::erase_if(characters_, [&](Character& c) {
        c.bones = skin(c.name) != nullptr;
        return !c.bones && rigid(c.name) == nullptr;
    });
    std::sort(characters_.begin(), characters_.end(),
              [](const Character& a, const Character& b) { return a.name < b.name; });
    for (std::size_t i = 0; i < characters_.size(); ++i) by_name_.emplace(characters_[i].name, i);

    const ScriptLibrary& library = world_->scripts().library();
    std::map<std::string, std::string, std::less<>> effects;
    std::map<std::string, ScriptName> scripts;
    for (s32 i = 1; i <= library.item_count(); ++i) {
        const ScriptItem& item = library.item(i);
        for (const ScriptEntry& entry : item.entries) {
            const std::string kind(entry.kind.view());
            if (kind == "TAGGED") effects[std::string(entry.name.view())] = entry.file;
            if (kind != "OBJ") continue;
            ScriptName s{std::string(entry.name.view()), library.module(item.module).name,
                         std::string(item.name.view()), entry.file, known && item.loaded != 0};
            const auto [it, fresh] = scripts.emplace(s.name, s);
            // Of several the game takes the last one that is loaded, else the last (ScriptLibrary::provide_script).
            if (!fresh && (s.loaded || !it->second.loaded)) it->second = s;
        }
    }
    for (auto& [name, s] : scripts) scripts_.push_back(std::move(s));
    std::stable_sort(scripts_.begin(), scripts_.end(),
                     [](const ScriptName& a, const ScriptName& b) { return a.loaded && !b.loaded; });
    for (std::size_t i = 0; i < scripts_.size(); ++i) script_by_name_.emplace(scripts_[i].name, i);
    for (const auto& [name, file] : effects) effects_.push_back(name);
    effect_files_ = std::move(effects);
}

Knowledge::~Knowledge() = default;

const Character* Knowledge::character(std::string_view name) const {
    const auto it = by_name_.find(name);
    return it == by_name_.end() ? nullptr : &characters_[it->second];
}

const fmt::SkinModel* Knowledge::skin(std::string_view name) const {
    const Name8 key = model_key(name);
    return is_rigid_by_name(key.view()) ? nullptr : actors(*world_).files().skin(key);
}
const fmt::StaticModel* Knowledge::rigid(std::string_view name) const {
    return actors(*world_).files().rigid(model_key(name));
}
Role Knowledge::role(std::string_view object, std::string_view script) const {
    const Role by_name = role_of(object, script, false);
    if (by_name != Role::Enemy) return by_name;
    const Character* known = character(object);
    // BLASTO and the sets of his animations are characters too.
    return known != nullptr && known->in_table && !object.starts_with("BLAS") ? Role::Enemy : Role::Object;
}

bool Knowledge::has_model(std::string_view name) const {
    return !name.empty() && (by_name_.contains(name) || skin(name) != nullptr || rigid(name) != nullptr);
}

const ScriptName* Knowledge::script(std::string_view name) const {
    const auto it = script_by_name_.find(name);
    return it == script_by_name_.end() ? nullptr : &scripts_[it->second];
}

std::optional<std::string> Knowledge::script_text(const std::string& name) const {
    const ScriptName* s = script(name);
    if (s != nullptr) return data_.read(s->file);
    const auto effect = effect_files_.find(name);
    return effect != effect_files_.end() ? data_.read(effect->second) : std::nullopt;
}

}  // namespace blasto::editor
