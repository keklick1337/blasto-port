// blasto-sound [--data DIR] music LEVEL [--seconds N] [--danger N] [--set VARIABLE=VALUE]... [--volume N] [--dry]
//              [--wav FILE] [--notes FILE]
// blasto-sound [--data DIR] sound BANK NUMBER [--seconds N] [--wav FILE]
//
// The first line of the output tells what was heard: length, peak, loudness, clipped frames, sections of the music.
#include "formats/audio/wav.h"
#include "view/sound/sound_player.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace blasto;

struct Options {
    std::filesystem::path data = "gamedata/convert";
    std::vector<std::string> words;
    double seconds = 0.0;
    int danger = 0;
    int volume = 127;  // of the options; the original starts with 110
    std::vector<std::pair<int, int>> variables;
    std::filesystem::path wav, notes;
    std::filesystem::path follow;  // with --notes: a line for each tick, the danger and then VARIABLE=VALUE
    bool dry = false;              // without reverb, as the oracle records
};

int usage() {
    std::fprintf(stderr,
                 "blasto-sound [--data DIR] music LEVEL [--seconds N] [--danger N] [--set VARIABLE=VALUE] [--volume N] "
                 "[--dry] [--wav FILE] "
                 "[--notes FILE [--follow FILE]]\n"
                 "blasto-sound [--data DIR] sound BANK NUMBER [--seconds N] [--dry] [--wav FILE]\n");
    return 2;
}

bool parse(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const auto next = [&] { return i + 1 < argc ? argv[++i] : ""; };
        if (arg == "--data") {
            o.data = next();
        } else if (arg == "--seconds") {
            o.seconds = std::atof(next());
        } else if (arg == "--danger") {
            o.danger = std::atoi(next());
        } else if (arg == "--volume") {
            o.volume = std::atoi(next());
        } else if (arg == "--set") {
            const std::string pair = next();
            const auto at = pair.find('=');
            if (at == std::string::npos) return false;
            o.variables.emplace_back(std::atoi(pair.c_str()), std::atoi(pair.c_str() + at + 1));
        } else if (arg == "--wav") {
            o.wav = next();
        } else if (arg == "--notes") {
            o.notes = next();
        } else if (arg == "--follow") {
            o.follow = next();
        } else if (arg == "--dry") {
            o.dry = true;
        } else if (arg.starts_with("--")) {
            return false;
        } else {
            o.words.push_back(arg);
        }
    }
    return true;
}

// Writes down the voices the sequencer asks for, with the step they begin in.
class NoteList final : public view::VoiceOutput {
public:
    int step = 0;
    std::string text;

    u64 start(const view::VoiceStart& v) override {
        char line[160];
        std::snprintf(line, sizeof line, "{\"step\":%d,\"sample\":%d,\"note\":%d,\"pitch\":%d,\"vol\":[%d,%d]}\n", step,
                      v.tone->sample, v.note, v.pitch, v.volume.left, v.volume.right);
        text += line;
        return ++count_;
    }
    void set_volume(u64, const view::Stereo&) override {}
    void set_pitch(u64, s32) override {}
    void release(u64) override {}

private:
    u64 count_ = 0;
};

struct Heard {
    std::vector<std::int16_t> samples;
    double peak = 0.0, square = 0.0;
    long clipped = 0;
    int voices = 0;  // at most at a time
};

void render(sh::audio::Mixer& mixer, double seconds, Heard& out) {
    std::array<std::int16_t, 1470 * 2> block{};
    for (int i = 0; i < static_cast<int>(seconds * 30.0); ++i) {
        mixer.render(block.data(), 1470);
        out.voices = std::max(out.voices, mixer.voices());
        for (const std::int16_t s : block) {
            out.peak = std::max(out.peak, std::abs(static_cast<double>(s)));
            out.square += static_cast<double>(s) * s;
            if (s == 32767 || s == -32768) ++out.clipped;
        }
        out.samples.insert(out.samples.end(), block.begin(), block.end());
    }
}

int finish(const Options& o, Heard& heard, const std::string& more) {
    const auto n = static_cast<double>(std::max<std::size_t>(heard.samples.size(), 1));
    std::printf("%.1f s  peak %.0f  rms %.0f  clipped %ld  voices %d%s\n", n / 2 / 44100, heard.peak,
                std::sqrt(heard.square / n), heard.clipped, heard.voices, more.c_str());
    if (o.wav.empty()) return 0;
    sh::formats::audio::Wav wav;
    wav.channels = 2;
    wav.samples = std::move(heard.samples);
    const auto bytes = sh::formats::audio::write_wav(wav);
    if (!bytes) return 1;
    std::ofstream file(o.wav, std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.value().data()), static_cast<std::streamsize>(bytes.value().size()));
    return file ? 0 : 1;
}

int play_music(const Options& o, const ReadFile& read) {
    std::string error;
    const auto levels = read_level_sounds(read, &error);
    const auto row = std::find_if(levels.begin(), levels.end(), [&](const auto& l) { return l.level == o.words[1]; });
    if (row == levels.end()) {
        std::fprintf(stderr, "no level %s: %s\n", o.words[1].c_str(), error.c_str());
        return 1;
    }
    const auto bank = read_sound_bank(read, row->music_bank, &error);
    const auto track = read_music(read, row->music, &error);
    if (bank == nullptr || track == nullptr) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    const BankSound& entry = bank->sounds.at(static_cast<std::size_t>(row->first_sound));
    const double seconds = o.seconds > 0.0 ? o.seconds : 60.0;
    const view::Stereo volume = view::place(entry.volume, entry.pan, o.volume, false);

    if (!o.notes.empty()) {
        NoteList list;
        std::ifstream follow(o.follow);
        view::MusicPlayer music(list);
        for (const auto& [number, value] : o.variables) music.set_variable(number, value);
        music.set_danger(o.danger);
        music.set_volume(volume, false);
        music.play(bank, track, std::max(entry.sequence, 0), entry.program);
        for (; list.step < static_cast<int>(seconds * view::MusicPlayer::kStepsPerSecond); ++list.step) {
            std::string line;
            if (list.step % 4 == 0 && std::getline(follow, line)) {
                std::istringstream words(line);
                std::string word;
                for (bool first = true; words >> word; first = false) {
                    const auto at = word.find('=');
                    if (first) {
                        music.set_danger(std::atoi(word.c_str()));
                    } else if (at != std::string::npos) {
                        music.set_variable(std::atoi(word.c_str()), std::atoi(word.c_str() + at + 1));
                    }
                }
            }
            music.step();
        }
        std::ofstream(o.notes) << list.text;
    }

    sh::audio::Mixer mixer;
    view::SoundPlayer player(mixer, read);
    if (!o.dry) player.set_reverb(row->reverb_type, row->reverb_depth);
    for (const auto& [number, value] : o.variables) player.set_music_variable(number, value);
    player.set_danger(o.danger);
    player.set_music_volume(volume);
    player.play_music(bank, track, std::max(entry.sequence, 0), entry.program);
    Heard heard;
    std::string sections;
    u32 before = 0;
    for (int tenth = 0; tenth < static_cast<int>(seconds * 10.0); ++tenth) {
        render(mixer, 0.1, heard);
        const u32 now = player.music_sections();
        if (now == before) continue;
        before = now;
        char text[32];
        std::snprintf(text, sizeof text, "%s%.1f:", sections.empty() ? "" : " ", tenth / 10.0);
        sections += text;
        for (int i = 0; i < 32; ++i) {
            if ((now >> i & 1) != 0) sections += (sections.back() == ':' ? "" : "+") + std::to_string(i);
        }
    }
    return finish(o, heard, "  sections " + sections);
}

int play_sound(const Options& o, const ReadFile& read) {
    std::string error;
    const std::shared_ptr<const SoundBank> bank = read_sound_bank(read, o.words[1], &error);
    const auto number = static_cast<std::size_t>(o.words.size() > 2 ? std::atoi(o.words[2].c_str()) : 0);
    if (bank == nullptr || number >= bank->sounds.size()) {
        std::fprintf(stderr, "no such sound %s\n", error.c_str());
        return 1;
    }
    const BankSound& sound = bank->sounds[number];
    sh::audio::Mixer mixer;
    view::SoundPlayer player(mixer, read);
    const auto voices =
        player.start(bank, sound.program, sound.note, sound.fine, view::place(sound.volume, sound.pan, 127, false),
                     sound.kind == SoundKind::Tracked, sh::audio::Group::Effects);
    Heard heard;
    render(mixer, o.seconds > 0.0 ? o.seconds : 3.0, heard);
    return finish(o, heard, player.playing(voices) ? "  goes on" : "");
}

}  // namespace

int main(int argc, char** argv) {
    Options o;
    if (!parse(argc, argv, o) || o.words.size() < 2) return usage();
    const ReadFile read = [&](const std::string& path) -> std::optional<std::string> {
        std::ifstream file(o.data / path, std::ios::binary);
        if (!file) return std::nullopt;
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    if (o.words[0] == "music") return play_music(o, read);
    if (o.words[0] == "sound") return play_sound(o, read);
    return usage();
}
