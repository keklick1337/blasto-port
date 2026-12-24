// The files of a level as the editor reads and writes them, and the mod they go into.
#pragma once

#include "editor/document/document.h"
#include "editor/view/knowledge.h"
#include "formats/common/status.h"
#include "game/world.h"

#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace blasto::editor {

struct LevelFiles {
    std::shared_ptr<const fmt::Level> level;
    fmt::LevelPlacement placement;
};
// As the game would load it.
sh::Result<LevelFiles> load_level(const DataSource& data, const std::string& name);
// By path below gamedata/.
sh::Result<std::map<std::string, std::string>> write_level_files(const DataSource& data, const std::string& name,
                                                                 const fmt::Level& level,
                                                                 const fmt::LevelPlacement& placement);

fmt::Level empty_level();
fmt::LevelPlacement empty_placement();
// A floor with a start point on it, as the first step.
std::unique_ptr<Document> new_document(const std::string& name);

// `files` (paths below gamedata/) lie over the others, as those of one more mod.
DataSource with_files(DataSource below, std::map<std::string, std::string> files);

// The picture of that name from the level that has one; null when no level does. The size is that of the picture the
// game shows for the name, for a picture that is only a file.
std::shared_ptr<const fmt::Texture> picture_by_name(const DataSource& data, const std::string& name, int width,
                                                    int height);

// The script most things of this kind have in the level, else one with the name of the thing.
std::string usual_script(const Document& document, const Knowledge& knowledge, const std::string& object);

// A folder with a mod.json for a mod of levels.
sh::Result<void> make_mod(const std::filesystem::path& mods, const std::string& id, const std::string& name);

}  // namespace blasto::editor
