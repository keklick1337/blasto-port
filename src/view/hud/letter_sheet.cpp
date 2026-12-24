#include "view/hud/letter_sheet.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace blasto::view {

namespace {

constexpr float kLine = 31.f;   // height of a letter's cell
constexpr float kEdge = 0.9f;   // of the black line around a letter
constexpr float kMargin = 2.f;  // around the cell, for that line and for slanted feet
constexpr float kBelow = 8.f;   // under it, for the tail of a comma
constexpr std::size_t kMaxPages = 4;
constexpr char32_t kOnSmallE = 0x200000;  // added to a letter with a mark: its E is kSmallE

void add(LetterShape& to, const LetterShape& from, float scale_x, float move_x, float scale_y, float move_y) {
    for (const auto& contour : from.contours) {
        auto& out = to.contours.emplace_back();
        for (const ShapePoint p : contour) out.push_back({p.x * scale_x + move_x, p.y * scale_y + move_y});
    }
}

}  // namespace

const DrawnLetter* LetterSheet::letter(char32_t c, bool small) {
    if (small) c = c == U'#' ? U'△' : c == U'$' ? U'□' : c == U'\\' ? U'○' : c;
    if (c == U'+') c = U'?';  // the texts of the disc write it so
    // The wide forms are the signs themselves.
    if (c > U'\uFF00' && c <= U'\uFF5E') c -= 0xFEE0;
    c = to_capital(c);
    if (small) {
        const char32_t base = marked_letter(c).base;
        if (c == U'E' || c == U'Е')
            c = kSmallE;
        else if (base == U'E' || base == U'Е')
            c += kOnSmallE;
        else if (c == U',')
            c = kSmallComma;
    }
    auto it = letters_.find(c);
    if (it == letters_.end()) it = letters_.emplace(c, make(c)).first;
    return it->second ? &*it->second : nullptr;
}

std::optional<DrawnLetter> LetterSheet::make(char32_t c) {
    if (const DrawnLetter* drawn = drawn_letter(c)) return *drawn;
    const bool small_e = c >= kOnSmallE;
    if (const Marked marked = marked_letter(small_e ? c - kOnSmallE : c); marked.base != 0) {
        const auto base = make(small_e ? kSmallE : marked.base);
        const DrawnLetter* mark = drawn_letter(marked.mark);
        if (!base || mark == nullptr) return std::nullopt;
        DrawnLetter both{.width = base->width};
        const bool under = marked.mark >= U'\u0326' && marked.mark <= U'\u0328';
        // A narrow letter such as I makes room for its mark.
        const float wider = std::max(0.f, (marked.mark == U'\u0307' ? 8.f : 17.f) - base->width);
        both.width += wider;
        const float low = under ? 0.f : 7.f;
        add(both.shape, base->shape, 1.f, wider / 2.f, (kLine - low) / kLine, low);
        // The ogonek hangs on the right foot, the others are in the middle.
        const float left = marked.mark == U'\u0328' ? both.width - 22.f : (both.width - mark->width) / 2.f;
        add(both.shape, mark->shape, 1.f, left, 1.f, 0.f);
        return both;
    }
    if (c == U'¿' || c == U'¡') {
        auto letter = traced(c == U'¿' ? U'?' : U'!');
        if (!letter) return std::nullopt;
        LetterShape shape;
        add(shape, letter->shape, -1.f, letter->width - 1.f, -1.f, kLine);
        letter->shape = std::move(shape);
        return letter;
    }
    if (c == U'„') {
        auto letter = traced(U'"');
        if (!letter) return std::nullopt;
        LetterShape shape;
        add(shape, letter->shape, 1.f, 0.f, 1.f, 20.f);
        letter->shape = std::move(shape);
        return letter;
    }
    const Twin twin = twin_of(c);
    auto letter = traced(twin.c != 0 ? twin.c : c);
    if (letter && twin.mirrored) {
        LetterShape shape;
        add(shape, letter->shape, -1.f, letter->width - 1.f, 1.f, 0.f);
        letter->shape = std::move(shape);
    }
    return letter;
}

std::optional<DrawnLetter> LetterSheet::traced(char32_t c) {
    if (c == U'?') c = U'+';  // the texts of the disc write it so
    const FontCell* cell = large_font_cell(c);
    if (cell == nullptr) return std::nullopt;
    if (!font_read_) {
        font_read_ = true;
        font_ = textures_.pixels("LEVEL1/TIM/BFNTLGSM");
        // A mod's picture of another size is drawn as it is.
        if (font_ && (font_->width != 256 || font_->height != 256)) font_.reset();
    }
    if (!font_) return std::nullopt;
    // The letters have a bright inside and a black edge of half-transparent texels.
    const auto inside = [&](int x, int y) {
        const std::uint8_t* p =
            &font_->rgba[static_cast<std::size_t>(((y + cell->v) * font_->width + x + cell->u) * 4)];
        return p[3] != 0 && std::max({p[0], p[1], p[2]}) > 150;
    };
    DrawnLetter letter{.shape = trace_shape(cell->w, cell->h, inside), .width = static_cast<float>(cell->w)};
    if (letter.shape.empty()) return std::nullopt;
    return letter;
}

LetterSheet::Picture LetterSheet::picture(const DrawnLetter& letter, float scale_x, float scale_y) {
    const float units_x = letter.width + 2.f * kMargin, units_y = kLine + kMargin + kBelow;
    // A letter that grows on the screen need not be filled again for each step of a large size.
    const auto size = [](float pixels) {
        const int whole = std::max(1, static_cast<int>(std::ceil(pixels)));
        return std::min(whole <= 64 ? whole : (whole + 7) / 8 * 8, kPage - 2);
    };
    const int w = size(units_x * scale_x), h = size(units_y * scale_y);
    const auto found = pictures_.find({&letter, w, h});
    if (found != pictures_.end()) return found->second;

    const auto fits = [&](const Page& page) {
        return page.y + h + 1 <= kPage && (page.x + w + 1 <= kPage || page.y + page.row + 1 + h + 1 <= kPage);
    };
    if (pages_.empty() || !fits(pages_.back())) {
        if (pages_.size() == kMaxPages) forget_pictures();
        pages_.push_back({textures_.textures().create(kPage, kPage, {},
                                                      {.wrap_u = sh::gfx::Wrap::Clamp,
                                                       .wrap_v = sh::gfx::Wrap::Clamp,
                                                       .mips = false,
                                                       .filtering = sh::gfx::Filtering::Bilinear,
                                                       .name = "letters"})});
    }
    Page* page = &pages_.back();
    if (page->x + w + 1 > kPage) {
        page->x = 1;
        page->y += page->row + 1;
        page->row = 0;
    }
    const float sx = static_cast<float>(w) / units_x, sy = static_cast<float>(h) / units_y;
    const auto body = fill_shape(letter.shape, -kMargin, -kMargin, sx, sy, w, h);
    const auto whole = fill_shape(letter.shape, -kMargin, -kMargin, sx, sy, w, h, kEdge);
    std::vector<std::uint8_t> rgba(body.size() * 4);
    for (std::size_t i = 0; i < body.size(); ++i) {
        const std::uint8_t alpha = std::max(body[i], whole[i]);
        const auto light = static_cast<std::uint8_t>(alpha == 0 ? 0 : body[i] * 255 / alpha);
        rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = light;
        rgba[i * 4 + 3] = alpha;
    }
    textures_.textures().update(page->texture, page->x, page->y, w, h, rgba);
    Picture picture;
    picture.texture = page->texture;
    picture.texels = {static_cast<float>(page->x), static_cast<float>(page->y), static_cast<float>(page->x + w),
                      static_cast<float>(page->y + h)};
    picture.left = picture.top = -kMargin;
    picture.width = units_x;
    picture.height = units_y;
    page->x += w + 1;
    page->row = std::max(page->row, h);
    pictures_.emplace(Key{&letter, w, h}, picture);
    return picture;
}

void LetterSheet::forget_pictures() {
    for (const Page& page : pages_) textures_.textures().destroy(page.texture);
    pages_.clear();
    pictures_.clear();
}

}  // namespace blasto::view
