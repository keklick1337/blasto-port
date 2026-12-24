#include "formats/blasto/sound_bank.h"

namespace blasto::fmt {
namespace {

constexpr std::int64_t kVabHeaderBytes = 0x20;
constexpr std::int64_t kPrograms = 128;
constexpr std::int64_t kProgramBytes = 16;
constexpr std::int64_t kTonesPerProgram = 16;
constexpr std::int64_t kToneBytes = 32;
constexpr std::int64_t kSampleSlots = 256;
constexpr std::int64_t kSoundBytes = 24;

BankTone read_tone(const DataView& view, std::int64_t at) {
    BankTone tone;
    tone.priority = view.u8(at);
    tone.mode = view.u8(at + 1);
    tone.volume = view.u8(at + 2);
    tone.pan = view.u8(at + 3);
    tone.centre_note = view.u8(at + 4);
    tone.fine_tune = view.u8(at + 5);
    tone.note_low = view.u8(at + 6);
    tone.note_high = view.u8(at + 7);
    tone.vibrato_width = view.u8(at + 8);
    tone.vibrato_time = view.u8(at + 9);
    tone.portamento_width = view.u8(at + 10);
    tone.portamento_time = view.u8(at + 11);
    tone.bend_low = view.u8(at + 12);
    tone.bend_high = view.u8(at + 13);
    tone.adsr1 = view.u16(at + 16);
    tone.adsr2 = view.u16(at + 18);
    tone.sample = view.u16(at + 22);
    return tone;
}

BankSound read_sound(const DataView& view, std::int64_t at) {
    BankSound sound;
    sound.flags = view.u16(at);
    sound.kind = static_cast<SoundKind>(sound.flags & 0x1F);
    sound.alias_index = view.u8(at + 2);
    sound.sequence = view.i8(at + 4);
    sound.program = view.u8(at + 5);
    sound.tone = view.u8(at + 6);
    sound.note = view.u8(at + 7);
    sound.fine = view.u8(at + 8);
    sound.volume = view.u8(at + 0x0C);
    sound.pan = view.i16(at + 0x0E);
    sound.category = view.u8(at + 0x12);
    sound.target = view.u32(at + 0x14);
    return sound;
}

}  // namespace

std::string bank_id_text(std::uint32_t id) {
    std::string out;
    for (int shift = 0; shift < 32; shift += 8) {
        const char c = static_cast<char>(id >> shift & 0xFF);
        if (c != 0) {
            out.push_back(c);
        }
    }
    return out;
}

sh::Result<SoundBank> parse_sound_bank(Bytes header, Bytes body) {
    using Out = sh::Result<SoundBank>;
    const DataView view(header);
    SoundBank bank;
    // The game's words replace the first 16 bytes of the VAB header: id, offset of the table, slot, count.
    bank.id = bank_id_text(view.u32(0x00));
    const std::int64_t sounds_at = view.i32(0x04);
    bank.slot = view.i32(0x08);
    const std::uint8_t sound_count = view.u8(0x0C);
    const std::int64_t program_count = view.u16(0x12);
    const std::int64_t sample_count = view.u16(0x16);
    bank.volume = view.u8(0x18);
    bank.pan = view.u8(0x19);
    const std::int64_t tones_at = kVabHeaderBytes + kPrograms * kProgramBytes;
    const std::int64_t sizes_at = tones_at + program_count * kTonesPerProgram * kToneBytes;
    if (view.size() != sizes_at + kSampleSlots * 2 || sample_count >= kSampleSlots || program_count > kPrograms) {
        return Out::fail("VH: the size does not match the program count");
    }

    std::int64_t tone_block = 0;  // the tone tables are packed: only programs with tones have one
    for (std::int64_t i = 0; i < kPrograms && tone_block < program_count; ++i) {
        const std::int64_t at = kVabHeaderBytes + i * kProgramBytes;
        const std::uint8_t tones = view.u8(at);
        BankProgram program;
        program.volume = view.u8(at + 1);
        program.priority = view.u8(at + 2);
        program.mode = view.u8(at + 3);
        program.pan = view.u8(at + 4);
        if (tones > kTonesPerProgram) {
            return Out::fail("VH: program " + std::to_string(i) + " has " + std::to_string(tones) + " tones");
        }
        for (std::int64_t t = 0; t < tones; ++t) {
            program.tones.push_back(read_tone(view, tones_at + (tone_block * kTonesPerProgram + t) * kToneBytes));
            if (program.tones.back().sample > sample_count) {
                return Out::fail("VH: a tone uses sample " + std::to_string(program.tones.back().sample));
            }
        }
        tone_block += tones > 0 ? 1 : 0;
        bank.programs.push_back(std::move(program));
    }

    for (std::int64_t i = 0; i < sound_count; ++i) {
        bank.sounds.push_back(read_sound(view, sounds_at + i * kSoundBytes));
    }

    // Sizes in units of 8 bytes; entry 0 is not a sample.
    const DataView data(body);
    std::int64_t sample_at = 0;
    bank.samples.emplace_back();
    for (std::int64_t i = 1; i <= sample_count; ++i) {
        const std::int64_t bytes = std::int64_t{view.u16(sizes_at + i * 2)} * 8;
        const Bytes sample = data.slice(sample_at, bytes);
        bank.samples.emplace_back(sample.begin(), sample.end());
        sample_at += bytes;
    }
    if (view.overrun() || data.overrun() || sample_at != data.size()) {
        return Out::fail("VH: the samples do not fill the VHB file");
    }
    return Out::ok(std::move(bank));
}

}  // namespace blasto::fmt
