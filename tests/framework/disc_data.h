#pragma once

#include "import/import.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

// Where the tests find what comes from the player's disc (docs/BUILDING.md, "Tests"). Nothing of it is in the
// repository; a case that needs it is skipped without it.
namespace blasto::test {

// Whether the folder was made by the import of this version: the leftovers of an older one hold only half of what the
// tests look for.
inline bool import_is_current(const std::filesystem::path& root) {
    std::ifstream file(root / "version.json");
    const std::string text(std::istreambuf_iterator<char>(file), {});
    return text.find("\"import_version\": " + std::to_string(import::kImportVersion) + ",") != std::string::npos;
}

// What an import made (gamedata/convert): BLASTO_DATA, else .tmp/conv of the checkout. Empty when there is none.
inline std::filesystem::path imported_data(const std::filesystem::path& work_dir) {
    const char* given = std::getenv("BLASTO_DATA");
    const std::filesystem::path root = given != nullptr ? std::filesystem::path(given) : work_dir / "conv";
    if (given == nullptr && !import_is_current(root)) return {};
    std::error_code error;
    return std::filesystem::is_regular_file(root / "version.json", error) ? root : std::filesystem::path();
}

// The files of the disc as they are: only `blasto-import --raw` writes them. Empty when there are none.
inline std::filesystem::path disc_files(const std::filesystem::path& work_dir) {
    const std::filesystem::path root = imported_data(work_dir);
    std::error_code error;
    return !root.empty() && std::filesystem::is_directory(root / "raw", error) ? root / "raw" : std::filesystem::path();
}

// The file of a path below gamedata: the scripts are the repository's, all else is the import's.
inline std::filesystem::path data_file(const std::filesystem::path& imported, std::string_view path) {
    if (path.starts_with("scripts/")) return std::filesystem::path(BL_GAMEDATA) / path;
    return imported / (path.starts_with("convert/") ? path.substr(8) : path);
}

}  // namespace blasto::test
