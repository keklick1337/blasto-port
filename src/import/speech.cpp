#include "import/converters.h"

#include "formats/audio/wav.h"
#include "formats/audio/xa_adpcm.h"
#include "formats/blasto/speech.h"
#include "formats/common/json.h"

#include <algorithm>
#include <array>
#include <memory>

namespace blasto::import {
namespace {

namespace audio = sh::formats::audio;

constexpr std::array<std::string_view, 2> kIndexFiles = {"XA/CANNED.XH", "XA/MAINDIAG.XH"};
constexpr std::size_t kRawSectorBytes = 2352;
constexpr std::size_t kSubheaderAt = 16;  // after the sync pattern and the sector's address
constexpr std::size_t kUserDataAt = kSubheaderAt + audio::kXaSubheaderBytes;
constexpr std::uint32_t kChannelStride = 16;  // sectors from one of a channel to its next
constexpr std::uint8_t kSpeechCoding = 0;     // 37800 Hz, mono, 4 bits; other codings are filler
constexpr double kSectorsPerSecond = 150.0;

using RawSector = std::array<std::uint8_t, kRawSectorBytes>;

struct Line {
    std::uint32_t sectors = 0;
    std::uint64_t frames = 0;
};

struct History {
    audio::AdpcmState channels[2];
};

// One speech file while its groups are converted.
struct SpeechFile {
    std::string name;  // "MAINDIAG"
    fmt::SpeechIndex index;
    std::uint32_t first_sector = 0;
    std::uint32_t sector_count = 0;
    std::vector<Line> lines;  // each group writes its own entries
};

std::string line_path(const SpeechFile& file, std::uint32_t line) {
    std::string number = std::to_string(line);
    number.insert(0, number.size() < 3 ? 3 - number.size() : 0, '0');
    return file.name + "/" + number + ".wav";
}

sh::Result<void> convert_group(const GameDisc& disc, SpeechFile& file, std::uint32_t group, Output& output) {
    using Out = sh::Result<void>;
    const std::uint32_t begin = file.index.group_sectors[group];
    const std::uint32_t end =
        group + 1 < file.index.group_sectors.size() ? file.index.group_sectors[group + 1] : file.sector_count;
    const std::uint32_t first_line = group * fmt::kSpeechChannels;
    const std::uint32_t channels = std::min(fmt::kSpeechChannels, file.index.line_count - first_line);
    RawSector sector;
    const auto read = [&](std::uint32_t at) { return disc.image().read_raw(file.first_sector + at, sector.data()); };
    if (begin + fmt::kSpeechLengthSector >= end || end > file.sector_count || !read(begin + fmt::kSpeechLengthSector)) {
        return Out::fail(file.name + ": group " + std::to_string(group) + " cannot be read");
    }
    std::array<std::uint32_t, fmt::kSpeechChannels> lengths{};
    std::uint32_t longest = 0;
    for (std::uint32_t c = 0; c < channels; ++c) {
        const Bytes data = std::span(sector).subspan(kUserDataAt, 2048);
        lengths[c] = std::min(fmt::line_sectors(data, static_cast<std::uint8_t>(c)), end - begin);
        longest = std::max(longest, lengths[c]);
    }

    std::array<audio::Wav, fmt::kSpeechChannels> voices;
    std::array<History, fmt::kSpeechChannels> histories{};
    for (std::uint32_t at = 0; at < longest; ++at) {
        const std::uint32_t channel = at % kChannelStride;
        if (channel >= channels || at >= lengths[channel]) {
            continue;
        }
        if (!read(begin + at)) {
            return Out::fail(file.name + ": sector " + std::to_string(begin + at) + " cannot be read");
        }
        const std::uint8_t submode = sector[kSubheaderAt + 2];
        const std::uint8_t coding_byte = sector[kSubheaderAt + 3];
        if (!audio::is_xa_audio_submode(submode) || coding_byte != kSpeechCoding) {
            continue;
        }
        const audio::XaCoding coding = *audio::parse_xa_coding(coding_byte);
        audio::Wav& voice = voices[channel];
        voice.sample_rate = coding.sample_rate;
        const std::size_t old_size = voice.samples.size();
        voice.samples.resize(old_size + audio::xa_frames_per_sector(coding));
        audio::decode_xa_sector(
            std::span<const std::uint8_t, audio::kXaSectorBytes>(sector.data() + kSubheaderAt, audio::kXaSectorBytes),
            coding, histories[channel].channels, voice.samples.data() + old_size);
    }
    for (std::uint32_t c = 0; c < channels; ++c) {
        const std::uint32_t line = first_line + c;
        file.lines[line] = {lengths[c], voices[c].frames()};
        const auto wav = audio::write_wav(voices[c]);
        if (!wav) {
            output.skip(file.name, "line " + std::to_string(line) + ": " + wav.error());
            continue;
        }
        if (auto written = output.write("speech/" + line_path(file, line), wav.value()); !written) {
            return written;
        }
    }
    return Out::ok();
}

sh::Result<void> write_index(const SpeechFile& file, Output& output) {
    sh::json::Writer json(true);
    json.begin_object().member("id", file.index.id).member("file", file.index.file);
    json.key("lines").begin_array();
    for (std::uint32_t i = 0; i < file.lines.size(); ++i) {
        const Line& line = file.lines[i];
        json.inline_next().begin_object().member("file", line_path(file, i));
        // The game stops a line by this length, not by the end of the sound.
        json.member("frames", line.frames).member_double("seconds", line.sectors / kSectorsPerSecond).end_object();
    }
    json.end_array().end_object();
    return output.write("speech/" + file.name + ".json", json.str());
}

}  // namespace

sh::Result<std::vector<Task>> speech_tasks(const GameDisc& disc, Output& output) {
    using Out = sh::Result<std::vector<Task>>;
    std::vector<Task> tasks;
    for (std::string_view index_path : kIndexFiles) {
        const auto index_info = disc.find(index_path);
        const auto index_bytes =
            index_info ? disc.read(index_info.value()) : sh::Result<ByteVector>::fail(index_info.error());
        if (!index_bytes) {
            return Out::fail(index_bytes.error());
        }
        auto index = fmt::parse_speech_index(index_bytes.value());
        if (!index) {
            return Out::fail(std::string(index_path) + ": " + index.error());
        }
        const auto sound_info = disc.find(index.value().file);
        if (!sound_info) {
            return Out::fail(sound_info.error());
        }
        const auto file = std::make_shared<SpeechFile>();
        const std::string& path = index.value().file;
        file->name = path.substr(path.rfind('/') + 1, path.rfind('.') - path.rfind('/') - 1);
        file->index = std::move(index.value());
        file->first_sector = sound_info.value().lba;
        file->sector_count = sound_info.value().size / 2048;
        file->lines.resize(file->index.line_count);
        const auto groups = static_cast<std::uint32_t>(file->index.group_sectors.size());
        const auto left = std::make_shared<std::atomic<std::uint32_t>>(groups);
        for (std::uint32_t group = 0; group < groups; ++group) {
            tasks.push_back({file->index.file, sound_info.value().size / groups, [&disc, &output, file, group, left] {
                                 auto done = convert_group(disc, *file, group, output);
                                 return done && --*left == 0 ? write_index(*file, output) : done;
                             }});
        }
    }
    return Out::ok(std::move(tasks));
}

}  // namespace blasto::import
