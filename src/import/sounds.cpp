#include "import/converters.h"

#include "formats/audio/spu_adpcm.h"
#include "formats/audio/wav.h"
#include "formats/blasto/music.h"
#include "formats/blasto/sound_bank.h"
#include "formats/common/json.h"

#include <array>

namespace blasto::import {
namespace {

namespace audio = sh::formats::audio;

std::string stem(const std::string& path) {
    const std::size_t begin = path.rfind('/') + 1;
    return path.substr(begin, path.rfind('.') - begin);
}

std::string three_digits(std::size_t number) {
    std::string text = std::to_string(number);
    return std::string(text.size() < 3 ? 3 - text.size() : 0, '0') + text;
}

std::string_view kind_name(fmt::SoundKind kind) {
    using Kind = fmt::SoundKind;
    switch (kind) {
        case Kind::OneShot:
            return "one_shot";
        case Kind::Tracked:
            return "tracked";
        case Kind::Sequence:
            return "sequence";
        case Kind::Tracked3:
            return "tracked3";
        case Kind::AliasById:
            return "alias_by_id";
        case Kind::AliasByIdKeep:
            return "alias_by_id_keep";
        case Kind::AliasBySlot:
            return "alias_by_slot";
        case Kind::AliasBySlotKeep:
            return "alias_by_slot_keep";
        case Kind::RandomGroup:
            return "random_group";
        case Kind::Unused:
            return "unused";
    }
    return "unknown";
}

// The centre note of the first tone that plays the sample, for people who open the WAV in a sampler.
std::uint8_t centre_note_of(const fmt::SoundBank& bank, std::size_t sample) {
    for (const fmt::BankProgram& program : bank.programs) {
        for (const fmt::BankTone& tone : program.tones) {
            if (tone.sample == sample) {
                return tone.centre_note;
            }
        }
    }
    return 60;
}

void write_tone(sh::json::Writer& json, const fmt::BankTone& tone) {
    json.inline_next().begin_object();
    json.member("sample", tone.sample).member("volume", tone.volume).member("pan", tone.pan);
    json.member("centre_note", tone.centre_note).member("fine_tune", tone.fine_tune);
    json.member("note_low", tone.note_low).member("note_high", tone.note_high);
    json.member("bend_low", tone.bend_low).member("bend_high", tone.bend_high);
    json.member("adsr1", tone.adsr1).member("adsr2", tone.adsr2);
    json.member("mode", tone.mode).member("priority", tone.priority);
    json.member("vibrato_width", tone.vibrato_width).member("vibrato_time", tone.vibrato_time);
    json.member("portamento_width", tone.portamento_width).member("portamento_time", tone.portamento_time);
    json.end_object();
}

void write_sound(sh::json::Writer& json, const fmt::BankSound& sound) {
    using Kind = fmt::SoundKind;
    json.inline_next().begin_object().member("kind", kind_name(sound.kind));
    const bool by_id = sound.kind == Kind::AliasById || sound.kind == Kind::AliasByIdKeep;
    const bool by_slot = sound.kind == Kind::AliasBySlot || sound.kind == Kind::AliasBySlotKeep;
    if (by_id || by_slot) {
        json.member("index", sound.alias_index);
        by_id ? json.member("bank", fmt::bank_id_text(sound.target)) : json.member("slot", sound.target);
        json.member("note", sound.note).member("fine", sound.fine);
    } else if (sound.kind == Kind::Sequence) {
        json.member("sequence", sound.sequence).member("music", fmt::bank_id_text(sound.target));
    } else if (sound.kind == Kind::RandomGroup) {
        json.member("count", sound.program);
    } else if (sound.kind != Kind::Unused) {
        json.member("program", sound.program).member("tone", sound.tone);
        json.member("note", sound.note).member("fine", sound.fine);
    }
    if (sound.kind != Kind::Unused) {
        json.member("volume", sound.volume).member("pan_degrees", sound.pan).member("category", sound.category);
    }
    json.member("flags", sound.flags).end_object();
}

// [kind, tick, channel, ...] with the numbers the kind has.
void write_event(sh::json::Writer& json, const fmt::MusicEvent& event) {
    using Kind = fmt::MusicEvent::Kind;
    static constexpr std::array<std::string_view, 9> kNames = {"off",   "on",         "control",  "program", "bend",
                                                               "tempo", "loop_start", "loop_end", "marker"};
    json.inline_next().begin_array();
    json.value(event.tick).value(kNames[static_cast<std::size_t>(event.kind)]).value(event.channel);
    switch (event.kind) {
        case Kind::NoteOff:
        case Kind::Program:
        case Kind::Marker:
            json.value(event.a);
            break;
        case Kind::NoteOn:
        case Kind::Control:
            json.value(event.a).value(event.b);
            break;
        case Kind::PitchBend:
        case Kind::Tempo:
        case Kind::LoopStart:
            json.value(event.value);
            break;
        case Kind::LoopEnd:
            break;
    }
    json.end_array();
}

}  // namespace

sh::Result<void> convert_sound_bank(const std::string& path, Bytes header, Bytes body, Output& output) {
    const auto parsed = fmt::parse_sound_bank(header, body);
    if (!parsed) {
        output.skip(path, parsed.error());
        return sh::Result<void>::ok();
    }
    const fmt::SoundBank& bank = parsed.value();
    const std::string name = stem(path);
    for (std::size_t i = 1; i < bank.samples.size(); ++i) {
        if (bank.samples[i].empty()) {
            continue;
        }
        auto sample = audio::decode_spu_sample(bank.samples[i]);
        if (!sample) {
            output.skip(path, "sample " + std::to_string(i) + ": " + sample.error());
            continue;
        }
        audio::Wav wav;
        wav.samples = std::move(sample.value().pcm);
        wav.sampler = audio::WavSampler{centre_note_of(bank, i), sample.value().loop};
        const auto file = audio::write_wav(wav);
        if (!file) {
            output.skip(path, "sample " + std::to_string(i) + ": " + file.error());
            continue;
        }
        const auto written = output.write("sounds/" + name + "/" + three_digits(i) + ".wav", file.value());
        if (!written) {
            return written;
        }
    }

    sh::json::Writer json(true);
    json.begin_object();
    json.member("id", bank.id).member("slot", bank.slot).member("volume", bank.volume).member("pan", bank.pan);
    json.key("programs").begin_array();
    for (const fmt::BankProgram& program : bank.programs) {
        json.begin_object();
        json.member("volume", program.volume).member("pan", program.pan);
        json.member("mode", program.mode).member("priority", program.priority);
        json.key("tones").begin_array();
        for (const fmt::BankTone& tone : program.tones) {
            write_tone(json, tone);
        }
        json.end_array().end_object();
    }
    json.end_array();
    json.key("sounds").begin_array();
    for (const fmt::BankSound& sound : bank.sounds) {
        write_sound(json, sound);
    }
    json.end_array().end_object();
    return output.write("sounds/" + name + ".json", json.str());
}

sh::Result<void> convert_music(const std::string& path, Bytes file, Output& output) {
    const auto parsed = fmt::parse_music(file);
    if (!parsed) {
        output.skip(path, parsed.error());
        return sh::Result<void>::ok();
    }
    const fmt::Music& music = parsed.value();
    sh::json::Writer json(true);
    json.begin_object().member("id", music.id).member("bank", music.bank);
    json.key("sequences").begin_array();
    for (const fmt::MusicSequence& sequence : music.sequences) {
        json.begin_object();
        json.member("ticks_per_quarter", sequence.ticks_per_quarter).member("tempo", sequence.tempo);
        json.member_double("ticks_per_second",
                           fmt::sequencer_ticks_per_second(sequence.ticks_per_quarter, sequence.tempo, true));
        json.member("length", sequence.length);
        json.key("events").begin_array();
        for (const fmt::MusicEvent& event : sequence.events) {
            write_event(json, event);
        }
        json.end_array().end_object();
    }
    json.end_array().end_object();
    return output.write("music/" + stem(path) + ".json", json.str());
}

}  // namespace blasto::import
