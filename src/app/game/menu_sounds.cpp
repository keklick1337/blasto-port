#include "app/game/menu_sounds.h"

#include "engine/log/sh_log.h"

#include <algorithm>

namespace blasto::app {

using sh::audio::Group;
using view::place;

namespace {

constexpr s32 kFull = 127;                     // the player's volumes work in the mixer
constexpr s32 kSpeechVolume = 127 * 60 / 100;  // [80073360]
constexpr s32 kRepeatVariable = 7;             // of the theme

}  // namespace

MenuSounds::MenuSounds(sh::audio::Mixer& mixer, ReadFile read) : player_(mixer, std::move(read)) {
    std::string error;
    levels_ = read_level_sounds(player_.read(), &error);
    lines_ = read_speech(player_.read(), kSpeechDialog, &error);
    front_end_ = read_sound_bank(player_.read(), "SHLL", &error);
    game_ = read_sound_bank(player_.read(), "AMFX", &error);
    if (!error.empty()) SH_LOG_WARN(AUDIO, "sounds of the menus: %s", error.c_str());
}

void MenuSounds::effect(int number) {
    const auto& bank = in_game_ ? game_ : front_end_;
    if (bank == nullptr || number < 0 || number >= static_cast<int>(bank->sounds.size())) return;
    const BankSound& sound = bank->sounds[static_cast<std::size_t>(number)];
    if (sound.kind != SoundKind::OneShot) return;
    player_.start(bank, sound.program, sound.note, sound.fine,
                  place(sound.volume, sound.pan, kFull, player_.mixer().mono()), false, Group::Interface);
}

void MenuSounds::music(std::string_view level) {
    in_game_ = false;
    if (playing_ == level) return;
    const auto row = std::find_if(levels_.begin(), levels_.end(), [&](const LevelSounds& l) { return l.level == level; });
    if (row == levels_.end()) return;
    std::string error;
    const auto bank = read_sound_bank(player_.read(), row->music_bank, &error);
    const auto track = read_music(player_.read(), row->music, &error);
    if (bank == nullptr || track == nullptr || row->first_sound >= static_cast<s32>(bank->sounds.size())) {
        SH_LOG_WARN(AUDIO, "music of %s: %s", row->level.c_str(), error.c_str());
        return;
    }
    const BankSound& entry = bank->sounds[static_cast<std::size_t>(row->first_sound)];
    player_.set_reverb(row->reverb_type, row->reverb_depth);
    player_.forget_music_variables();
    player_.set_music_volume(place(entry.volume, entry.pan, kFull, player_.mixer().mono()));
    player_.play_music(bank, track, std::max(entry.sequence, 0), entry.program);
    playing_ = level;
}

void MenuSounds::stop_music() {
    player_.stop_music();
    playing_.clear();
}

void MenuSounds::repeat_music(bool on) { player_.set_music_variable(kRepeatVariable, on ? 1 : 0); }

void MenuSounds::speech(int clip) {
    if (clip < 0 || clip >= static_cast<int>(lines_.lines.size())) return;
    player_.play_speech(lines_.lines[static_cast<std::size_t>(clip)].file,
                        place(kSpeechVolume, 0, kFull, player_.mixer().mono()));
}

void MenuSounds::enter_game() {
    stop_music();
    player_.stop_speech();
    in_game_ = true;
}

}  // namespace blasto::app
