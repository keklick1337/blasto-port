// What the disc and the mods have, by name: scripts, pictures, models with their clips, sounds, levels. Every list is
// read when it is asked for first and kept until refresh(). Shared by the panels. No interface, no renderer.
#pragma once

#include "editor/panels/lua_language.h"
#include "editor/panels/script_index.h"
#include "game/actors/models.h"
#include "game/level/geometry.h"
#include "game/level/level_table.h"
#include "game/world.h"

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sh::vfs {
class Vfs;
}

namespace blasto::editor {

struct PictureInfo {
    std::string path;    // below convert/textures, without .png: "LEVEL1/BOF/BLASTO/00", "LEVEL1/TIM/BFONT.1"
    std::string source;  // file of the disc: "LEVEL1/BOF/BLASTO.BOF"
    std::string name;    // what polygons and scripts call it; "" for a model's
    std::string kind;    // folder: "BLF" levels, "BOF" bodies, "BLO" objects, "TIM", "PRELOAD", "MAPS"
    std::string owner;   // the level or model, "" for the others
    int width = 0, height = 0, bits = 0, palettes = 0;
    bool holes = false, translucent = false, solid = false;
};

struct Clip {
    int number = 0, first = 0, last = 0;
};
struct ModelInfo {
    std::string name;   // "BLASTO"; of a level's object: "SPORT1/DOOR"
    std::string level;  // of a level's object
    bool bones = false;
    std::vector<Clip> clips;
    int speed = 256;  // 256: a frame in every tick
};

class Library {
public:
    explicit Library(const sh::vfs::Vfs& files);
    // `data`: the files as the program reads them, with what it merges of several mods.
    Library(const sh::vfs::Vfs& files, DataSource data);

    const sh::vfs::Vfs& files() const { return files_; }
    const DataSource& data() const { return data_; }
    // A file by the path the game uses: as it is, else below convert/.
    std::optional<std::string> read(const std::string& path) const { return data_.read(path); }

    ScriptIndex& scripts();
    const std::vector<PictureInfo>& pictures();
    const PictureInfo* picture(std::string_view path);
    // Models with bones first, then the rigid ones, by name. Without the levels' own objects.
    const std::vector<ModelInfo>& models();
    // The moving objects of a level.
    std::vector<ModelInfo> objects_of(std::string_view level);
    const ModelInfo* model(std::string_view name);
    ModelFiles& model_files();
    GeometryCache& geometry();
    const LevelTable& level_table();
    const std::vector<std::string>& levels();       // those that have a file, in the game's order
    const std::vector<std::string>& sound_banks();  // file names: "AMFX"
    const std::vector<std::string>& music();        // "THEME"
    const lua::Content& content();

    // Everything is read again. What was given out before is gone.
    void refresh();
    unsigned revision() const { return revision_; }

private:
    void read_clips();
    std::vector<std::string> names_in(const std::string& directory, std::string_view extension) const;

    const sh::vfs::Vfs& files_;
    DataSource data_;
    unsigned revision_ = 0;
    std::unique_ptr<ScriptIndex> scripts_;
    std::unique_ptr<ModelFiles> model_files_;
    std::unique_ptr<LevelTable> level_table_;
    std::unique_ptr<GeometryCache> geometry_;
    std::optional<std::vector<PictureInfo>> pictures_;
    std::optional<std::vector<ModelInfo>> models_;
    std::optional<std::vector<std::string>> levels_, banks_, music_;
    std::optional<lua::Content> content_;
};

// The clips as frames of the model's own file, cut to those it has. The player's sets of animations (BLASTKF, BLASTE
// and so on) are declared with the frames they get when they are loaded into him.
std::vector<Clip> clips_in(const ModelInfo& model, const fmt::SkinModel& file);

// The clips of every character as the disc's script of characters declares them. `text`:
// scripts/chardef/.../chardef.lua.
struct CharacterClips {
    std::string character;
    int speed = 256;
    std::vector<Clip> clips;
};
std::vector<CharacterClips> read_clips(std::string_view text);

}  // namespace blasto::editor
