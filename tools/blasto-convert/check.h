#pragma once

#include "formats/blasto/data_view.h"
#include "formats/common/status.h"
#include "formats/open/options.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace blasto::convert {

enum class Kind { Level, StaticModel, SkinModel };

std::optional<std::vector<std::uint8_t>> read_file(const std::filesystem::path& path);
fmt::Bytes bytes_of(const std::string& text);
// A model with bones tells it by itself; otherwise the writer's note in the file, then the folder "models".
Kind kind_of(const std::filesystem::path& path, fmt::Bytes glb);
// Pictures where the game looks for those of this file: textures/ beside the folder of the file, then in `data`.
open::FindPicture pictures_for(const std::filesystem::path& path, Kind kind, const std::filesystem::path& data);

// Prints what the game makes of the file and what is wrong with it. False: the game cannot use it.
bool check(const std::filesystem::path& path, const std::filesystem::path& data);

}  // namespace blasto::convert
