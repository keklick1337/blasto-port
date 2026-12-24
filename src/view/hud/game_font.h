// The two fonts of the game and its text routine, for the 512 x 240 canvas: front end, menus, titles and script texts.
// They are drawn as outlines made from the large font (letter_sheet.h), or as the console's pixels. Both take the same
// place. Characters neither has come from the program's outline font in the same colours.
#pragma once

#include "render/text/font.h"
#include "view/hud/letter_sheet.h"
#include "view/scene.h"
#include "view/view_part.h"

#include <optional>
#include <string_view>

namespace blasto::view {

enum class FontId : std::uint8_t {
    Large,  // BFNTLGSM, 31 lines high, silver
    Small,  // BFNTSMSM, 12 lines high, orange
};

struct TextLook {
    FontId font = FontId::Small;
    int scale = 0x1000;          // 4096 = the font's own size
    std::optional<Color> color;  // unset: the font's own
    int order = 1;               // ScreenStyle::order; the shadow lies one behind
    bool translucent = false;    // half text, half background, or `blend`
    Blend blend = Blend::Average;
    int wobble = 0;              // every second letter that far down, the others up
    Anchor anchor = Anchor::Center;
    float opacity = 1.f;
    bool shadow = true;
    int widest = 496;            // draw_centered() makes a longer text smaller: some languages need more room
    float offset_x = 0.f, offset_y = 0.f;  // parts of a line, for texts that move
};

// What to add to a place of the last tick to be on the way to it from the one before. A long way is another place.
inline float on_the_way(int before, int now, float alpha) {
    const int way = now - before;
    return way > 40 || way < -40 ? 0.f : static_cast<float>(way) * (alpha - 1.f);
}

class GameFonts {
public:
    explicit GameFonts(TextureStore& textures, sh::text::Font* other = nullptr,
                       const ViewOptions& options = kDefaultViewOptions)
        : textures_(textures), other_(other), options_(options), letters_(textures) {}

    // Pixels of the target per canvas line, for sharp outlines of the other font.
    void set_pixel_scale(float scale) { pixel_scale_ = scale; }

    static int line_height(const TextLook& look);
    int width(std::string_view text, const TextLook& look = {}) const;  // [80045D2C]
    void draw(Scene& scene, int x, int y, std::string_view text, const TextLook& look = {}) const;  // [80045F54]
    void draw_centered(Scene& scene, int x, int y, std::string_view utf8, const TextLook& look = {}) const;  // [80046AA0]

private:
    // Where a character's picture comes from. `advance` is in units of the canvas at scale 1.
    struct Source {
        const DrawnLetter* letter = nullptr;
        const FontCell* cell = nullptr;
        float squeeze_x = 1.f, squeeze_y = 1.f;  // of the letter
        float advance = 0.f;
    };
    Source source_of(char32_t c, const TextLook& look, bool other_text) const;
    bool needs_other_font(std::string_view utf8, const TextLook& look) const;
    int advance_of(char32_t c, const TextLook& look, bool other_text) const;

    TextureStore& textures_;
    sh::text::Font* other_;
    const ViewOptions& options_;
    mutable LetterSheet letters_;
    float pixel_scale_ = 4.f;
};

}  // namespace blasto::view
