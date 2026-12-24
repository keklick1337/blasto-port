// The imported data beside the program: whether it is there, where a disc image could be, and the import.
#pragma once

#include "import/import.h"

#include <filesystem>
#include <optional>
#include <vector>

namespace blasto::app {

// True when gamedata/convert holds what this version of the program reads.
bool data_installed(const std::filesystem::path& gamedata);

bool writable(const std::filesystem::path& directory);

// The gamedata directory that holds convert/: the program's, or one of the user's when the program lies where he may
// not write.
std::filesystem::path data_directory(const std::filesystem::path& program_dir, const std::filesystem::path& user_dir);

// The image given on the command line, the one used last, or the first found beside the program, in its folder data/,
// in the user's folder or in the current one.
std::optional<std::filesystem::path> find_image(const std::filesystem::path& given, const std::filesystem::path& last,
                                                const std::vector<std::filesystem::path>& directories);

// The request for import_disc() with everything the program needs (the translator of the scripts).
import::Request import_request(const std::filesystem::path& image, const std::filesystem::path& gamedata);

// --import: without a window, progress on the standard output. Returns the exit code.
int import_from_command_line(const std::filesystem::path& image, const std::filesystem::path& program_dir,
                             const std::filesystem::path& user_dir);

}  // namespace blasto::app
