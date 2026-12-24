#pragma once

#include "formats/blasto/data_view.h"
#include "formats/common/status.h"

#include <cstdint>
#include <string>
#include <vector>

// Speech: XA files hold many lines at once, 15 channels side by side in groups that follow each other. The XH file
// says where the groups start, and a data sector inside each group how long its lines are (docs/FORMATS.md, "Speech").
namespace blasto::fmt {

inline constexpr std::uint32_t kSpeechChannels = 15;      // lines of a group; the 16th channel is filler
inline constexpr std::uint32_t kSpeechLengthSector = 31;  // of a group: the lengths, 16 bits for each channel

struct SpeechIndex {
    std::string id;    // four characters: "mdlg", "cand"
    std::string file;  // "XA/MAINDIAG.XA"
    std::uint32_t line_count = 0;
    std::vector<std::uint32_t> group_sectors;  // first sector of each group, from the start of the file
};

sh::Result<SpeechIndex> parse_speech_index(Bytes file);

// Where line `number` is: group number / 15, channel number % 15.
struct SpeechLine {
    std::uint32_t group_sector = 0;
    std::uint8_t channel = 0;
};
SpeechLine locate_line(const SpeechIndex& index, std::uint32_t number);

// `user_data`: the sector kSpeechLengthSector of the group, from its user data on. The length of the line in sectors
// of the disc (150 for a second), counted from the start of the group.
std::uint32_t line_sectors(Bytes user_data, std::uint8_t channel);

}  // namespace blasto::fmt
