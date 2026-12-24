#pragma once

#include "formats/common/status.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// The first start: a disc image of the game becomes gamedata/convert/, which the port runs from
// (docs/ARCHITECTURE.md, section 3; the files are described in docs/FORMATS.md, "Imported data").
namespace blasto::import {

// Stands in version.json. Raise it when the files change: the game then imports again.
inline constexpr int kImportVersion = 6;
inline constexpr std::string_view kGameId = "SCUS-944.12";

// Called on the thread that called import_disc(). `stage` is what is worked on ("LEVEL1/BLF/SPORT1.BLF"), `fraction`
// runs from 0 to 1. It must not throw.
using ProgressFn = std::function<void(std::string_view stage, double fraction)>;

// Files that have no converted form: broken or of an older version, and the game does not use them.
struct Skipped {
    std::string path;
    std::string reason;
};

struct Report {
    std::uint64_t files = 0;
    std::uint64_t bytes = 0;
    std::vector<Skipped> skipped;
};

struct Request {
    std::filesystem::path image;   // .cue, .bin (2352 bytes per sector) or a .zip that holds them
    std::filesystem::path output;  // .../gamedata/convert; replaced as a whole when the import succeeds
    // Also the files of the disc as they are, below raw/. The game does not need them; tools and tests do.
    bool keep_raw = false;
    unsigned threads = 0;                       // 0: one for each processor
    const std::atomic<bool>* cancel = nullptr;  // true: stop with the error "cancelled"
};

// Works in a temporary directory beside `output` and renames it at the end, so a failure leaves the old data in place.
// Refuses to replace a directory that is not empty and was not made by an import.
sh::Result<Report> import_disc(const Request& request, const ProgressFn& progress);

// The import version of the data in `output`; null when there is none, or none that was finished.
std::optional<int> installed_version(const std::filesystem::path& output);

// True when the image can be read and holds the supported release of the game. `why_not` gets the reason otherwise.
bool is_game_disc(const std::filesystem::path& image, std::string* why_not = nullptr);

// The first image of the game among the .cue, .zip and .bin files of these directories.
std::optional<std::filesystem::path> find_game_disc(const std::vector<std::filesystem::path>& directories);

}  // namespace blasto::import
