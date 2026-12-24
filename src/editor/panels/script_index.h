// All scripts of the disc and of the mods: where they are, their texts, and what starts them. No interface.
#pragma once

#include "game/level/geometry.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sh::vfs {
class Vfs;
}

namespace blasto::editor {

struct ScriptInfo {
    std::string name, kind;            // "ENDPLAT", "OBJ"
    std::string module, item;          // "DYLAN", "COMMON"; both "" for one written by hand
    std::string path;                  // of its file, below gamedata/
    std::int32_t start = 0, size = 0;  // its addresses in the item; size 0: only a name of the next one's code
};

struct ScriptHit {
    std::string path;
    int line = 0;    // from 1
    int column = 0;  // byte
    std::string text;
};

// Something that starts a script or stands on it.
struct ScriptUse {
    enum class By { Script, Placement, Object } by = By::Script;
    std::string path;  // Script: the file with the command
    int line = 0;
    std::string text;   // its line; the name of what is placed
    std::string level;  // Placement, Object
    int index = 0;      // in the level's list of placements or objects
};

class ScriptIndex {
public:
    ScriptIndex(const sh::vfs::Vfs& files, GeometryCache& geometry, const LevelTable& levels);

    // By module and item in the order of the disc, those written by hand first.
    const std::vector<ScriptInfo>& all() const { return scripts_; }
    // The script a name stands for, seen from another one: its own item, the item COMMON of its module, any.
    const ScriptInfo* find(std::string_view name, const ScriptInfo* from = nullptr) const;
    const ScriptInfo* by_path(std::string_view path) const;
    // The one with this address, counted as in `from`: below 0x100000 in its item, above it in COMMON of the module.
    const ScriptInfo* at_address(std::int32_t address, const ScriptInfo& from) const;
    // "" when there is no file.
    const std::string& text(const std::string& path) const;

    // Lines with this text, upper and lower case the same.
    std::vector<ScriptHit> search(std::string_view text, std::size_t limit = 500) const;
    // Commands of other scripts that start it by name or address, placements of all levels, and with `objects` the
    // levels' moving objects (that reads every level: seconds the first time).
    std::vector<ScriptUse> uses(const ScriptInfo& script, bool objects = false);
    // Scripts the placements of a level start, without repeats.
    std::vector<const ScriptInfo*> of_level(std::string_view level);

private:
    struct Reference {         // of a command in a text
        std::size_t from = 0;  // the script it stands in
        int line = 0;
        std::string name;  // or
        std::int32_t address = -1;
    };
    void read_module(const std::string& directory);
    void read_by_hand(const std::string& directory);
    void find_references();
    const fmt::LevelPlacement* placement(int id);

    const sh::vfs::Vfs& files_;
    GeometryCache& geometry_;
    const LevelTable& levels_;
    std::vector<ScriptInfo> scripts_;
    std::map<std::string, std::string, std::less<>> texts_;
    std::optional<std::vector<Reference>> references_;
};

}  // namespace blasto::editor
