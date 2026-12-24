#include "app/screens/screen.h"

#include <algorithm>
#include <cmath>

namespace blasto::app {

namespace {

struct Art {
    const char* music_page;
    const char* speech_page;
    int count;
};
// Which picture each layout belongs to, in the order of the layouts.  // [D_80078F8C, D_80078FEC]
constexpr Art kArt[] = {
    {"S_OVERLY", "V_OVERLY", 7}, {"S_MONO", "S_MONO", 4},     {"S_ARROW", "S_ARROW", 2},   {"S_BKNOB1", "S_BKNOB1", 2},
    {"S_BKNOB2", "S_BKNOB2", 2}, {"S_BKNOB3", "S_BKNOB3", 2}, {"S_BKNOB4", "S_BKNOB4", 2}, {"S_BKNOB5", "S_BKNOB5", 2},
    {"M_NEEDLE", "M_NEEDLE", 1}, {"S_NEEDLE", "S_NEEDLE", 1}, {"S_DIAL", "S_DIAL", 4},     {"S_GLASS", "S_GLASS", 4},
    {nullptr, "V_VERBOS", 2},
};

// [D_80078CD0]
constexpr SpriteLayout kLayouts[35] = {
    {96, 88, 120, 32, 0, 96, 120, 128, 2},   {98, 192, 128, 32, 0, 0, 128, 32, 2},
    {303, 56, 32, 32, 96, 32, 128, 64, 2},   {399, 56, 32, 32, 96, 64, 128, 96, 2},
    {303, 168, 32, 32, 64, 64, 96, 96, 2},   {399, 160, 32, 32, 64, 32, 96, 64, 2},
    {439, 88, 64, 64, 0, 32, 64, 96, 2},     {443, 51, 57, 11, 0, 53, 57, 64, 2},
    {452, 103, 37, 11, 0, 65, 37, 76, 1},    {441, 64, 48, 52, 0, 0, 48, 52, 2},
    {447, 121, 47, 38, 51, 0, 98, 38, 2},    {24, 92, 46, 39, 0, 0, 46, 39, 2},
    {24, 92, 46, 39, 0, 39, 46, 78, 2},      {340, 41, 48, 48, 2, 2, 0, 0, 2},
    {340, 156, 48, 48, 2, 2, 0, 0, 2},       {340, 41, 48, 48, 2, 2, 0, 0, 2},
    {340, 156, 48, 48, 2, 2, 0, 0, 2},       {340, 41, 48, 48, 2, 2, 0, 0, 2},
    {340, 156, 48, 48, 2, 2, 0, 0, 2},       {340, 41, 48, 48, 2, 2, 0, 0, 2},
    {340, 156, 48, 48, 2, 2, 0, 0, 2},       {340, 41, 48, 48, 1, 1, 0, 0, 2},
    {340, 156, 48, 48, 1, 1, 0, 0, 2},       {156, 20, 16, 56, 0, 0, 0, 0, 8},
    {156, 120, 16, 56, 0, 0, 0, 0, 8},       {53, 25, 100, 52, 0, 0, 100, 52, 9},
    {152, 25, 113, 52, 0, 52, 113, 104, 9},  {53, 126, 100, 52, 0, 0, 100, 52, 9},
    {152, 126, 113, 52, 0, 52, 113, 104, 9}, {53, 25, 100, 52, 0, 0, 100, 52, 7},
    {152, 25, 113, 52, 0, 52, 113, 104, 7},  {53, 126, 100, 52, 0, 0, 100, 52, 7},
    {152, 126, 113, 52, 0, 52, 113, 104, 7}, {68, 199, 128, 19, 0, 0, 128, 19, 2},
    {195, 199, 69, 19, 0, 19, 69, 38, 2},
};
constexpr int kFirstKnob = 13, kNeedles = 23, kGlass = 29;

constexpr int kFull = 0x80, kStepSize = 8;
int to_dial(int percent) { return (percent * kFull / 100 + kStepSize / 2) / kStepSize * kStepSize; }

// Dialogue lines that are heard while the speech volume is set.  // [D_800794E8]
constexpr int kSpeechSamples[] = {103, 262, 84, 48, 249};

// The dials: music and effects on the first page, speech and how much Blasto talks on the second.
class SoundScreen final : public Screen {
public:
    SoundScreen(FrontEndState& state, bool speech_page) : state_(state), speech_page_(speech_page) {}

    void step(Shell& shell, const MenuInput& in) override {
        if (!loaded_) {
            upper_ = to_dial(shell.number(speech_page_ ? "volume_speech" : "volume_music"));
            lower_ = speech_page_ ? to_dial(shell.number("verbosity") * 10) : to_dial(shell.number("volume_effects"));
            loaded_ = true;
        }
        stereo_ = !shell.on("mono");
        if (lit_steps_ > 0 && --lit_steps_ == 0) lit_ = -1;
        shell.sound.repeat_music(!leaving_);  // there is something to hear while its volume is set
        if (leaving_) {
            if (!fade_.out()) return;
            if (chosen_ == Entry::Switch) go(make_sound_screen(state_, !speech_page_));
            else go(make_title_screen(state_, true));
            return;
        }
        if (!shown_) {
            shown_ = fade_.in();
            return;
        }
        int turn = (in.held & kButtonRight) != 0 ? 1 : (in.held & kButtonLeft) != 0 ? -1 : 0;
        // The original turns the dials with every pass of its loop, 16 steps in a quarter of a second.
        if (turn != 0 && turning_++ % 2 != 0) turn = 0;
        if (turn == 0 && (in.held & (kButtonLeft | kButtonRight)) == 0) turning_ = 0;
        bool confirm = in.hit(kButtonCross);
        if (in.pointer_moved || in.clicked) point(shell, in, confirm, turn);
        if (in.wheel != 0) turn = in.wheel;
        if (const int drawn = pull(in); drawn != 0) turn = drawn;

        if (in.hit(kButtonUp)) return move(shell, 1);
        if (in.hit(kButtonDown)) return move(shell, -1);
        if (turn != 0 && (chosen_ == Entry::Upper || chosen_ == Entry::Lower)) return turn_dial(shell, turn);
        if (confirm && chosen_ == Entry::Upper && speech_page_) return speak(shell);
        if (confirm && chosen_ == Entry::Lower && !speech_page_) return shell.sound.effect(1);
        if (confirm && chosen_ == Entry::Mono) {
            shell.set("mono", stereo_ ? 1 : 0);
            shell.sound.effect(0);
            return;
        }
        if (confirm && chosen_ == Entry::Switch) {
            shell.sound.effect(0);
            leaving_ = true;
            return;
        }
        if ((confirm && chosen_ == Entry::Exit) || in.hit(kButtonStart | kButtonTriangle)) {
            chosen_ = Entry::Exit;
            shell.sound.effect(0);
            leaving_ = true;
        }
    }

    void draw(Shell& shell, view::Scene& scene) override {
        // The panel has holes where the dials are.
        shell.picture(scene, speech_page_ ? "V_SCREEN" : "S_SCREEN");
        int index = 0;
        for (const Art& art : kArt) {
            const char* name = speech_page_ ? art.speech_page : art.music_page;
            if (!name) break;
            for (int i = 0; i < art.count; ++i, ++index)
                if (visible(index)) draw_part(shell, scene, name, index);
        }
        fade_.draw(scene);
    }

private:
    enum class Entry { Lower, Switch, Upper, Mono, Exit };

    bool visible(int i) const {
        const int upper = upper_ / kStepSize, lower = lower_ / kStepSize;
        switch (i) {
            case 0: return chosen_ == Entry::Upper;
            case 1: return chosen_ == Entry::Lower && !speech_page_;
            case 2: case 3: case 4: case 5: return i == lit_;
            case 6: return chosen_ == Entry::Exit && speech_page_;
            case 7: return chosen_ == Entry::Mono && stereo_;
            case 8: return chosen_ == Entry::Mono && !stereo_;
            case 9: return !speech_page_ && !stereo_;
            case 10: return chosen_ == Entry::Exit && !speech_page_;
            case 11: return chosen_ == Entry::Switch;
            case 12: return chosen_ != Entry::Switch;
            case 33: case 34: return chosen_ == Entry::Lower;
            default: break;
        }
        if (i < kNeedles) return i == kFirstKnob + (upper >> 2) * 2 || i == kFirstKnob + (lower >> 2) * 2 + 1;
        return true;
    }

    void draw_part(Shell& shell, view::Scene& scene, const char* name, int i) const {
        SpriteLayout l = kLayouts[i];
        if (i == 0 && speech_page_) {
            l.x = 0x58, l.y = 0x5A, l.w = 0x80, l.u1 = 0x80;
        }
        const int position = ((i - kFirstKnob) & 1) == 0 ? upper_ / kStepSize : lower_ / kStepSize;
        if (i >= kFirstKnob && i < kNeedles) return shell.sprite_frame(scene, name, l, position % 4);
        if (i == kNeedles || i == kNeedles + 1) return draw_needle(shell, scene, name, l, position);
        shell.sprite(scene, name, l, i >= kGlass && i < kGlass + 4 ? sh::gfx::Blend::Average : sh::gfx::Blend::Opaque);
    }

    // The needle turns about its foot and is drawn twice as wide.  // [8005814C]
    static void draw_needle(Shell& shell, view::Scene& scene, const char* name, const SpriteLayout& l, int position) {
        const view::Texture texture = shell.textures.find(name);
        const float angle = static_cast<float>(position * 128 - 0x400) * 6.2831853f / 4096.f;
        const float c = std::cos(angle), s = std::sin(angle);
        constexpr float kFootX = 8.f, kFootY = 56.f;
        const auto corner = [&](float x, float y, float u, float v) {
            x -= kFootX, y -= kFootY;
            return view::CanvasVertex{static_cast<float>(l.x) + kFootX + 2.f * (x * c - y * s),
                                      static_cast<float>(l.y) + kFootY + x * s + y * c, u, v, {}};
        };
        const float w = l.w, h = l.h, u = texture.width - 1.f, v = texture.height - 1.f;
        view::ScreenStyle style;
        style.texture = texture;
        style.order = l.order;
        scene.screen_quad({corner(0, 0, 0, 0), corner(w - 1, 0, u, 0), corner(0, h, 0, v), corner(w, h, u, v)}, style);
    }

    void move(Shell& shell, int way) {
        static constexpr Entry kMusicRing[] = {Entry::Lower, Entry::Switch, Entry::Upper, Entry::Mono, Entry::Exit};
        static constexpr Entry kSpeechRing[] = {Entry::Lower, Entry::Switch, Entry::Upper, Entry::Exit};
        const std::span<const Entry> ring = speech_page_ ? std::span<const Entry>(kSpeechRing) : kMusicRing;
        const auto at = std::find(ring.begin(), ring.end(), chosen_) - ring.begin();
        const auto count = static_cast<std::ptrdiff_t>(ring.size());
        chosen_ = ring[static_cast<std::size_t>((at + way + count) % count)];
        shell.sound.effect(0);
    }

    void turn_dial(Shell& shell, int way) {
        const bool upper = chosen_ == Entry::Upper;
        int& value = upper ? upper_ : lower_;
        const int before = value;
        value = std::clamp(value + way * kStepSize, 0, kFull);
        if (value == before) return;
        lit_ = (upper ? 2 : 4) + (way > 0 ? 1 : 0);
        lit_steps_ = 5;
        const int percent = value * 100 / kFull;
        if (upper) shell.set(speech_page_ ? "volume_speech" : "volume_music", percent);
        else if (speech_page_) shell.set("verbosity", value * 10 / kFull);
        else shell.set("volume_effects", percent);
        shell.sound.effect(0);
        if (upper && speech_page_) speak(shell);
    }

    void speak(Shell& shell) {
        if (shell.sound.speech_playing()) return;
        shell.sound.speech(kSpeechSamples[sample_++ % std::size(kSpeechSamples)]);
    }

    // The needle follows the pointer that took it; a knob that is held goes on turning.
    int pull(const MenuInput& in) {
        constexpr float kFootX = 159.f;
        const auto foot = [](Entry entry) { return entry == Entry::Upper ? 76.f : 177.f; };
        if (in.clicked) {
            held_steps_ = 0;
            const bool dial = chosen_ == Entry::Upper || chosen_ == Entry::Lower;
            needle_ = dial && in.over(53, foot(chosen_) - 56.f, 212, 60);
            knob_ = dial && !needle_ && in.over(296, chosen_ == Entry::Upper ? 40.f : 154.f, 140, 52);
        }
        if (!in.down) needle_ = knob_ = false;
        if (knob_) return ++held_steps_ > 20 && held_steps_ % 6 == 0 ? (in.x < 364 ? -1 : 1) : 0;
        if (!needle_) return 0;
        const float angle = std::atan2((in.x - kFootX) * 0.625f, std::max(foot(chosen_) - in.y, 0.f));
        const int wanted = static_cast<int>(std::lround((angle / 3.14159265f + 0.5f) * kFull / kStepSize)) * kStepSize;
        const int now = chosen_ == Entry::Upper ? upper_ : lower_;
        return wanted > now ? 1 : wanted < now ? -1 : 0;
    }

    void point(Shell& shell, const MenuInput& in, bool& confirm, int& turn) {
        if (needle_ || knob_) return;
        const auto choose = [&](Entry entry) {
            if (chosen_ != entry) shell.sound.effect(0);
            chosen_ = entry;
        };
        if (in.over(53, 20, 212, 100)) choose(Entry::Upper);
        else if (in.over(53, 122, 212, 100)) choose(Entry::Lower);
        else if (in.over(16, 84, 60, 50)) choose(Entry::Switch), confirm |= in.clicked;
        else if (!speech_page_ && in.over(436, 48, 70, 70)) choose(Entry::Mono), confirm |= in.clicked;
        else if (in.over(436, 118, 70, 46)) choose(Entry::Exit), confirm |= in.clicked;
        else if (in.over(296, 40, 140, 52)) choose(Entry::Upper), turn = in.clicked ? (in.x < 364 ? -1 : 1) : turn;
        else if (in.over(296, 154, 140, 52)) choose(Entry::Lower), turn = in.clicked ? (in.x < 364 ? -1 : 1) : turn;
    }

    FrontEndState& state_;
    bool speech_page_;
    bool loaded_ = false, stereo_ = true;
    int upper_ = 0, lower_ = 0;  // 0..128
    Entry chosen_ = Entry::Lower;
    int lit_ = -1, lit_steps_ = 0;  // the arrow beside a dial that was turned
    int turning_ = 0;
    bool needle_ = false, knob_ = false;
    int held_steps_ = 0;
    std::size_t sample_ = 0;
    Fade fade_{255};
    bool shown_ = false, leaving_ = false;
};

}  // namespace

std::unique_ptr<Screen> make_sound_screen(FrontEndState& state, bool speech_page) {
    return std::make_unique<SoundScreen>(state, speech_page);
}

}  // namespace blasto::app
