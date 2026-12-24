#include "formats/blasto/speech.h"

#include <algorithm>

namespace blasto::fmt {
namespace {

constexpr std::int64_t kNameAt = 0x04;
constexpr std::int64_t kNameBytes = 0x80;
constexpr std::int64_t kLineCountAt = 0x88;

}  // namespace

sh::Result<SpeechIndex> parse_speech_index(Bytes file) {
    using Out = sh::Result<SpeechIndex>;
    const DataView view(file);
    SpeechIndex index;
    // Unlike the ids of sound banks it is written backwards.
    index.id = view.text(0, 4);
    std::reverse(index.id.begin(), index.id.end());
    for (char c : view.text(kNameAt, kNameBytes)) {
        if (c == ';') {
            break;  // the version suffix of the disc
        }
        if (c == '\\') {
            if (!index.file.empty()) {
                index.file.push_back('/');
            }
        } else {
            index.file.push_back(c);
        }
    }
    index.line_count = view.u32(kLineCountAt);
    index.group_sectors.push_back(0);
    for (std::int64_t at = kLineCountAt + 4; at + 4 <= view.size(); at += 4) {
        index.group_sectors.push_back(view.u32(at));
    }
    if (view.overrun() || index.file.empty() ||
        (index.line_count + kSpeechChannels - 1) / kSpeechChannels != index.group_sectors.size()) {
        return Out::fail("XH: the number of lines does not match the number of groups");
    }
    return Out::ok(std::move(index));
}

SpeechLine locate_line(const SpeechIndex& index, std::uint32_t number) {
    return {index.group_sectors[number / kSpeechChannels], static_cast<std::uint8_t>(number % kSpeechChannels)};
}

std::uint32_t line_sectors(Bytes user_data, std::uint8_t channel) {
    return DataView(user_data).u16(std::int64_t{channel} * 2);
}

}  // namespace blasto::fmt
