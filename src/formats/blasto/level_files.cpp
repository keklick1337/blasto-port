#include "formats/blasto/level_files.h"

#include <algorithm>
#include <charconv>

namespace blasto::fmt {
namespace {

constexpr std::int32_t kMaxLinkDistance = 32000;
constexpr std::int32_t kMapMagic = 0x29A;
constexpr std::int64_t kMapRecordBytes = 40;

std::vector<std::string_view> split(std::string_view text, std::string_view separators) {
    std::vector<std::string_view> out;
    std::size_t at = 0;
    while ((at = text.find_first_not_of(separators, at)) != std::string_view::npos) {
        const std::size_t end = std::min(text.find_first_of(separators, at), text.size());
        out.push_back(text.substr(at, end - at));
        at = end;
    }
    return out;
}

bool to_number(std::string_view text, std::int32_t& out) {
    const auto result = std::from_chars(text.data(), text.data() + text.size(), out);
    return result.ec == std::errc{} && result.ptr == text.data() + text.size();
}

std::string_view as_text(Bytes file) { return {reinterpret_cast<const char*>(file.data()), file.size()}; }

}  // namespace

sh::Result<std::vector<LevelLink>> parse_level_links(Bytes file) {
    using Out = sh::Result<std::vector<LevelLink>>;
    std::vector<LevelLink> links;
    for (std::string_view line : split(as_text(file), "\r\n")) {
        const auto words = split(line, " \t");
        if (words.empty()) {
            continue;
        }
        if (words[0] == "End") {
            break;
        }
        LevelLink link;
        if (words.size() < 5 || !to_number(words[0], link.number) || !to_number(words[3], link.link_id) ||
            !to_number(words[4], link.distance)) {
            return Out::fail("LEVELS.LK: \"" + std::string(line) + "\"");
        }
        link.from = words[1];
        link.to = words[2];
        link.distance = std::min(link.distance, kMaxLinkDistance);
        links.push_back(std::move(link));
    }
    return Out::ok(std::move(links));
}

std::vector<std::string> parse_file_list(Bytes file) {
    std::vector<std::string> out;
    for (std::string_view word : split(as_text(file), " \t\r\n")) {
        if (word == "End") {
            break;
        }
        if (word != "filelist") {
            out.emplace_back(word);
        }
    }
    return out;
}

sh::Result<std::vector<MapPlacement>> parse_map_info(Bytes file) {
    using Out = sh::Result<std::vector<MapPlacement>>;
    const DataView view(file);
    std::vector<MapPlacement> maps;
    for (std::int64_t at = 0; at + kMapRecordBytes <= view.size(); at += kMapRecordBytes) {
        if (view.i32(at) != kMapMagic) {
            return Out::fail("MAPINFO: a record without its mark");
        }
        maps.push_back({view.i32(at + 4), view.i32(at + 8), view.i32(at + 12), view.i32(at + 16), view.i32(at + 20),
                        view.i32(at + 24)});
    }
    if (view.size() % kMapRecordBytes != 0) {
        return Out::fail("MAPINFO: a cut record");
    }
    return Out::ok(std::move(maps));
}

sh::Result<std::vector<std::uint16_t>> parse_key_demo(Bytes file) {
    using Out = sh::Result<std::vector<std::uint16_t>>;
    if (file.size() % 2 != 0) {
        return Out::fail("KEY: an odd size");
    }
    const DataView view(file);
    std::vector<std::uint16_t> out;
    for (std::int64_t at = 0; at < view.size(); at += 2) {
        out.push_back(view.u16(at));
    }
    return Out::ok(std::move(out));
}

sh::Result<std::vector<std::int32_t>> parse_animation_streams(Bytes file) {
    using Out = sh::Result<std::vector<std::int32_t>>;
    if (file.empty() || file.size() % 4 != 0) {
        return Out::fail("ANIMDAT: a size of " + std::to_string(file.size()));
    }
    const DataView view(file);
    std::vector<std::int32_t> out;
    for (std::int64_t at = 0; at < view.size(); at += 4) {
        out.push_back(view.i32(at));
    }
    return Out::ok(std::move(out));
}

}  // namespace blasto::fmt
