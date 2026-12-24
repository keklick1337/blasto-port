#include "render/text/font.h"

#include "engine/log/sh_log.h"
#include "i18n/outline_font.h"
#include "i18n/text_prepare.h"
#include "i18n/unicode.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

extern "C" {
extern const std::uint8_t sh_font_ui[], sh_font_ui_end[], sh_font_mono[], sh_font_mono_end[];
extern const std::uint8_t sh_font_ar[], sh_font_ar_end[], sh_font_ja[], sh_font_ja_end[], sh_font_ko[], sh_font_ko_end[],
    sh_font_zh[], sh_font_zh_end[], sh_font_zh_hant[], sh_font_zh_hant_end[];
}

namespace sh::text {

namespace {

constexpr int kPageSize = 1024;
constexpr int kMaxPages = 8;
// Ascender and descender of common faces together are about 1.2 em: a line of `size` holds an em of size / 1.21, its
// letters standing on 0.79 of the height.
constexpr float kEmPerLine = 1.f / 1.21f;
constexpr float kBaseline = 0.79f;

char32_t other_case(char32_t c) {
    if (c >= U'a' && c <= U'z') return c - 32;
    if (c >= U'A' && c <= U'Z') return c + 32;
    return c;
}

}  // namespace

std::span<const std::uint8_t> builtin_ui_font() { return {sh_font_ui, sh_font_ui_end}; }
std::span<const std::uint8_t> builtin_mono_font() { return {sh_font_mono, sh_font_mono_end}; }

std::span<const LanguageFont> builtin_language_fonts() {
    static const LanguageFont fonts[] = {{"ar", {sh_font_ar, sh_font_ar_end}},
                                         {"ja", {sh_font_ja, sh_font_ja_end}},
                                         {"ko", {sh_font_ko, sh_font_ko_end}},
                                         {"zh", {sh_font_zh, sh_font_zh_end}},
                                         {"zh-Hant", {sh_font_zh_hant, sh_font_zh_hant_end}}};
    return fonts;
}

char32_t next_char(std::string_view text, std::size_t& at) {
    const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
    const unsigned char first = byte(at++);
    if (first < 0x80) return first;
    const int more = first >= 0xF0 && first < 0xF5 ? 3 : first >= 0xE0 ? 2 : first >= 0xC2 ? 1 : 0;
    if (more == 0 || first >= 0xF5 || at + static_cast<std::size_t>(more) > text.size()) return 0xFFFD;
    char32_t cp = first & (0x3Fu >> more);
    for (int i = 0; i < more; ++i) {
        const unsigned char c = byte(at + static_cast<std::size_t>(i));
        if ((c & 0xC0) != 0x80) return 0xFFFD;
        cp = cp << 6 | (c & 0x3Fu);
    }
    at += static_cast<std::size_t>(more);
    return cp;
}

namespace {

// Of a text that mixes scripts: right to left when it begins so, and also when a name in Latin letters stands before
// words that are mostly Arabic or Hebrew.
i18n::Direction direction_of(std::u32string_view text) {
    if (i18n::first_strong(text, i18n::Direction::Ltr) == i18n::Direction::Rtl) return i18n::Direction::Rtl;
    int right_to_left = 0, left_to_right = 0;
    for (const char32_t c : text) {
        const i18n::BidiClass kind = i18n::bidi_class(c);
        if (kind == i18n::BidiClass::R || kind == i18n::BidiClass::AL) ++right_to_left;
        else if (kind == i18n::BidiClass::L) ++left_to_right;
    }
    return right_to_left > left_to_right ? i18n::Direction::Rtl : i18n::Direction::Ltr;
}

}  // namespace

std::string visual_order(std::string_view text) {
    // Only scripts from Hebrew on need any of it.
    if (std::all_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) < 0xD6; }))
        return std::string(text);
    i18n::PrepareOptions options;
    options.dialect = i18n::TextDialect::Plain;
    options.base = direction_of(i18n::to_utf32(text));
    i18n::PreparedText prepared = i18n::prepare_text(text, options);
    return prepared.changed ? std::move(prepared.text) : std::string(text);
}

OutlineTextFont::OutlineTextFont(gfx::Textures& textures) : textures_(textures) {}
OutlineTextFont::~OutlineTextFont() {
    for (const Page& p : pages_) textures_.destroy(p.texture);
}

bool OutlineTextFont::add_face(std::vector<std::uint8_t> bytes, std::string language) {
    auto face = i18n::OutlineFont::from_bytes(std::move(bytes));
    if (!face) return false;
    faces_.push_back({std::move(face), std::move(language)});
    cache_.clear();
    return true;
}

void OutlineTextFont::prefer(std::string_view language) {
    if (preferred_ == language) return;
    preferred_ = language;
    cache_.clear();
}

bool OutlineTextFont::add_file(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return false;
    return add_face({std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()});
}

const i18n::OutlineFont* OutlineTextFont::face_for(char32_t cp) const {
    const Face* found = nullptr;
    for (const Face& f : faces_) {
        if (!f.font->has(cp)) continue;
        if (f.language.empty() || f.language == preferred_) return f.font.get();
        if (found == nullptr) found = &f;
    }
    return found != nullptr ? found->font.get() : nullptr;
}

const i18n::OutlineFont* OutlineTextFont::find_face(char32_t cp) {
    const i18n::OutlineFont* face = face_for(cp);
    if (face != nullptr || !finder_ || cp < U' ' || !missing_.insert(cp).second) return face;
    if (auto found = finder_(cp)) {
        faces_.push_back({std::move(found), "system"});  // after the program's own
        return faces_.back().font.get();
    }
    return nullptr;
}

bool OutlineTextFont::has(char32_t cp) const { return face_for(cp) != nullptr; }

bool OutlineTextFont::place(int w, int h, int& page, int& x, int& y) {
    if (w + 2 > kPageSize || h + 2 > kPageSize) return false;
    if (!pages_.empty()) {
        Page& p = pages_.back();
        if (p.x + w + 1 > kPageSize) {
            p.x = 1;
            p.y += p.row + 1;
            p.row = 0;
        }
        if (p.y + h + 1 <= kPageSize) {
            page = static_cast<int>(pages_.size()) - 1;
            x = p.x;
            y = p.y;
            p.x += w + 1;
            p.row = std::max(p.row, h);
            return true;
        }
    }
    if (static_cast<int>(pages_.size()) >= kMaxPages) {
        // Many sizes over a long run: start over. The old pages live on until the frame that names them is drawn.
        for (const Page& p : pages_) textures_.destroy(p.texture);
        pages_.clear();
        cache_.clear();
    }
    Page fresh;
    fresh.texture = textures_.create(kPageSize, kPageSize, {},
                                     {.wrap_u = gfx::Wrap::Clamp, .wrap_v = gfx::Wrap::Clamp, .mips = false,
                                      .filtering = gfx::Filtering::Bilinear, .name = "glyphs"});
    if (!fresh.texture) return false;
    pages_.push_back(fresh);
    return place(w, h, page, x, y);
}

Glyph OutlineTextFont::glyph(char32_t cp, float size, float pixel_scale) {
    const int px = std::clamp(static_cast<int>(std::lround(size * pixel_scale)), 4, 400);
    const float unit = size / static_cast<float>(px);
    const std::uint64_t key = static_cast<std::uint64_t>(cp) << 16 | static_cast<std::uint64_t>(px);
    auto it = cache_.find(key);
    if (it == cache_.end()) {
        Glyph g;
        const i18n::OutlineFont* face = find_face(cp);
        if (!face && cp != U'?') return glyph(U'?', size, pixel_scale);
        if (face) {
            const float scale = static_cast<float>(px) * kEmPerLine / static_cast<float>(face->units_per_em());
            const float baseline = std::round(static_cast<float>(px) * kBaseline);
            g.advance = static_cast<float>(face->advance(cp)) * scale;
            const i18n::OutlineFont::Box box = face->ink_box(cp);
            if (!box.empty) {
                const int left = static_cast<int>(std::floor(static_cast<float>(box.x0) * scale)) - 1;
                const int right = static_cast<int>(std::ceil(static_cast<float>(box.x1) * scale)) + 1;
                const int top = static_cast<int>(std::floor(-static_cast<float>(box.y1) * scale)) - 1;
                const int bottom = static_cast<int>(std::ceil(-static_cast<float>(box.y0) * scale)) + 1;
                const int w = right - left, h = bottom - top;
                int page = 0, x = 0, y = 0;
                if (place(w, h, page, x, y)) {
                    const std::size_t count = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
                    std::vector<std::uint8_t> cover(count);
                    face->draw(cp, scale, scale, static_cast<float>(-left), static_cast<float>(-top), cover.data(), w, h);
                    std::vector<std::uint8_t> rgba(count * 4, 255);
                    for (std::size_t i = 0; i < count; ++i) rgba[i * 4 + 3] = cover[i];
                    const Page& p = pages_[static_cast<std::size_t>(page)];
                    textures_.update(p.texture, x, y, w, h, rgba);
                    g.texture = p.texture;
                    constexpr float kTexel = 1.f / static_cast<float>(kPageSize);
                    g.u0 = static_cast<float>(x) * kTexel;
                    g.v0 = static_cast<float>(y) * kTexel;
                    g.u1 = static_cast<float>(x + w) * kTexel;
                    g.v1 = static_cast<float>(y + h) * kTexel;
                    g.x = static_cast<float>(left);
                    g.y = baseline + static_cast<float>(top);
                    g.w = static_cast<float>(w);
                    g.h = static_cast<float>(h);
                }
            }
        }
        it = cache_.emplace(key, g).first;
    }
    Glyph g = it->second;
    for (float* v : {&g.x, &g.y, &g.w, &g.h, &g.advance}) *v *= unit;
    return g;
}

void SheetFont::add(char32_t cp, gfx::TextureId sheet, float x, float y, float w, float h, float advance, float offset_x,
                    float offset_y) {
    cells_[cp] = {sheet, x, y, w, h, advance, offset_x, offset_y};
}

const SheetFont::Cell* SheetFont::find(char32_t cp) const {
    auto it = cells_.find(cp);
    if (it == cells_.end() && fold_case_) it = cells_.find(other_case(cp));
    return it == cells_.end() ? nullptr : &it->second;
}

bool SheetFont::has(char32_t cp) const { return cp == U' ' || find(cp) || (fallback_ && fallback_->has(cp)); }

Glyph SheetFont::glyph(char32_t cp, float size, float pixel_scale) {
    const float scale = size / cell_height_;
    const Cell* c = find(cp);
    if (!c && cp == U' ') {
        Glyph g;
        g.advance = (space_ > 0.f ? space_ : cell_height_ * 0.4f) * scale;
        return g;
    }
    if (!c) {
        if (fallback_ && fallback_->has(cp)) return fallback_->glyph(cp, size, pixel_scale);
        if (cp == U'?') return {};
        return glyph(U'?', size, pixel_scale);
    }
    Glyph g;
    const float tw = static_cast<float>(std::max(1, textures_.width(c->sheet)));
    const float th = static_cast<float>(std::max(1, textures_.height(c->sheet)));
    g.texture = c->sheet;
    g.u0 = c->x / tw, g.v0 = c->y / th, g.u1 = (c->x + c->w) / tw, g.v1 = (c->y + c->h) / th;
    g.x = c->offset_x * scale, g.y = c->offset_y * scale, g.w = c->w * scale, g.h = c->h * scale;
    g.advance = c->advance * scale;
    g.colored = true;
    return g;
}

}  // namespace sh::text
