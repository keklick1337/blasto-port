#pragma once

#include "game/state/types.h"

#include <array>
#include <string>
#include <vector>

namespace blasto {

// What the simulation asks of the presentation. The simulation never waits for an answer: anything it depends on (the
// end of a speech, of a movie) is counted in ticks by the simulation itself.
enum class EventType : u16 {
    None = 0,
    // Sound: what happened in this tick. Whoever joins in between reads the state of SoundSystem instead, as the view
    // does for everything that lasts. bank = four characters of the sound bank.
    // args: sound; volume 0..127 after the distance; direction in degrees; serial of a sound the simulation follows, 0 =
    // it is started and forgotten; note << 8 | fine; volume before the distance, -1 = the sound has no place.
    // `pos` and `entity`: the place and whose it is.
    PlaySound,
    StopSound,  // args: sound
    StopAllSounds,
    // Music. name = level of the music table
    PlayMusic,  // name
    StopMusic,
    FadeMusic,         // args: volume 0..127 (-1 default), frames
    SetMusicVariable,  // args: variable, value
    LoadLevelSounds,   // name
    // Speech. bank = file ("mdlg" the hero, "cand" the cut scenes); args: line, volume, direction, serial
    PlaySpeech,
    StopSpeech,
    PlayCutscene,  // args: cut scene number
    // Picture and pad
    ShakeCamera,  // args: strength
    Rumble,       // args: player slot, strength
    ShowText,     // text; args: x, y, brightness, frames
    PlayMovie,    // name
    OpenSaveScreen,
    LevelChanged,  // args: level id
    GameFinished,  // args: ending
    // For systems that need one more: args as the system documents it.
    Custom,
};

struct Event {
    EventType type = EventType::None;
    s16 player = -1;     // slot it is meant for, -1 = everybody
    EntityRef entity{};  // source
    Vec3i pos{};
    u32 bank = 0;
    Name8 name{};
    std::array<s32, 6> args{};
    std::string text;
};

// Four characters in a number, first character in the low byte: names of sound banks and of actor kinds.
constexpr u32 id4(std::string_view text) {
    u32 value = 0;
    for (std::size_t i = 0; i < 4 && i < text.size(); ++i) {
        value |= static_cast<u32>(static_cast<u8>(text[i])) << (8 * i);
    }
    return value;
}

// The events of the last tick. The program drains it after every tick; it is not part of the saved state.
using EventQueue = std::vector<Event>;

}  // namespace blasto
