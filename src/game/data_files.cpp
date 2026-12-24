#include "game/data_files.h"

#include "engine/log/sh_log.h"
#include "formats/blasto/texture.h"
#include "formats/open/report.h"

namespace blasto {

fmt::Bytes bytes_of(const std::string& text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

bool is_from_mod(const DataSource& data, const std::string& path) { return data.from_mod && data.from_mod(path); }

std::optional<DataFile> read_data_file(const DataSource& data, const std::string& open_path,
                                       const std::string& raw_path) {
    if (!data.read) return std::nullopt;
    const bool raw_first = is_from_mod(data, raw_path) && !is_from_mod(data, open_path);
    for (const bool raw : {raw_first, !raw_first}) {
        const std::string& path = raw ? raw_path : open_path;
        if (auto bytes = data.read(path)) return DataFile{path, std::move(*bytes), raw};
    }
    return std::nullopt;
}

open::FindPicture pictures_in(const DataSource& data, std::string folder) {
    return [&data, folder = std::move(folder)](std::string_view name) -> std::optional<open::Picture> {
        const std::string path = "convert/textures/" + folder + "/" + fmt::texture_file_name(name) + ".png";
        const auto file = data.read(path);
        const auto size = file ? open::png_size(bytes_of(*file)) : std::nullopt;
        return size ? std::optional(open::Picture{path, *size}) : std::nullopt;
    };
}

void log_notes(const std::string& path, const open::Report& report) {
    for (const std::string& note : report.notes) SH_LOG_WARN(MAP, "%s: %s", path.c_str(), note.c_str());
    if (report.notes_left_out != 0) SH_LOG_WARN(MAP, "%s: and %zu more", path.c_str(), report.notes_left_out);
}

}  // namespace blasto
