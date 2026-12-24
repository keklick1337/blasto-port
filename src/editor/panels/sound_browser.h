// The sounds, the music and the speech of the game: heard as the game plays them (note, volume, side), with the samples
// they are made of, which a WAV file replaces in the mod.
#pragma once

#include "audio/mixer.h"
#include "editor/panels/host.h"
#include "editor/panels/library.h"
#include "game/sound/sound_data.h"
#include "view/sound/sound_player.h"

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace blasto::editor {

class SoundBrowser {
public:
    SoundBrowser(PanelHost& host, Library& library) : host_(host), library_(library) {}

    void draw();
    // The level meter; also while the panel is not drawn.
    void update(double seconds);
    sh::Result<std::string> command(std::span<const std::string> words);
    // A sound as scripts name it: show("amfx", 3). False when there is none.
    bool show(std::string_view bank, int number);
    bool play_sound(std::string_view bank, int number);
    bool play_music(std::string_view name);
    bool play_speech(int line);
    void stop();
    bool playing() const;
    // Puts a WAV file (PCM) in the place of a sample or a line of speech, a path below convert/, in the mod.
    sh::Result<void> replace(const std::string& path, const std::filesystem::path& wav);
    void refresh();

    // Look for this text in the scripts.
    std::function<void(const std::string& text)> on_search;

private:
    enum class List : int { Sounds, Music, Speech };
    struct Wave {  // of a file, for its picture
        std::vector<float> low, high;
        double seconds = 0.0;
        int rate = 0, channels = 0;
        bool good = false;
    };
    view::SoundPlayer& player();
    std::shared_ptr<const SoundBank> bank(const std::string& name);
    // The bank whose instruments play a music, and the sound of it that starts the music.
    std::pair<std::string, s32> instruments_of(const std::string& music);
    // What an entry stands for after its aliases and random groups; null: nothing that sounds.
    const BankSound* resolve(std::shared_ptr<const SoundBank>& bank, int number, int depth = 0);
    std::vector<std::string> samples_of(const SoundBank& bank, const BankSound& sound) const;
    const Wave& wave(const std::string& path);
    void draw_controls();
    void draw_sounds();
    void draw_music();
    void draw_speech();
    void draw_sample(const std::string& path);
    void draw_wave(const Wave& wave, float width, float height);
    void play_file(const std::string& path);
    void export_file(const std::string& path);

    PanelHost& host_;
    Library& library_;
    List list_ = List::Sounds;
    std::unique_ptr<view::SoundPlayer> player_;
    std::map<std::string, std::shared_ptr<const SoundBank>> banks_;
    std::map<std::string, std::pair<std::string, s32>, std::less<>> of_no_level_;  // music -> instruments, first sound
    std::vector<LevelSounds> levels_;
    SpeechFile lines_[2];  // of the levels and of the cut scenes
    bool tables_read_ = false;
    std::map<std::string, Wave> waves_;

    std::string bank_;
    int sound_ = -1;
    bool scroll_ = false;
    std::string track_;
    int speech_ = 0, line_ = -1;  // which of lines_, which line

    float volume_ = 1.f, meter_ = 0.f;
    int random_ = 0;  // which one of a random group is next
    std::string now_;
    std::vector<view::SoundVoices> voices_;
    std::vector<sh::audio::VoiceId> raw_;
    bool music_on_ = false;
    int music_volume_ = 127;
    std::string ask_path_;  // the file a path is asked for
    char path_[512] = "";
};

}  // namespace blasto::editor
