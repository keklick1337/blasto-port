#include "view/sound/music_player.h"

#include <algorithm>

namespace blasto::view {

// --- Sections -----------------------------------------------------------------------------------------------------

s32 MusicPlayer::speed_of(s32 ticks_per_quarter, s32 beats_per_minute) {
    constexpr s32 kPerMinute = kStepsPerSecond * 60;
    const s32 tenths = ticks_per_quarter * beats_per_minute * 10;
    return std::max(tenths / kPerMinute + (tenths % kPerMinute > kPerMinute / 2 ? 1 : 0), 1);
}

void MusicPlayer::rewind(Section& section, const MusicSection& data) const {
    section.next = 0;
    section.tick = 0;
    section.wait = data.events.empty() ? data.length * 10 : data.events.front().tick * 10;
}

void MusicPlayer::play(std::shared_ptr<const SoundBank> bank, std::shared_ptr<const MusicTrack> track, s32 section,
                       s32 rounds) {
    stop();
    bank_ = std::move(bank);
    track_ = std::move(track);
    for (Section& s : sections_) s = {};
    layers_ = {};
    queue_ = {};
    queued_ = 0;
    if (bank_ != nullptr && track_ != nullptr) start_section(section, rounds);
}

void MusicPlayer::stop() {
    for (std::size_t i = 0; i < kSections; ++i) {
        if (sections_[i].playing) stop_section(i);
    }
    for (const Voice& voice : voices_) output_.release(voice.id);
    voices_.clear();
}

void MusicPlayer::start_section(s32 number, s32 rounds) {
    if (number < 0 || number >= static_cast<s32>(std::min(track_->sections.size(), kSections))) return;
    const MusicSection& data = track_->sections[static_cast<std::size_t>(number)];
    Section& section = sections_[static_cast<std::size_t>(number)];
    // The interpreter's state outlives the section.
    section.playing = true;
    section.rounds = rounds;
    section.rounds_done = 0;
    for (std::size_t channel = 0; channel < 16; ++channel) {
        section.program[channel] = static_cast<u8>(channel);
        section.pan[channel] = 64;
        section.volume[channel] = 127;
    }
    const s32 tempo = std::max(data.tempo, 1);
    section.speed = speed_of(data.ticks_per_quarter, (60000000 + tempo / 2) / tempo);
    rewind(section, data);
}

void MusicPlayer::stop_section(std::size_t number) {
    sections_[number].playing = false;
    std::erase_if(voices_, [&](const Voice& voice) {
        if (voice.section != number) return false;
        output_.release(voice.id);
        return true;
    });
}

bool MusicPlayer::playing() const { return active_sections() != 0; }

u32 MusicPlayer::active_sections() const {
    u32 bits = 0;
    for (std::size_t i = 0; i < kSections; ++i) bits |= sections_[i].playing ? 1U << i : 0U;
    return bits;
}

// --- Steps ----------------------------------------------------------------------------------------------------------

// A section that is started on the way runs at once when its number is higher, else from the next step on.
void MusicPlayer::step() {
    for (std::size_t i = 0; i < kSections; ++i) {
        if (sections_[i].playing) advance(i);
    }
}

void MusicPlayer::advance(std::size_t number) {  // [_SsSeqPlay]
    Section& section = sections_[number];
    if (section.wait > section.speed) {
        section.wait -= section.speed;
        return;
    }
    const MusicSection& data = track_->sections[number];
    s32 total = section.wait;
    int idle = 0;  // a section without time in it must not hold up the rest
    do {
        const std::size_t at = section.next;
        if (at >= data.events.size()) {
            ++section.rounds_done;
            if (section.rounds != 0 && section.rounds_done >= section.rounds) {
                stop_section(number);
                return;
            }
            rewind(section, data);
            section.wait = 0;
            if (++idle > 2) return;
            continue;
        }
        const MusicEvent& event = data.events[at];
        section.tick = event.tick;
        ++section.next;
        const s32 next = section.next < data.events.size() ? data.events[section.next].tick : data.length;
        section.wait = std::max(next - event.tick, 0) * 10;
        handle(number, event);
        if (!section.playing || section.next != at + 1) return;  // a marker ended or restarted it
        total += section.wait;
        if (section.wait > 0) idle = 0;
    } while (section.wait == 0 || total < section.speed);
    section.wait = total - section.speed;
}

void MusicPlayer::handle(std::size_t number, const MusicEvent& event) {
    Section& section = sections_[number];
    const u8 channel = event.channel;
    switch (event.kind) {
        case MusicEvent::Kind::On:
            note_on(number, event);
            break;
        case MusicEvent::Kind::Off:
            std::erase_if(voices_, [&](const Voice& voice) {
                if (voice.section != number || voice.note != event.a || voice.program != section.program[channel]) {
                    return false;
                }
                output_.release(voice.id);
                return true;
            });
            break;
        case MusicEvent::Kind::Program:
            section.program[channel] = static_cast<u8>(event.a);
            break;
        case MusicEvent::Kind::Control:
            if (event.a == 7) {
                section.volume[channel] = event.b;
                update_program_voices(number, channel);
            } else if (event.a == 10) {
                section.pan[channel] = static_cast<u8>(event.b);
                update_program_voices(number, channel);
            }
            break;
        case MusicEvent::Kind::Bend:
            for (const Voice& voice : voices_) {
                if (voice.section != number || voice.program != section.program[channel]) continue;
                output_.set_pitch(voice.id, bent_pitch(voice.note, event.a, *voice.tone));
            }
            break;
        case MusicEvent::Kind::Tempo:
            section.speed = speed_of(track_->sections[number].ticks_per_quarter, 60000000 / std::max(event.a, 1));
            break;
        case MusicEvent::Kind::Marker:
            marker(number, event.a);
            break;
        case MusicEvent::Kind::LoopStart:
        case MusicEvent::Kind::LoopEnd:
            break;  // no music of the game has them
    }
}

// --- Notes ----------------------------------------------------------------------------------------------------------

void MusicPlayer::note_on(std::size_t number, const MusicEvent& event) {
    const Section& section = sections_[number];
    if ((section.muted >> event.channel & 1) != 0) return;
    const u8 program = section.program[event.channel];
    if (program >= bank_->programs.size()) return;
    const BankProgram& instrument = bank_->programs[program];
    for (const BankTone& tone : instrument.tones) {
        if (event.a < tone.note_low || event.a > tone.note_high) continue;
        Voice voice;
        voice.section = number;
        voice.program = program;
        voice.note = event.a;
        voice.tone = &tone;
        voice.volume = {event.b, section.volume[event.channel], section.pan[event.channel], instrument.volume};
        VoiceStart start;
        start.bank = bank_.get();
        start.tone = &tone;
        start.volume = note_volume(voice.volume, volume_, *bank_, instrument, tone, mono_);
        start.pitch = note_pitch(event.a, 0, tone);
        start.note = event.a;
        start.music = true;
        voice.id = output_.start(start);
        if (voice.id != 0) voices_.push_back(voice);
    }
}

void MusicPlayer::set_voice_volume(const Voice& voice) {
    output_.set_volume(voice.id,
                       note_volume(voice.volume, volume_, *bank_, bank_->programs[voice.program], *voice.tone, mono_));
}

// The library looks for the instrument, not for the channel.
void MusicPlayer::update_program_voices(std::size_t number, u8 channel) {
    const Section& section = sections_[number];
    for (Voice& voice : voices_) {
        if (voice.section != number || voice.program != section.program[channel]) continue;
        voice.volume.channel = section.volume[channel];
        voice.volume.channel_pan = section.pan[channel];
        set_voice_volume(voice);
    }
}

void MusicPlayer::set_volume(const Stereo& volume, bool mono) {
    if (volume == volume_ && mono == mono_) return;
    volume_ = volume;
    mono_ = mono;
    for (const Voice& voice : voices_) set_voice_volume(voice);
}

// --- Markers --------------------------------------------------------------------------------------------------------
// Each marker is one byte of a small language; docs/FORMATS.md lists it.  // [80096AE8]

namespace {

// Commands whose arguments come with the next markers.
enum Command : s32 {
    kSetVariable = 1,
    kIfVariable = 2,
    kLayerCount = 3,
    kLayerRows = 4,
    kIfDangerAbove = 8,
    kIfDangerEqual = 9,
    kIfDangerBelow = 10,
    kLayerVariable = 11,
    kIfVariableBelow = 12,
    kIfVariableAbove = 13,
    kMacroNumber = 14,
    kMacroLength = 15,
    kMacroBody = 16,
};

}  // namespace

void MusicPlayer::argument(Section& s, s32 value) {
    const auto variable = [&]() -> s32& { return variables_[static_cast<std::size_t>(s.slot & 7)]; };
    Layers& layers = layers_[static_cast<std::size_t>(s.slot & 15)];
    Macro& macro = macros_[static_cast<std::size_t>(s.slot & 127)];
    // A condition that fails skips the next command, or the block when a 04 comes next.
    const auto condition = [&](bool holds) {
        if (s.skip == Skip::No) {
            if (!holds) s.skip = Skip::Once;
        } else if (s.skip == Skip::Once) {
            s.skip = Skip::No;
        }
        --s.arguments;
    };
    const auto compare_variable = [&](auto holds) {
        if (s.skip == Skip::No) {
            if (s.arguments == 2) {
                s.slot = value - 1;
            } else if (!holds(variables_[static_cast<std::size_t>(s.slot & 7)])) {
                s.skip = Skip::Once;
            }
        } else if (s.arguments == 1 && s.skip == Skip::Once) {
            s.skip = Skip::No;
        }
        --s.arguments;
    };
    switch (s.command) {
        case kLayerCount:
            layers.count = std::min<s32>(value, static_cast<s32>(layers.channel.size()));
            s.command = kLayerVariable;
            s.arguments = 1;
            break;
        case kLayerVariable:
            layers.variable = value;
            s.command = kLayerRows;
            s.arguments = layers.count * 3;
            break;
        case kLayerRows: {
            const auto row = static_cast<std::size_t>((s.arguments - 1) / 3);
            (s.arguments % 3 == 0 ? layers.channel : s.arguments % 3 == 2 ? layers.low : layers.high)[row] = value;
            --s.arguments;
            break;
        }
        case kSetVariable:
            if (s.skip == Skip::No) {
                variable() = value;
            } else if (s.skip == Skip::Once) {
                s.skip = Skip::No;
            }
            --s.arguments;
            break;
        case kIfVariable:
            condition(variable() == value);
            break;
        case kIfDangerAbove:
            condition(danger_ > value);
            break;
        case kIfDangerEqual:
            condition(danger_ == value);
            break;
        case kIfDangerBelow:
            condition(danger_ < value);
            break;
        case kIfVariableBelow:
            compare_variable([&](s32 v) { return v < value; });
            break;
        case kIfVariableAbove:
            compare_variable([&](s32 v) { return v > value; });
            break;
        case kMacroNumber:
            s.slot = value - 1;
            s.command = kMacroLength;
            s.arguments = 1;
            break;
        case kMacroLength:
            macro.length = std::min<s32>(value, static_cast<s32>(macro.commands.size()));
            s.command = kMacroBody;
            s.arguments = 1;
            break;
        case kMacroBody:  // here the count goes up
            macro.commands[static_cast<std::size_t>(s.arguments - 1) & 15] = static_cast<u8>(value);
            ++s.arguments;
            if (macro.length < s.arguments) s.arguments = 0;
            break;
        default:
            s.arguments = 0;
            break;
    }
}

void MusicPlayer::start_with_queued(s32 number) {
    start_section(number, 0);
    for (std::size_t i = 0; i < queued_; ++i) start_section(queue_[i], 0);
    queued_ = 0;
}

void MusicPlayer::marker(std::size_t number, s32 value) {
    Section& s = sections_[number];
    if (s.arguments != 0) {
        argument(s, value);
        return;
    }
    const auto expect = [&](s32 command, s32 arguments, s32 slot) {
        s.command = command;
        s.arguments = arguments;
        s.slot = slot;
    };
    switch (value) {
        case 0x00:
        case 0x01:
        case 0x02:
            expect(kIfDangerAbove + value, 1, 0);
            return;
        case 0x04:
            if (s.skip == Skip::Once) s.skip = Skip::Block;
            return;
        case 0x05:
            if (s.skip == Skip::Block) s.skip = Skip::No;
            return;
        case 0x06:
            expect(kIfVariableBelow, 2, s.slot);
            return;
        case 0x07:
            expect(kIfVariableAbove, 2, s.slot);
            return;
        case 0x0B:
            expect(kMacroNumber, 1, s.slot);
            return;
        default:
            break;
    }
    if (value >= 0x20 && value <= 0x2F) {
        s.skip = Skip::No;
        expect(kLayerCount, 1, value - 0x20);
        return;
    }
    if (value >= 0x60 && value <= 0x67) {
        expect(kSetVariable, 1, value - 0x60);
        return;
    }
    if (value >= 0x78) {
        expect(kIfVariable, 1, value - 0x78);
        return;
    }
    if (value == 0x09 || value == 0x0A) return;
    if (s.skip != Skip::No) {
        if (s.skip == Skip::Once) s.skip = Skip::No;
        return;
    }
    const auto variable = [&](s32 first) -> s32& { return variables_[static_cast<std::size_t>(value - first) & 7]; };
    const auto queue = [&](s32 section) {
        if (queued_ < queue_.size()) queue_[queued_++] = section;
    };
    if (value == 0x03) {
        stop_section(number);
    } else if (value == 0x08) {
        upper_half_ = true;
    } else if (value >= 0x0C && value <= 0x0F) {
        // The macro runs on as long as it does not start another section.
        const Macro macro = macros_[static_cast<std::size_t>(value - 0x0C)];
        macro_runs_ = true;
        for (s32 i = 0; i < macro.length && macro_runs_; ++i)
            marker(number, macro.commands[static_cast<std::size_t>(i)]);
        macro_runs_ = false;
    } else if (value >= 0x10 && value <= 0x17) {
        macro_runs_ = false;
        stop_section(number);
        start_with_queued(variable(0x10) - 1);
    } else if (value >= 0x18 && value <= 0x1F) {
        queue(variable(0x18) - 1);
    } else if (value >= 0x30 && value <= 0x3F) {
        const Layers& layers = layers_[static_cast<std::size_t>(value - 0x30)];
        s.slot = value - 0x30;
        const s32 v = layers.variable == 0 ? danger_ : variables_[static_cast<std::size_t>(layers.variable - 1) & 7];
        for (std::size_t i = 0; i < static_cast<std::size_t>(layers.count); ++i) {
            const u32 bit = 1U << (static_cast<u32>(layers.channel[i] - 1) & 31);
            if (layers.low[i] <= v && v <= layers.high[i]) {
                s.muted &= ~bit;
            } else {
                s.muted |= bit;
            }
        }
    } else if (value >= 0x40 && value <= 0x4F) {
        macro_runs_ = false;
        stop_section(number);
        const s32 section = value - 0x40 + (upper_half_ ? 16 : 0);
        upper_half_ = false;
        start_with_queued(section);
    } else if (value >= 0x50 && value <= 0x5F) {
        queue(value - 0x50 + (upper_half_ ? 16 : 0));
        upper_half_ = false;
    } else if (value >= 0x68 && value <= 0x6F) {
        if (variable(0x68) < 126) ++variable(0x68);
    } else if (value >= 0x70 && value <= 0x77) {
        if (variable(0x70) != 0) --variable(0x70);
    }
}

}  // namespace blasto::view
