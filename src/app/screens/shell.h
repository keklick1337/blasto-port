// What the screens around the game share: pictures and text on the original's 512 x 240 canvas, sounds, texts in the
// player's language, settings by name.
#pragma once

#include "app/game.h"
#include "app/screens/menu_input.h"
#include "view/hud/game_font.h"
#include "view/scene.h"
#include "view/texture_store.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace blasto::app {

// A part of a picture and where it goes, as the tables of the original write it.
struct SpriteLayout {
    short x, y, w, h;
    short u0 = 0, v0 = 0, u1 = 0, v1 = 0;  // u1, v1 = 0: the whole picture. Animated: v0 columns, u0 rows
    short order = 2;
    std::uint8_t light = 128;  // 128 = as the picture is
};

// The sounds the menus make (app/game/menu_sounds.h).
class MenuSound {
public:
    virtual ~MenuSound() = default;
    enum Effect { kMove = 0, kChoose = 1, kChange = 2 };  // the numbers of the bank SHLL
    virtual void effect(int number) = 0;
    virtual void music(std::string_view level) = 0;       // the music of a "level" of the song table: SHELL
    virtual void stop_music() = 0;
    // The theme ends after two minutes; with this it goes back to its beginning, now if it is over.  // [80050898]
    virtual void repeat_music(bool on) = 0;
    virtual void speech(int clip) = 0;                    // of MAINDIAG
    virtual bool speech_playing() const = 0;
};

class Shell {
public:
    Shell(Services& services, view::TextureStore& textures, view::GameFonts& fonts, MenuSound& sound)
        : services(services), textures(textures), fonts(fonts), sound(sound) {}

    Services& services;
    view::TextureStore& textures;
    view::GameFonts& fonts;
    MenuSound& sound;

    // The text in the player's language ("ui.<english>" of gamedata/text/*.json), else as it is.
    std::string tr(std::string_view english) const;
    // By the key of the text itself.
    std::string tr_key(std::string_view key) const { return std::string(services.strings(key)); }

    // The player arranges the controls on a touch screen; empty where nobody can.
    std::function<void()> arrange_touch;
    // The level editor over what is shown now; empty where there is none.
    std::function<void()> open_editor;
    // The debug menu over the game; empty while none is played.
    std::function<void()> open_debug_menu;

    // Settings by name. A name that does not exist reads as 0 and "".
    int number(std::string_view setting) const;
    bool on(std::string_view setting) const { return number(setting) != 0; }
    std::string text(std::string_view setting) const;
    void set(std::string_view setting, int value) const;
    void set(std::string_view setting, std::string_view value) const;

    // --- drawing ---
    // A picture of 512 x 240; its edges go on to the sides of a wider window.
    void picture(view::Scene& scene, std::string_view name, int order = 6, bool fill_sides = true) const;
    static void picture(view::Scene& scene, const view::Texture& texture, int order = 6, bool fill_sides = true);
    void sprite(view::Scene& scene, std::string_view name, const SpriteLayout& layout,
                sh::gfx::Blend blend = sh::gfx::Blend::Opaque) const;
    // Frame `frame` of an animated layout.
    void sprite_frame(view::Scene& scene, std::string_view name, const SpriteLayout& layout, int frame) const;
    // The dark box behind the entry that is chosen, with the size of its text.  // [D_80083E00, D_80083E30]
    static void highlight(view::Scene& scene, int x, int y, int width, int height, int order = 5);
};

// The full-screen fade of the front end: 0 = the picture, 255 = black. Moves 7 a step.  // [8003C2D8]
class Fade {
public:
    explicit Fade(int level = 255) : level_(level) {}
    bool in();   // true once the picture is there
    bool out();  // true once it is black
    int level() const { return level_; }
    void set(int level) { level_ = level; }
    void draw(view::Scene& scene) const;

private:
    static constexpr int kStep = 7;
    int level_;
};

}  // namespace blasto::app
