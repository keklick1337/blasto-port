#include "formats/blasto/music.h"

#include <algorithm>

namespace blasto::fmt {
namespace {

constexpr std::int64_t kFileHeaderBytes = 0x10;
constexpr std::int64_t kSequenceHeaderBytes = 13;  // number, resolution, tempo, time signature, length
constexpr std::int32_t kMaxSequences = 256;

constexpr std::uint8_t kControlNrpnFine = 98;
constexpr std::uint8_t kControlNrpnCoarse = 99;
constexpr std::uint8_t kControlDataEntry = 6;
constexpr std::uint8_t kNrpnLoopStart = 20;
constexpr std::uint8_t kNrpnLoopEnd = 30;
constexpr std::uint8_t kNrpnMarker = 40;
constexpr std::uint8_t kMetaEnd = 0x2F;
constexpr std::uint8_t kMetaTempo = 0x51;

std::uint32_t big_endian(const DataView& view, std::int64_t at, int bytes) {
    std::uint32_t value = 0;
    for (int i = 0; i < bytes; ++i) {
        value = value << 8 | view.u8(at + i);
    }
    return value;
}

class EventReader {
public:
    EventReader(const DataView& view, std::int64_t at, std::int64_t end) : view_(view), at_(at), end_(end) {}

    bool run(MusicSequence& out) {
        // The game treats a loop number and its count, and a marker and its byte, as two controllers.
        std::uint8_t nrpn[16] = {};
        bool loop_count_expected = false;
        std::uint8_t status = 0;
        std::uint32_t tick = 0;
        while (at_ < end_) {
            tick += delta();
            if (at_ >= end_) {
                break;
            }
            if ((view_.u8(at_) & 0x80) != 0) {
                status = view_.u8(at_++);
            }
            const auto channel = static_cast<std::uint8_t>(status & 0x0F);
            const auto emit = [&](MusicEvent::Kind kind, std::uint8_t a, std::uint8_t b, std::uint32_t value) {
                out.events.push_back({tick, kind, channel, a, b, value});
            };
            switch (status & 0xF0) {
                case 0x90: {
                    const std::uint8_t note = view_.u8(at_);
                    const std::uint8_t velocity = view_.u8(at_ + 1);
                    at_ += 2;
                    emit(velocity == 0 ? MusicEvent::Kind::NoteOff : MusicEvent::Kind::NoteOn, note, velocity, 0);
                    break;
                }
                case 0xB0: {
                    const std::uint8_t controller = view_.u8(at_);
                    const std::uint8_t data = view_.u8(at_ + 1);
                    at_ += 2;
                    if (controller == kControlNrpnCoarse) {
                        nrpn[channel] = data;
                        if (data == kNrpnLoopStart) {
                            emit(MusicEvent::Kind::LoopStart, 0, 0, 1);
                            loop_count_expected = true;
                            break;
                        }
                        if (data == kNrpnLoopEnd) {
                            emit(MusicEvent::Kind::LoopEnd, 0, 0, 0);
                            break;
                        }
                        if (data == kNrpnMarker) {
                            break;
                        }
                    }
                    if (controller == kControlNrpnFine && nrpn[channel] == kNrpnMarker) {
                        emit(MusicEvent::Kind::Marker, data, 0, 0);
                        break;
                    }
                    if (loop_count_expected && (controller == kControlNrpnFine || controller == kControlDataEntry)) {
                        const auto start =
                            std::find_if(out.events.rbegin(), out.events.rend(),
                                         [](const MusicEvent& e) { return e.kind == MusicEvent::Kind::LoopStart; });
                        start->value = data;
                        loop_count_expected = false;
                        break;
                    }
                    emit(MusicEvent::Kind::Control, controller, data, 0);
                    break;
                }
                case 0xC0:
                    emit(MusicEvent::Kind::Program, view_.u8(at_++), 0, 0);
                    break;
                case 0xE0: {
                    // [_SsSetPitchBend] reads the two bytes of MIDI, low part first.
                    const std::uint32_t bend = view_.u8(at_) | static_cast<std::uint32_t>(view_.u8(at_ + 1)) << 7;
                    at_ += 2;
                    emit(MusicEvent::Kind::PitchBend, 0, 0, bend);
                    break;
                }
                case 0xF0: {
                    const std::uint8_t meta = view_.u8(at_++);
                    if (meta == kMetaEnd) {
                        out.length = tick;
                        return true;
                    }
                    if (meta != kMetaTempo) {
                        return false;
                    }
                    // Unlike a MIDI file, no length byte.
                    emit(MusicEvent::Kind::Tempo, 0, 0, big_endian(view_, at_, 3));
                    at_ += 3;
                    break;
                }
                default:
                    return false;
            }
        }
        return false;
    }

    std::int64_t position() const { return at_; }

private:
    std::uint32_t delta() {
        std::uint32_t value = 0;
        while (at_ < end_) {
            const std::uint8_t byte = view_.u8(at_++);
            value = value << 7 | (byte & 0x7Fu);
            if ((byte & 0x80) == 0) {
                break;
            }
        }
        return value;
    }

    const DataView& view_;
    std::int64_t at_;
    std::int64_t end_;
};

}  // namespace

sh::Result<Music> parse_music(Bytes file) {
    using Out = sh::Result<Music>;
    const DataView view(file);
    Music music;
    music.id = view.text(0x00, 4);
    music.bank = view.text(0x08, 4);
    const bool is_set = view.i16(0x04) != 0;
    const std::int32_t count = is_set ? view.i16(0x06) : 1;
    if (count <= 0 || count > kMaxSequences || view.text(kFileHeaderBytes, 4) != "pQES") {
        return Out::fail("MMD: not a set of sequences");
    }
    // A set numbers its sequences with 16 bits before each; a single sequence has a 32-bit version there.
    std::int64_t at = kFileHeaderBytes + (is_set ? 6 : 8);
    for (std::int32_t i = 0; i < count; ++i) {
        MusicSequence sequence;
        const std::int64_t header = is_set ? at + 2 : at;
        sequence.ticks_per_quarter = static_cast<std::uint16_t>(big_endian(view, header, 2));
        sequence.tempo = big_endian(view, header + 2, 3);
        sequence.beats = view.u8(header + 5);
        sequence.beat_unit_log2 = view.u8(header + 6);
        std::int64_t data = header + 7;
        std::int64_t end = view.size();
        if (is_set) {
            data = at + kSequenceHeaderBytes;
            end = data + big_endian(view, header + 7, 4);
        }
        if (sequence.ticks_per_quarter == 0 || sequence.tempo == 0 || end > view.size() || data > end) {
            return Out::fail("MMD: bad header of sequence " + std::to_string(i));
        }
        EventReader reader(view, data, end);
        if (!reader.run(sequence)) {
            return Out::fail("MMD: sequence " + std::to_string(i) + ": bad event at " +
                             std::to_string(reader.position()));
        }
        at = is_set ? end : reader.position();
        music.sequences.push_back(std::move(sequence));
    }
    if (view.overrun()) {
        return Out::fail("MMD: truncated");
    }
    music.trailing_bytes = view.size() - at;
    return Out::ok(std::move(music));
}

double sequencer_ticks_per_second(std::uint16_t ticks_per_quarter, std::uint32_t tempo, bool initial) {
    constexpr std::uint32_t kMicrosecondsPerMinute = 60'000'000;
    constexpr std::uint32_t kCallsPerSecond = 120;
    if (tempo == 0) {
        return 0;
    }
    std::uint32_t beats_per_minute = kMicrosecondsPerMinute / tempo;
    if (initial && kMicrosecondsPerMinute % tempo > tempo / 2) {
        ++beats_per_minute;
    }
    // [_SsGetMetaEvent] Tenths of a tick for each call; the remainder rounds.
    const std::uint32_t tenths_per_minute = ticks_per_quarter * beats_per_minute * 10;
    const std::uint32_t calls_per_minute = kCallsPerSecond * 60;
    if (tenths_per_minute < calls_per_minute) {
        return static_cast<double>(tenths_per_minute) / 600.0;
    }
    std::uint32_t step = tenths_per_minute / calls_per_minute;
    if (tenths_per_minute % calls_per_minute > calls_per_minute / 2) {
        ++step;
    }
    return static_cast<double>(step) * kCallsPerSecond / 10.0;
}

}  // namespace blasto::fmt
