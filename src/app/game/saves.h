// The player's saved games: files in <user>/saves. A file begins with named values one can read (and a menu shows), then
// comes the state of the whole world.
#pragma once

#include "formats/common/status.h"
#include "game/world.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::app {

struct SaveInfo {
    std::filesystem::path file;
    std::string level_name;  // SPORT1; survives another order of the levels
    std::string place;       // the title of a level that a mod has added
    s32 lives = 0, continues = 0, health = 0;
    s32 babes_saved = 0;     // in the whole game
    s32 play_seconds = 0;    // in this level
    bool automatic = false;
    std::optional<u32> checksum;  // of the state; missing in files of the first versions
    std::string date;        // "2026-12-23 10:17", local time
};

// A place for a saved game. Slot N is the file 000N.save; the automatic ones have no number.
struct SaveSlot {
    int number = 0;
    std::filesystem::path file;
    std::optional<SaveInfo> info;  // empty: nothing there, or `damaged`
    bool damaged = false;

    bool used() const { return info.has_value() || damaged; }
};

// The name the save screen of the original gives a level: "SPACE PORT 1". Others show their own.  // [D_8007950C]
std::string_view place_name(std::string_view level_name);

class Saves {
public:
    explicit Saves(std::filesystem::path directory) : directory_(std::move(directory)) {}

    // Newest first; the automatic one before the others.
    std::vector<SaveInfo> list() const;
    static constexpr int kSlots = 10;
    // The numbered slots, those above kSlots only when they are used; before them, unless one is to be saved into, what
    // the program has saved by itself, and at the end files with names of their own.
    std::vector<SaveSlot> slots(bool to_save) const;
    std::filesystem::path slot_file(int number) const;

    // `file` empty: the first slot that is free, or auto.save. Written beside the old one first, so a full disk loses nothing.
    sh::Result<std::filesystem::path> write(const World& world, bool automatic, const std::filesystem::path& file = {}) const;
    static sh::Result<SaveInfo> read_info(const std::filesystem::path& file);
    // The state for World::load_state().
    static sh::Result<std::vector<u8>> read_state(const std::filesystem::path& file);
    // Written when a phone's player goes to another program, beside the one of the level's beginning.
    std::filesystem::path left_file() const { return directory_ / "left.save"; }
    static sh::Result<void> remove(const std::filesystem::path& file);
    // The picture beside a saved game, a PNG. A game that is saved again has none until it is given one.
    static std::filesystem::path picture_file(const std::filesystem::path& save);
    static void write_picture(const std::filesystem::path& save, const std::vector<u8>& png);

private:
    std::filesystem::path directory_;
};

}  // namespace blasto::app
