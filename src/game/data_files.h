#pragma once

#include "formats/blasto/data_view.h"
#include "formats/open/picture.h"
#include "formats/open/report.h"
#include "game/world.h"

#include <optional>
#include <string>
#include <string_view>

// The game's data in files of ordinary formats, and the same as the disc has it (docs/FORMATS.md, "Imported data").
namespace blasto {

fmt::Bytes bytes_of(const std::string& text);
bool is_from_mod(const DataSource& data, const std::string& path);

struct DataFile {
    std::string path;
    std::string bytes;
    bool raw = false;  // as on the disc
};
// The open file, or the one of the disc's format when there is no open one or a mod brings only the latter.
std::optional<DataFile> read_data_file(const DataSource& data, const std::string& open_path,
                                       const std::string& raw_path);

// Sizes of pictures in a folder below convert/textures, for levels and models made in another program: "<name>.png".
open::FindPicture pictures_in(const DataSource& data, std::string folder);
// What a reader had to guess goes to the log.
void log_notes(const std::string& path, const open::Report& report);

}  // namespace blasto
