// The files of a mod that is being edited: where they may be written and how. No interface, no game.
#pragma once

#include "formats/common/status.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace blasto::editor {

// A path below gamedata/ a file of a mod may have: relative, '/' only, no empty, "." or ".." parts, nothing Windows
// would take for a drive or a device, and not mod.json.
bool valid_mod_path(std::string_view path);

// Writes the whole file: beside its place first, then renamed, so nobody ever sees half of it. Makes the folders. Fails
// for a path that is not valid or that leads out of the mod's folder (a symbolic link in it).
sh::Result<void> write_mod_file(const std::filesystem::path& mod_root, std::string_view path,
                                std::span<const std::uint8_t> bytes);
sh::Result<void> remove_mod_file(const std::filesystem::path& mod_root, std::string_view path);

// The text of mod.json with "scripts": true, without which a mod's Lua is not read. The same text when it is there.
sh::Result<std::string> manifest_with_scripts(std::string_view manifest);
// Puts that into the mod's mod.json; true when it had to be changed.
sh::Result<bool> allow_scripts(const std::filesystem::path& mod_root);

// Any file, in the same way: exports.
sh::Result<void> write_whole_file(const std::filesystem::path& file, std::span<const std::uint8_t> bytes);
sh::Result<std::string> read_whole_file(const std::filesystem::path& file);

inline std::span<const std::uint8_t> bytes_of(std::string_view text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

}  // namespace blasto::editor
