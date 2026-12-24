#include "import/converters.h"

#include "formats/blasto/data_view.h"
#include "formats/common/json.h"

namespace blasto::import {
namespace {

constexpr std::int64_t kProgramHeaderBytes = 0x800;  // of a PS-X EXE
constexpr std::int64_t kLoadAddressAt = 0x18;

// [800C15AC] The sound of each level.
constexpr std::int64_t kSongTable = 0x800C15AC;
constexpr std::int64_t kSongBytes = 0x50;
constexpr std::int64_t kSongs = 21;
constexpr std::int32_t kMaxBanks = 8;

// [800C4EF8] Level and address of its title, ended by the address 0; the lines of a title follow each other, an empty
// one ends them.
constexpr std::int64_t kTitleTable = 0x800C4EF8;
constexpr std::int64_t kMostTitles = 50;
constexpr std::int64_t kMostLines = 8, kLongestLine = 80;

}  // namespace

sh::Result<void> convert_tables(Bytes program, Output& output) {
    const fmt::DataView view(program);
    const std::int64_t load_address = view.u32(kLoadAddressAt);
    sh::json::Writer json(true);
    json.begin_array();
    for (std::int64_t i = 0; i < kSongs; ++i) {
        const std::int64_t at = kSongTable - load_address + kProgramHeaderBytes + i * kSongBytes;
        const std::int32_t banks = view.i32(at + 0x2C);
        json.inline_next().begin_object().member("level", view.text(at, 12));
        json.key("banks").begin_array();
        for (std::int32_t bank = 0; bank < banks && bank < kMaxBanks; ++bank) {
            json.value(view.text(at + 0x0C + bank * 4, 4));
        }
        json.end_array();
        json.member("music", view.text(at + 0x30, 12)).member("music_bank", view.text(at + 0x3C, 12));
        json.member("first_sound", view.i16(at + 0x48));
        json.member("reverb_type", view.i16(at + 0x4A)).member("reverb_depth", view.i16(at + 0x4C));
        json.member("ambient", view.i16(at + 0x4E)).end_object();
    }
    json.end_array();
    if (view.overrun()) {
        return sh::Result<void>::fail("BLASTO.EXE: the table of songs is not where it should be");
    }
    return output.write("tables/songs.json", json.str());
}

sh::Result<std::map<std::int32_t, std::vector<std::string>>> read_titles(Bytes program) {
    using Out = sh::Result<std::map<std::int32_t, std::vector<std::string>>>;
    const fmt::DataView view(program);
    const std::int64_t to_file = kProgramHeaderBytes - view.u32(kLoadAddressAt);
    std::map<std::int32_t, std::vector<std::string>> titles;
    for (std::int64_t i = 0; i < kMostTitles; ++i) {
        const std::int64_t entry = kTitleTable + to_file + i * 8;
        const std::int64_t address = view.u32(entry + 4);
        if (address == 0) break;
        std::vector<std::string>& lines = titles[view.i32(entry)];
        std::int64_t at = address + to_file;
        for (std::int64_t line = 0; line < kMostLines; ++line) {
            const std::string text = view.text(at, kLongestLine);
            if (text.empty()) break;
            lines.push_back(text);
            at += static_cast<std::int64_t>(text.size()) + 1;
        }
    }
    if (view.overrun()) return Out::fail("BLASTO.EXE: the titles of the levels are not where they should be");
    return Out::ok(std::move(titles));
}

}  // namespace blasto::import
