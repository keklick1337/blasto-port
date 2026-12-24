#pragma once

#include "formats/blasto/blf.h"
#include "formats/blasto/texture.h"
#include "formats/open/picture.h"
#include "import/game_disc.h"
#include "import/output.h"
#include "import/tasks.h"

#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The parts of the import. Each writes below its own directory of the output. A file that has no converted form is
// reported with Output::skip; only a failure to read the disc or to write a file ends the import.
namespace blasto::import {

using Bytes = std::span<const std::uint8_t>;

// textures/: every picture as PNG. TIM files keep their archive path; pictures inside models and levels lie in a
// directory named like the file. textures/index.json lists them all.
class TextureExport {
public:
    explicit TextureExport(Output& output) : output_(output) {}

    sh::Result<void> convert_tim(const std::string& path, Bytes file);
    sh::Result<void> add_level(const std::string& path, const fmt::Level& level);
    sh::Result<void> add_model(const std::string& path, const std::vector<fmt::Texture>& textures);
    sh::Result<void> finish();
    // After finish(): the picture that the game takes for a name of a level's list when the level has none itself, as
    // a file in levels/ refers to it.
    std::optional<open::Picture> find(std::string_view name) const;

private:
    struct Entry {
        std::string path;    // of the PNG, without the extension
        std::string source;  // file of the archive
        std::string name;    // in the level's texture list
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        std::uint32_t bits = 0;
        std::size_t palettes = 0;
        bool holes = false;
        bool translucent = false;
        bool solid = false;
        std::uint32_t vram_x = 0;
        std::uint32_t vram_y = 0;
    };

    sh::Result<void> add(const std::string& path, const std::string& source, const fmt::Texture& texture);

    Output& output_;
    std::mutex mutex_;
    std::vector<Entry> entries_;
};

// levels/<NAME>.glb and .json, models/<NAME>.glb, demos/<NAME>.json and levels.json: what the game reads instead of the
// files of the disc.
class OpenExport {
public:
    // The files of the archive, by their paths.
    struct Archive {
        std::function<bool(const std::string& path)> has;
        std::function<sh::Result<ByteVector>(const std::string& path)> read;
    };

    OpenExport(Archive archive, Output& output, TextureExport& textures)
        : archive_(std::move(archive)), output_(output), textures_(textures) {}

    // True when it was one of its files.
    static bool handles(std::string_view path);
    sh::Result<void> convert(const std::string& path, Bytes file);
    // The levels need the sizes of all pictures, so they are written after TextureExport::finish().
    std::vector<Task> level_tasks();
    // `titles`: by level number.
    sh::Result<void> write_level_list(const std::map<std::int32_t, std::vector<std::string>>& titles);

private:
    sh::Result<void> write_level(const std::string& path, const fmt::Level& level);

    Archive archive_;
    Output& output_;
    TextureExport& textures_;
    std::mutex mutex_;
    std::map<std::string, fmt::Level> levels_;  // by archive path, without the pixels of the pictures
};

// sounds/<BANK>/NNN.wav for each sample, sounds/<BANK>.json for programs, tones and the table of sounds.
sh::Result<void> convert_sound_bank(const std::string& path, Bytes header, Bytes body, Output& output);

// music/<NAME>.json: the sequences as lists of events.
sh::Result<void> convert_music(const std::string& path, Bytes file, Output& output);

// speech/<NAME>/NNN.wav for each line and speech/<NAME>.json, from XA/<NAME>.XH and .XA.
sh::Result<std::vector<Task>> speech_tasks(const GameDisc& disc, Output& output);

// movies/<NAME>.STR: the sectors as they are, 2352 bytes each, because the sound lies between the pictures.
sh::Result<std::vector<Task>> movie_tasks(const GameDisc& disc, Output& output);

// What stands in the program itself. tables/songs.json: the sound of each level.
sh::Result<void> convert_tables(Bytes program, Output& output);
// The lines shown when a level begins, by the number of the level.
sh::Result<std::map<std::int32_t, std::vector<std::string>>> read_titles(Bytes program);

}  // namespace blasto::import
