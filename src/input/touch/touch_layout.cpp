#include "input/touch/touch_layout.h"

#include "formats/common/real_number.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace sh::input::touch {
namespace {

constexpr float kNarrowest = 1.9f;  // width by height for which the table's sizes are made

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n'))
        s.remove_suffix(1);
    return s;
}

// The part before `end`, which is taken off the text.
std::string_view cut(std::string_view& text, char end) {
    const std::size_t at = text.find(end);
    const std::string_view part = trim(text.substr(0, at));
    text = at == std::string_view::npos ? std::string_view() : text.substr(at + 1);
    return part;
}

// At most three decimals, without a zero before them: ".14", "1", "0".
std::string short_number(float v) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%.3f", static_cast<double>(v));
    std::string text = buffer;
    text.erase(text.find_last_not_of('0') + 1);
    if (text.back() == '.') text.pop_back();
    if (text.size() > 1 && text.starts_with("0.")) text.erase(0, 1);
    return text;
}

}  // namespace

void Layout::reset() {
    places_.clear();
    for (const ControlInfo& info : table_) places_.push_back(info.place);
}

void Layout::move(std::size_t control, Place place) {
    const float usual = table_[control].place.size;
    places_[control] = {std::clamp(place.x, 0.f, 1.f), std::clamp(place.y, 0.f, 1.f),
                        std::clamp(place.size, usual * kMinSizeFactor, usual * kMaxSizeFactor)};
}

std::string Layout::text() const {
    std::string out;
    for (std::size_t i = 0; i < places_.size(); ++i) {
        const Place& p = places_[i];
        if (p == table_[i].place) continue;
        if (!out.empty()) out += ';';
        out += std::string(table_[i].name) + ':' + short_number(p.x) + ',' + short_number(p.y) + ',' +
               short_number(p.size);
    }
    return out;
}

bool Layout::read(std::string_view text) {
    reset();
    bool good = true;
    while (!trim(text).empty()) {
        std::string_view entry = cut(text, ';');
        if (entry.empty()) continue;
        const std::string_view name = cut(entry, ':');
        const auto info =
            std::find_if(table_.begin(), table_.end(), [&](const ControlInfo& c) { return c.name == name; });
        std::array<float, 3> values{};
        bool whole = info != table_.end();
        for (float& value : values) {
            whole = parse_real(cut(entry, ','), value) && std::isfinite(value) && whole;
        }
        if (whole && entry.empty())
            move(static_cast<std::size_t>(info - table_.begin()), {values[0], values[1], values[2]});
        else
            good = false;
    }
    return good;
}

std::optional<std::size_t> Layout::hit(const Area& area, float scale, std::uint32_t visible, Point at,
                                       float slop) const {
    std::optional<std::size_t> best;
    float nearest = slop;
    for (std::size_t i = 0; i < places_.size(); ++i) {
        if (table_[i].zone || (visible >> i & 1) == 0) continue;
        const Circle c = circle_of(places_[i], area, scale);
        const float outside = std::hypot(at.x - c.x, at.y - c.y) - c.r;
        if (outside > nearest) continue;
        nearest = outside;
        best = i;
    }
    return best;
}

Circle circle_of(const Place& place, const Area& area, float scale) {
    return {area.x + place.x * area.w, area.y + place.y * area.h,
            0.5f * place.size * std::min(area.h, area.w / kNarrowest) * scale};
}

}  // namespace sh::input::touch
