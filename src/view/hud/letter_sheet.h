// The letters of the console's large font as outlines, with the drawn ones beside them, filled into textures at the
// size they are shown at.
#pragma once

#include "view/hud/drawn_letters.h"
#include "view/scene.h"

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

namespace blasto::view {

class LetterSheet {
public:
    explicit LetterSheet(TextureStore& textures) : textures_(textures) {}
    ~LetterSheet() { forget_pictures(); }
    LetterSheet(const LetterSheet&) = delete;
    LetterSheet& operator=(const LetterSheet&) = delete;

    // The outline of a character, 31 units high like the cells of the large font. nullptr: no such letter. `small`: as
    // in the small font # $ \ stand for the triangle, the square and the circle of the controller, and + everywhere for
    // the question mark; the wide forms U+FF01..FF5E are the signs themselves.
    const DrawnLetter* letter(char32_t c, bool small);

    struct Picture {
        sh::gfx::TextureId texture;
        TexelRect texels;                                        // of a page of kPage texels
        float left = 0.f, top = 0.f, width = 0.f, height = 0.f;  // in units of the letter
    };
    static constexpr int kPage = 1024;
    // White inside a black edge. `scale_x`, `scale_y`: pixels of the screen per unit of the letter.
    Picture picture(const DrawnLetter& letter, float scale_x, float scale_y);

private:
    struct Key {
        const DrawnLetter* letter;
        int width, height;
        auto operator<=>(const Key&) const = default;
    };
    struct Page {
        sh::gfx::TextureId texture;
        int x = 1, y = 1, row = 0;
    };
    std::optional<DrawnLetter> make(char32_t c);
    std::optional<DrawnLetter> traced(char32_t c);
    void forget_pictures();

    TextureStore& textures_;
    std::optional<TextureStore::Pixels> font_;
    bool font_read_ = false;
    std::map<char32_t, std::optional<DrawnLetter>> letters_;
    std::map<Key, Picture> pictures_;
    std::vector<Page> pages_;
};

// The cells of the large font: texels of BFNTLGSM.
struct FontCell {
    std::uint8_t u, v, w, h;
};
const FontCell* large_font_cell(char32_t c);

}  // namespace blasto::view
