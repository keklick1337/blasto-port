// What the game's own files say about the things a level can hold: characters, models, scripts. Taken from a world that
// is only started, never played.
#pragma once

#include "editor/document/parameters.h"
#include "game/actors/characters.h"
#include "formats/blasto/blo.h"
#include "formats/blasto/bof.h"
#include "game/world.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::editor {

struct ScriptName {
    std::string name;
    std::string module, item, file;
    bool loaded = false;  // when this level begins; the others come when a placement needs them
};
struct Character {
    std::string name;
    bool in_table = false;  // of the characters; else only a model
    bool bones = false;
    std::int32_t health = 0, active_range = 7000, view_range = 0;
    Vec3i size;
    std::int32_t frame = 0;  // of its first animation
};

class Knowledge {
public:
    // Begins the level in a world of its own: some tenths of a second. A number without a level, or a level that cannot
    // be read, leaves the scripts of the level out.
    Knowledge(DataSource data, std::int32_t level);
    ~Knowledge();

    // Everything that can be placed, by name.
    const std::vector<Character>& characters() const { return characters_; }
    const Character* character(std::string_view name) const;
    bool has_model(std::string_view name) const;
    // What a placement of this is for: an enemy is one that the table of characters knows.
    Role role(std::string_view object, std::string_view script) const;
    const fmt::SkinModel* skin(std::string_view name) const;
    const fmt::StaticModel* rigid(std::string_view name) const;
    // Those that can be started on an object, each name once: the ones of the level first.
    const std::vector<ScriptName>& scripts() const { return scripts_; }
    const ScriptName* script(std::string_view name) const;
    std::optional<std::string> script_text(const std::string& name) const;
    const std::vector<std::string>& effects() const { return effects_; }  // scripts for polygons

private:
    DataSource data_;
    std::unique_ptr<World> world_;
    std::vector<Character> characters_;
    std::map<std::string, std::size_t, std::less<>> by_name_, script_by_name_;
    std::vector<ScriptName> scripts_;
    std::vector<std::string> effects_;
    std::map<std::string, std::string, std::less<>> effect_files_;
};

}  // namespace blasto::editor
