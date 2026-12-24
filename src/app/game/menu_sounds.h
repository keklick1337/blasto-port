// What the menus and the front end let hear: the menus' bank, the theme and lines of speech.
#pragma once

#include "app/screens/shell.h"
#include "view/sound/sound_player.h"

#include <memory>
#include <string>
#include <vector>

namespace blasto::app {

class MenuSounds final : public MenuSound {
public:
    MenuSounds(sh::audio::Mixer& mixer, ReadFile read);

    void effect(int number) override;
    void music(std::string_view level) override;
    void stop_music() override;
    void repeat_music(bool on) override;
    void speech(int clip) override;
    bool speech_playing() const override { return player_.speech_playing(); }

    // The menus over a game have the sounds of its bank; the front end is silent then.
    void enter_game();

private:
    view::SoundPlayer player_;
    std::vector<LevelSounds> levels_;
    SpeechFile lines_;
    std::shared_ptr<const SoundBank> front_end_, game_;
    bool in_game_ = false;
    std::string playing_;  // level whose music runs
};

}  // namespace blasto::app
