#include "view/hud/game_font.h"

#include <string>
#include <string_view>

namespace blasto::view {

namespace {

constexpr float kPixelAspect = 0.625f;  // width of a canvas pixel by its height

using Glyph = FontCell;

constexpr int kFirstCharacter = 33;
constexpr char32_t kNoBreakSpace = 0xA0;

constexpr Glyph kLargeGlyphs[95] = {
    {18, 0, 12, 31}, {30, 0, 23, 31}, {84, 0, 27, 31}, {53, 0, 31, 31}, {111, 0, 28, 31}, {139, 0, 24, 31},
    {163, 0, 14, 31}, {177, 0, 12, 31}, {189, 0, 12, 31}, {201, 0, 17, 31}, {218, 0, 20, 31}, {0, 31, 9, 31},
    {9, 31, 19, 31}, {28, 31, 9, 31}, {37, 31, 24, 31}, {61, 31, 26, 31}, {87, 31, 15, 31}, {102, 31, 26, 31},
    {128, 31, 24, 31}, {152, 31, 23, 31}, {175, 31, 22, 31}, {197, 31, 20, 31}, {217, 31, 23, 31}, {0, 62, 25, 31},
    {25, 62, 25, 31}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0},
    {0, 0, 0, 0}, {50, 62, 24, 31}, {74, 62, 25, 31}, {99, 62, 28, 31}, {127, 62, 26, 31}, {153, 62, 22, 31},
    {175, 62, 22, 31}, {197, 62, 29, 31}, {226, 62, 24, 31}, {0, 93, 12, 31}, {12, 93, 18, 31}, {30, 93, 27, 31},
    {57, 93, 18, 31}, {75, 93, 25, 31}, {100, 93, 24, 31}, {124, 93, 26, 31}, {150, 93, 27, 31}, {177, 93, 29, 31},
    {206, 93, 26, 31}, {0, 124, 31, 31}, {31, 124, 25, 31}, {56, 124, 26, 31}, {82, 124, 27, 31},
    {109, 124, 31, 31}, {140, 124, 27, 31}, {167, 124, 29, 31}, {196, 124, 29, 31}, {0, 155, 11, 31},
    {11, 155, 24, 31}, {35, 155, 11, 31}, {46, 155, 17, 31}, {63, 155, 19, 31}, {82, 155, 14, 31},
    {50, 62, 24, 31}, {74, 62, 25, 31}, {99, 62, 28, 31}, {127, 62, 26, 31}, {153, 62, 22, 31}, {175, 62, 22, 31},
    {197, 62, 29, 31}, {226, 62, 24, 31}, {0, 93, 12, 31}, {12, 93, 18, 31}, {30, 93, 27, 31}, {57, 93, 18, 31},
    {75, 93, 25, 31}, {100, 93, 24, 31}, {124, 93, 26, 31}, {150, 93, 27, 31}, {177, 93, 29, 31},
    {206, 93, 26, 31}, {0, 124, 31, 31}, {31, 124, 25, 31}, {56, 124, 26, 31}, {82, 124, 27, 31},
    {109, 124, 31, 31}, {140, 124, 27, 31}, {167, 124, 29, 31}, {196, 124, 29, 31}, {96, 155, 11, 31},
    {107, 155, 12, 31}, {119, 155, 11, 31}, {130, 155, 17, 31}, {0, 0, 0, 0},
};

constexpr Glyph kSmallGlyphs[95] = {
    {6, 0, 6, 12}, {11, 0, 9, 8}, {19, 0, 12, 11}, {30, 0, 11, 11}, {90, 35, 7, 11}, {52, 0, 9, 12}, {60, 0, 6, 8},
    {65, 0, 6, 12}, {70, 0, 6, 12}, {75, 0, 7, 9}, {81, 0, 9, 12}, {89, 0, 5, 12}, {93, 0, 8, 7}, {100, 0, 4, 12},
    {103, 0, 10, 11}, {112, 0, 11, 12}, {0, 12, 6, 13}, {5, 12, 11, 13}, {15, 12, 10, 13}, {24, 12, 9, 13},
    {32, 12, 9, 13}, {40, 12, 9, 13}, {48, 12, 9, 13}, {56, 12, 11, 13}, {66, 12, 10, 13}, {0, 0, 0, 0},
    {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {75, 12, 10, 13},
    {84, 12, 11, 13}, {94, 12, 11, 13}, {104, 12, 11, 13}, {0, 24, 8, 13}, {7, 24, 9, 13}, {16, 24, 11, 13},
    {26, 24, 10, 13}, {36, 24, 6, 13}, {41, 24, 8, 13}, {48, 24, 11, 13}, {58, 24, 8, 13}, {65, 24, 10, 13},
    {74, 24, 10, 13}, {83, 24, 11, 13}, {93, 24, 11, 13}, {103, 24, 12, 13}, {114, 24, 11, 13}, {0, 35, 12, 13},
    {11, 35, 11, 13}, {21, 35, 10, 13}, {30, 35, 11, 13}, {40, 35, 13, 13}, {52, 35, 11, 13}, {62, 35, 12, 13},
    {73, 35, 12, 13}, {85, 35, 4, 11}, {40, 0, 13, 12}, {98, 35, 4, 11}, {103, 35, 5, 11}, {109, 35, 6, 11},
    {0, 47, 6, 8}, {75, 12, 10, 13}, {84, 12, 11, 13}, {94, 12, 11, 13}, {104, 12, 11, 13}, {0, 24, 8, 13},
    {7, 24, 9, 13}, {16, 24, 11, 13}, {26, 24, 10, 13}, {36, 24, 6, 13}, {41, 24, 8, 13}, {48, 24, 11, 13},
    {58, 24, 8, 13}, {65, 24, 10, 13}, {74, 24, 10, 13}, {83, 24, 11, 13}, {93, 24, 11, 13}, {103, 24, 12, 13},
    {114, 24, 11, 13}, {0, 35, 12, 13}, {11, 35, 11, 13}, {21, 35, 10, 13}, {30, 35, 11, 13}, {40, 35, 13, 13},
    {52, 35, 11, 13}, {62, 35, 12, 13}, {73, 35, 12, 13}, {5, 47, 5, 11}, {9, 47, 5, 12}, {13, 47, 5, 11},
    {17, 47, 8, 8}, {0, 0, 0, 0},
};

struct Font {
    const char* picture;
    int line, space, spacing;
    Color color;
    const Glyph* glyphs;
};
constexpr Font kFonts[] = {
    {"BFNTLGSM", 31, 18, 2, {128, 128, 128}, kLargeGlyphs},
    {"BFNTSMSM", 12, 6, 1, {255, 160, 64}, kSmallGlyphs},
};

const Font& font_of(const TextLook& look) { return kFonts[static_cast<std::size_t>(look.font)]; }

// Arrows have no picture in the console's fonts.
bool always_drawn(char32_t c) { return c == U'◄' || c == U'►'; }

// Letters, digits and signs that both fonts have; the others of the game's font are pictures of buttons and marks.
bool is_text(char32_t c) {
    return c > 0x7F || (c >= U'0' && c <= U'9') || (c >= U'A' && c <= U'Z') || (c >= U'a' && c <= U'z') ||
           std::u32string_view(U"!?.,:;-+()/%'\"").find(c) != std::u32string_view::npos;
}

const Glyph* glyph_of(const Font& font, char32_t c) {
    if (c == U'?') c = U'+';  // the texts of the disc write it so
    if (c < kFirstCharacter || c >= kFirstCharacter + 95) return nullptr;
    const Glyph& g = font.glyphs[c - kFirstCharacter];
    return g.w != 0 ? &g : nullptr;
}

// The outline letters are as high as the capitals of the game's fonts, and narrower than they are drawn: so are the
// game's own.
constexpr float kOtherSize = 1.12f, kOtherRise = -0.10f, kOtherWidth = 1.6f * 0.80f;

}  // namespace

const FontCell* large_font_cell(char32_t c) {
    return glyph_of(kFonts[static_cast<std::size_t>(FontId::Large)], c);
}

int GameFonts::line_height(const TextLook& look) { return font_of(look).line * look.scale >> 12; }

// A text with a letter the game's fonts lack is drawn in the other one throughout.
bool GameFonts::needs_other_font(std::string_view utf8, const TextLook& look) const {
    if (other_ == nullptr) return false;
    for (std::size_t at = 0; at < utf8.size();) {
        const char32_t c = sh::text::next_char(utf8, at);
        if (c <= 0x7F || c == kNoBreakSpace) continue;
        if (always_drawn(c)) continue;
        if (!options_.smooth_text || letters_.letter(c, look.font == FontId::Small) == nullptr) return true;
    }
    return false;
}

GameFonts::Source GameFonts::source_of(char32_t c, const TextLook& look, bool other_text) const {
    Source source;
    if (other_text && is_text(c) && !always_drawn(c)) return source;
    const Font& font = font_of(look);
    const bool small = look.font == FontId::Small;
    source.cell = glyph_of(font, c);
    if (source.cell != nullptr) source.advance = static_cast<float>(source.cell->w + font.spacing);
    // The small font has a picture of its own in the place of the ampersand.
    if ((!options_.smooth_text && !always_drawn(c)) || (small && c == U'&')) return source;
    source.letter = letters_.letter(c, small);
    if (source.letter == nullptr) return source;
    if (small) source.squeeze_y = 12.f / 31.f;
    if (source.cell == nullptr) {
        if (small) source.squeeze_x = 0.37f;
        source.advance = source.letter->width * source.squeeze_x + static_cast<float>(font.spacing);
    } else if (small) {
        source.squeeze_x = static_cast<float>(source.cell->w - 1) / source.letter->width;
    }
    return source;
}

int GameFonts::advance_of(char32_t c, const TextLook& look, bool other_text) const {
    if (c == U' ' || c == kNoBreakSpace) return font_of(look).space * look.scale >> 12;
    const Source source = source_of(c, look, other_text);
    if (source.cell != nullptr || source.letter != nullptr)
        return static_cast<int>(source.advance * static_cast<float>(look.scale) / 4096.f + 1e-3f);
    if (c <= U' ' || other_ == nullptr) return 0;
    const float size = static_cast<float>(line_height(look)) * kOtherSize;
    return static_cast<int>(other_->glyph(c, size, pixel_scale_).advance * kOtherWidth + 0.5f);
}

int GameFonts::width(std::string_view text, const TextLook& look) const {
    const bool other_text = needs_other_font(text, look);
    const std::string joined = other_text ? sh::text::visual_order(text) : std::string();
    const std::string_view utf8 = other_text ? joined : text;
    int width = 0;
    for (std::size_t at = 0; at < utf8.size();) width += advance_of(sh::text::next_char(utf8, at), look, other_text);
    return width;
}

void GameFonts::draw_centered(Scene& scene, int x, int y, std::string_view text, const TextLook& look) const {
    const int wide = width(text, look);
    if (wide <= look.widest) return draw(scene, x - wide / 2, y, text, look);
    TextLook smaller = look;
    smaller.scale = look.scale * look.widest / wide;
    y += (line_height(look) - line_height(smaller)) / 2;
    draw(scene, x - width(text, smaller) / 2, y, text, smaller);
}

void GameFonts::draw(Scene& scene, int x, int y, std::string_view text, const TextLook& look) const {
    const Font& font = font_of(look);
    const bool other_text = needs_other_font(text, look);
    // Arabic goes from right to left, its letters joined.
    const std::string joined = other_text ? sh::text::visual_order(text) : std::string();
    const std::string_view utf8 = other_text ? joined : text;
    const Color color = look.color.value_or(font.color);
    // The letters of the game's pictures have a colour or half the light; an outline is white.
    const auto half = [](std::uint8_t v) { return static_cast<std::uint8_t>(v / 2); };
    const Color other_color = look.font == FontId::Large && !look.color ? Color{26, 110, 128}
                                                                        : Color{half(color.r), half(color.g), half(color.b)};
    const auto grey = static_cast<std::uint8_t>((color.r + color.g + color.b) / 3);
    const Texture picture = textures_.find(font.picture);
    ScreenStyle style;
    style.blend = look.translucent || look.opacity < 1.f ? look.blend : Blend::Opaque;
    style.anchor = look.anchor;
    style.opacity = look.opacity;
    style.order = look.order;
    ScreenStyle shadow = style;
    shadow.blend = Blend::Subtract;
    shadow.order = look.order + 1;
    // Joined letters would come apart.
    int jump = other_text && joined != text ? 0 : look.wobble * look.scale >> 12;

    for (std::size_t at = 0; at < utf8.size();) {
        const char32_t c = sh::text::next_char(utf8, at);
        const int advance = advance_of(c, look, other_text);
        if (c == U' ' || c == kNoBreakSpace) {
            x += advance;
            continue;
        }
        ScreenSprite sprite;
        sprite.color = color;
        int w = 0, h = 0;
        const Source source = source_of(c, look, other_text);
        // Texture coordinates of the scene are texels: a page of letters gets a size of its own.
        const auto use_page = [&](sh::gfx::TextureId page, int texels) {
            const auto size = static_cast<std::uint16_t>(texels);
            style.texture = shadow.texture = {.id = page, .width = size, .height = size, .holes = true};
        };
        style.texture = shadow.texture = {};
        if (source.letter != nullptr) {
            const float scale = static_cast<float>(look.scale) / 4096.f;
            const float sx = source.squeeze_x * scale, sy = source.squeeze_y * scale;
            const auto letter = letters_.picture(*source.letter, sx * kPixelAspect * pixel_scale_, sy * pixel_scale_);
            w = advance;
            h = line_height(look);
            sprite.color = other_color;
            use_page(letter.texture, LetterSheet::kPage);
            sprite.x = static_cast<float>(x) + letter.left * sx;
            sprite.y = static_cast<float>(y + jump) + letter.top * sy;
            sprite.width = letter.width * sx;
            sprite.height = letter.height * sy;
            sprite.texels = letter.texels;
        } else if (const Glyph* g = source.cell) {
            w = g->w * look.scale >> 12;
            h = g->h * look.scale >> 12;
            style.texture = shadow.texture = picture;
            // The console draws w - 1 pixels of w - 1 texels.
            sprite.x = static_cast<float>(x);
            sprite.y = static_cast<float>(y + jump);
            sprite.width = static_cast<float>(w - 1);
            sprite.height = static_cast<float>(h - 1);
            sprite.texels = {static_cast<float>(g->u), static_cast<float>(g->v), static_cast<float>(g->u + g->w - 1),
                             static_cast<float>(g->v + g->h - 1)};
        } else if (c > U' ' && other_) {
            const float line = static_cast<float>(line_height(look));
            const sh::text::Glyph o = other_->glyph(c, line * kOtherSize, pixel_scale_);
            w = advance;
            h = static_cast<int>(line);
            if (o.texture) {
                sprite.color = other_color;
                constexpr float kPage = 4096.f;
                use_page(o.texture, 4096);
                sprite.x = static_cast<float>(x) + o.x * kOtherWidth;
                sprite.y = static_cast<float>(y + jump) + line * kOtherRise + o.y;
                sprite.width = o.w * kOtherWidth;
                sprite.height = o.h;
                sprite.texels = {o.u0 * kPage, o.v0 * kPage, o.u1 * kPage, o.v1 * kPage};
            }
        }
        sprite.x += look.offset_x;
        sprite.y += look.offset_y;
        if (style.texture && sprite.width > 0.f) {
            const bool other = style.texture.id != picture.id;
            ScreenStyle front = style;
            ScreenStyle back = shadow;
            // Filtered, a letter of the console's picture gets the edges of its neighbours.
            front.smooth = back.smooth = other;
            // The alpha of an outline is coverage, not the console's bit for half-transparent texels.
            front.all_texels_blend = back.all_texels_blend = other;
            if (other && front.blend == Blend::Opaque) front.blend = Blend::Alpha;
            scene.screen_sprite(sprite, front);
            if (look.shadow) {
                ScreenSprite dark = sprite;
                dark.x -= static_cast<float>((w + 7) / 8);
                dark.y += static_cast<float>((h + 15) / 16);
                dark.color = {grey, grey, grey};
                scene.screen_sprite(dark, back);
            }
        }
        jump = -jump;
        x += advance;
    }
}

}  // namespace blasto::view
