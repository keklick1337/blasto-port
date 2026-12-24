// Fonts: glyph rectangles in textures. A TrueType font rasterises what it is asked for, at the size it is shown at; a
// sheet font takes its glyphs from a picture of the game.
#pragma once

#include "render/gfx/textures.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace sh::i18n {
class OutlineFont;
}

namespace sh::text {

struct Glyph {
    gfx::TextureId texture;         // none: nothing to draw (a space)
    float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
    // Relative to the pen on the top of the line, in units of the size the glyph was asked at.
    float x = 0, y = 0, w = 0, h = 0;
    float advance = 0;
    bool colored = false;           // the picture has colours of its own (tinted by the text colour all the same)
};

class Font {
public:
    virtual ~Font() = default;
    // `size`: height of a line in the caller's units; `pixel_scale`: target pixels per unit, for sharp outlines.
    virtual Glyph glyph(char32_t cp, float size, float pixel_scale) = 0;
    virtual bool has(char32_t cp) const = 0;
    // Distance between lines at `size`.
    virtual float line_height(float size) const { return size; }
};

// TrueType/OpenType. Characters the first face lacks are taken from the ones added after it.
class OutlineTextFont final : public Font {
public:
    explicit OutlineTextFont(gfx::Textures& textures);
    ~OutlineTextFont() override;
    // `language`: of the faces for scripts that differ by language, see prefer().
    bool add_face(std::vector<std::uint8_t> bytes, std::string language = {});
    bool add_file(const std::filesystem::path& file);
    // The face of this language comes before the other languages' for characters the first face lacks: Chinese and
    // Japanese write the same character differently.
    void prefer(std::string_view language);
    // Asked once for each character no face has; the face it gives is added.
    using Finder = std::function<std::unique_ptr<i18n::OutlineFont>(char32_t cp)>;
    void set_finder(Finder finder) { finder_ = std::move(finder); }

    Glyph glyph(char32_t cp, float size, float pixel_scale) override;
    bool has(char32_t cp) const override;

private:
    struct Page {
        gfx::TextureId texture;
        int x = 1, y = 1, row = 0;
    };
    const i18n::OutlineFont* face_for(char32_t cp) const;
    const i18n::OutlineFont* find_face(char32_t cp);
    bool place(int w, int h, int& page, int& x, int& y);

    gfx::Textures& textures_;
    struct Face {
        std::unique_ptr<i18n::OutlineFont> font;
        std::string language;
    };
    std::vector<Face> faces_;
    std::string preferred_;
    Finder finder_;
    std::unordered_set<char32_t> missing_;
    std::vector<Page> pages_;
    std::unordered_map<std::uint64_t, Glyph> cache_;  // by character and pixel size, in pixels
};

// Glyphs cut from one or more textures. Sizes are the picture's pixels, scaled by size / cell_height.
class SheetFont final : public Font {
public:
    SheetFont(gfx::Textures& textures, float cell_height) : textures_(textures), cell_height_(cell_height) {}
    // The rectangle x y w h of `sheet` (texels) for `cp`; `offset_x/y` move it from the pen, `advance` moves the pen.
    void add(char32_t cp, gfx::TextureId sheet, float x, float y, float w, float h, float advance, float offset_x = 0.f,
             float offset_y = 0.f);
    void set_space(float advance) { space_ = advance; }
    // Lower case is looked up as upper case (and the other way round) when only one is in the sheet.
    void set_fold_case(bool on) { fold_case_ = on; }
    void set_fallback(Font* font) { fallback_ = font; }  // for characters the sheet lacks; not owned

    Glyph glyph(char32_t cp, float size, float pixel_scale) override;
    bool has(char32_t cp) const override;

private:
    struct Cell {
        gfx::TextureId sheet;
        float x, y, w, h, advance, offset_x, offset_y;
    };
    const Cell* find(char32_t cp) const;
    gfx::Textures& textures_;
    float cell_height_;
    float space_ = 0.f;
    bool fold_case_ = false;
    Font* fallback_ = nullptr;
    std::map<char32_t, Cell> cells_;
};

// The fonts compiled into the engine (third_party/fonts, SIL OFL 1.1).
std::span<const std::uint8_t> builtin_ui_font();       // Inter SemiBold
std::span<const std::uint8_t> builtin_mono_font();     // JetBrains Mono NL
// Noto Sans, the characters the program's own texts use (tools/scripts/make_text_fonts.py).
struct LanguageFont {
    std::string_view language;
    std::span<const std::uint8_t> bytes;
};
std::span<const LanguageFont> builtin_language_fonts();

// Reads one character of UTF-8 from `at` on and moves it; a bad byte reads as U+FFFD.
char32_t next_char(std::string_view text, std::size_t& at);

// The text ready to be laid out from left to right: right-to-left runs reordered, Arabic letters joined. Texts that
// need nothing of it come back as they are.
std::string visual_order(std::string_view text);

}  // namespace sh::text
