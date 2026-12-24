#include "view/weapons/weapons_view.h"

#include "game/weapons/weapons.h"
#include "game/world.h"
#include "render/frame/renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace blasto::view {

namespace {

constexpr float kSlotUnits = 8.f;  // of the original's ordering table
constexpr float kTau = 2.f * std::numbers::pi_v<float>;

// "&" is the trade mark sign of the game's font.
constexpr std::array<std::string_view, 9> kWeaponNames = {
    "",
    "",
    "ATOMDICER& Rapid-fire plasmatik",
    "KRISPI 500& Flamespitter",
    "LOKENBURN& Heatseek 360",
    "XENOMATIK& Instant alien generator",
    "CHILCO 350& Ice-Blaster",
    "NUKE-O-MATIK& Atomscatter 9000",
    "FISSION& One Shot Mega-blast",
};
constexpr std::string_view kLaserName = "BLASTOMATIK& Death Merchant 220 (Deluxe)";
constexpr std::string_view kPistolName = "00 tetrawatt charge-up";  // after the level

Vec3 to_float(const Vec3i& v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }
Color to_color(Rgb c) { return {c.r, c.g, c.b}; }
Color scaled(Color c, float factor) {
    const auto part = [factor](std::uint8_t value) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<float>(value) * factor, 0.f, 255.f));
    };
    return {part(c.r), part(c.g), part(c.b)};
}
// Of a ring: below 0x100 a grey, else red in the highest byte.
Color ring_color(u32 word) {
    if (word < 0x100)
        return {static_cast<std::uint8_t>(word), static_cast<std::uint8_t>(word), static_cast<std::uint8_t>(word)};
    return {static_cast<std::uint8_t>(word >> 24), static_cast<std::uint8_t>(word >> 16),
            static_cast<std::uint8_t>(word >> 8)};
}

float between(s32 before, s32 now, float alpha) {
    return lerp(static_cast<float>(before), static_cast<float>(now), alpha);
}

// The entry of the tick before that the same script drew, counted from its first.
template <class T>
const T& previous(const std::vector<T>& before, const std::vector<T>& now, std::size_t index) {
    const s32 source = now[index].source;
    auto skip = std::count_if(now.begin(), now.begin() + static_cast<std::ptrdiff_t>(index),
                              [source](const T& other) { return other.source == source; });
    for (const T& candidate : before) {
        if (candidate.source == source && skip-- == 0) return candidate;
    }
    return now[index];
}

}  // namespace

WeaponsView::WeaponsView(const ViewServices& services, const ActorDrawList& actors, Translate translate)
    : renderer_(services.renderer),
      options_(services.options),
      actors_(actors),
      fonts_(services.textures, &services.renderer.ui_font(), services.options),
      translate_(std::move(translate)) {}

void WeaponsView::reset() {
    fresh_ = true;
    before_ = now_ = {};
    markers_.clear();
}

void WeaponsView::tick(const World& world) {
    std::swap(before_, now_);
    now_ = world.system<Weapons>().pictures();
    if (fresh_) before_ = now_;
    fresh_ = false;
    markers_.clear();
    for (const LockMarker& marker : now_.markers) {
        const Actor* target = world.actor(marker.target);
        if (marker.slot != slot_ || target == nullptr) continue;
        // At three quarters of its height, unless its place is its middle.
        const int height = target->bottom_offset == 0 ? (target->height >> 1) + (target->height >> 2) : 0;
        markers_.push_back({marker.target, static_cast<float>(-height)});
    }
}

void WeaponsView::draw(const World& /*world*/, Scene& scene) {
    if (fresh_) return;
    const float alpha = scene.alpha();
    for (const BoltPicture& bolt : now_.bolts) {
        const auto old = std::find_if(before_.bolts.begin(), before_.bolts.end(),
                                      [&bolt](const BoltPicture& other) { return other.shot == bolt.shot; });
        const Vec3 now = to_float(bolt.pos);
        draw_bolt(scene, bolt, old != before_.bolts.end() ? lerp(to_float(old->pos), now, alpha) : now);
    }
    for (const Marker& marker : markers_) draw_marker(scene, marker);
    for (std::size_t i = 0; i < now_.rings.size(); ++i) {
        draw_ring(scene, previous(before_.rings, now_.rings, i), now_.rings[i]);
    }
    for (std::size_t i = 0; i < now_.discs.size(); ++i) {
        draw_disc(scene, previous(before_.discs, now_.discs, i), now_.discs[i]);
    }
    if (!options_.hide_hud) draw_texts(scene);
}

// A bright arrow within a wider one that fades out behind, and a tail of the way it came. They lie flat, across the
// axis of the world the shot flies along.  // [8008FB78]
void WeaponsView::draw_bolt(Scene& scene, const BoltPicture& bolt, Vec3 pos) const {
    const Vec3 step = to_float(bolt.step);
    const Vec3 side = std::abs(bolt.step.z) < std::abs(bolt.step.x) ? Vec3{0.f, 0.f, 1.f} : Vec3{1.f, 0.f, 0.f};
    const float length = static_cast<float>(bolt.length);
    const Vec3 end = pos - step * length;
    const Color color = to_color(bolt.color), black{0, 0, 0};
    Style style;
    style.blend = Blend::Add;
    style.bias = kEffectsBeforeWorld;
    const auto arrow = [&](float half_width, Color head, Color tail) {
        scene.triangle({WorldVertex{pos, 0.f, 0.f, head}, WorldVertex{end + side * half_width, 0.f, 0.f, tail},
                        WorldVertex{end - side * half_width, 0.f, 0.f, tail}},
                       style);
    };
    arrow(length * 13.f, scaled(color, 0.5f), black);
    arrow(15.f, color, color);

    constexpr float kHalfWidth = 30.f, kFade = 409.f / 4096.f;  // a tenth per segment
    style.bias = kEffectsBeforeWorld + 120.f;
    for (int i = 0; i < bolt.tail; ++i) {
        const Vec3 near = end - step * static_cast<float>(i), far = near - step;
        const Color bright = scaled(color, static_cast<float>(bolt.tail - i) * kFade);
        const Color dark = scaled(color, static_cast<float>(bolt.tail - i - 1) * kFade);
        scene.quad({WorldVertex{near + side * kHalfWidth, 0.f, 0.f, bright},
                    WorldVertex{near - side * kHalfWidth, 0.f, 0.f, bright},
                    WorldVertex{far + side * kHalfWidth, 0.f, 0.f, dark},
                    WorldVertex{far - side * kHalfWidth, 0.f, 0.f, dark}},
                   style);
    }
}

// A diamond that is dark in the middle, with an arrow at each corner that points inwards. Its size does not depend on
// the distance.  // [8008CDB0]
void WeaponsView::draw_marker(Scene& scene, const Marker& marker) const {
    const DrawnActor* target = actors_.find(marker.target);
    if (target == nullptr) return;
    const Transform place = blasto::lerp(target->anchor_before, target->anchor_now, scene.alpha());
    const auto middle =
        scene.project({place.translation[0], place.translation[1] + marker.offset_y, place.translation[2]});
    if (!middle) return;
    Style style;
    style.blend = Blend::Add;
    style.bias = middle->depth * 0.5f;  // the original sorts it at half its distance
    const auto corner = [&middle](float x, float y, Color color) {
        return ScreenVertex{{middle->x + x, middle->y + y, middle->depth}, 0.f, 0.f, color};
    };
    constexpr float kWidth = 22.f, kHeight = 11.f;
    constexpr std::array<std::array<float, 2>, 4> kCorners{{{-1.f, 0.f}, {0.f, 1.f}, {1.f, 0.f}, {0.f, -1.f}}};
    const Color grey{80, 80, 80}, black{0, 0, 0}, blue{50, 50, 200};
    for (std::size_t i = 0; i < 4; ++i) {
        const auto [x, y] = kCorners[i];
        const auto [next_x, next_y] = kCorners[(i + 1) % 4];
        const std::array<ScreenVertex, 3> part{corner(0.f, 0.f, black), corner(x * kWidth, y * kHeight, grey),
                                               corner(next_x * kWidth, next_y * kHeight, grey)};
        scene.projected_triangles(part, style);
    }
    style.bias += kSlotUnits;
    for (const auto& [x, y] : kCorners) {
        std::array<ScreenVertex, 3> arrow;
        if (x != 0.f) {
            const float tip = x * (kWidth - 4.f);
            arrow = {corner(tip + x * 8.f, 3.f, blue), corner(tip + x * 8.f, -3.f, blue),
                     corner(tip - x * 6.f, 0.f, blue)};
        } else {
            const float tip = y * (kHeight - 2.f);
            arrow = {corner(-6.f, tip + y * 4.f, blue), corner(6.f, tip + y * 4.f, blue),
                     corner(0.f, tip - y * 4.f, blue)};
        }
        scene.projected_triangles(arrow, style);
    }
}

// A disc of 16 triangles and a band round it, both with a gradient; or, with a pulse, lit in waves along the circle.
// [80094F70]
void WeaponsView::draw_ring(Scene& scene, const RingPicture& before, const RingPicture& now) const {
    constexpr int kSegments = 16;
    const float alpha = scene.alpha();
    const Vec3 center = lerp(to_float(before.pos), to_float(now.pos), alpha);
    const float radius = between(before.radius, now.radius, alpha);
    const float outer_radius = radius * (1.f + between(before.spread, now.spread, alpha) * 40.f / 4096.f);
    const float height = between(before.height, now.height, alpha);
    const Color inner = ring_color(now.inner_color), outer = ring_color(now.outer_color), black{0, 0, 0};
    // The original compares the number with its sign: from red 128 on the centre stays dark.
    const bool bright_center = static_cast<s32>(now.inner_color) >= 0x100 && (now.inner_color & 1) != 0;

    struct Corner {
        Vec3 inner, outer;
        float wave = 0.f;  // 0 .. 128
    };
    std::array<Corner, kSegments + 1> corners;
    int phase = 0;
    for (int i = 0; i <= kSegments; ++i) {
        Corner& corner = corners[static_cast<std::size_t>(i)];
        const float angle = static_cast<float>(i + 1) * kTau / kSegments;
        const float x = std::cos(angle), z = std::sin(angle);
        const float jump = now.jagged ? static_cast<float>(now.jitter[static_cast<std::size_t>(i)]) : 0.f;
        corner.inner = center + Vec3{x * radius, -jump, z * radius};
        corner.outer = center + Vec3{x * outer_radius, height, z * outer_radius};
        if (i == 0) continue;
        phase += now.pulse * 2;
        if (phase > 0x100) phase -= 0x100;
        corner.wave = static_cast<float>(phase <= 0x80 ? phase : 0x100 - phase);
    }
    const Vec3 middle = center - Vec3{0.f, height, 0.f};
    Style style;
    style.blend = Blend::Add;
    for (std::size_t i = 1; i <= kSegments; ++i) {
        const Corner &a = corners[i - 1], &b = corners[i];
        // The original sorts it at half its distance.
        style.bias = std::max(scene.depth(b.inner), 0.f) * 0.5f + static_cast<float>(now.depth_offset) * kSlotUnits;
        if (now.inner_color != 0) {
            Color rim_a = bright_center ? black : inner, rim_b = rim_a;
            if (now.pulse != 0)
                rim_a = scaled(inner, a.wave * 40.f / 4096.f), rim_b = scaled(inner, b.wave * 40.f / 4096.f);
            const Color core = now.pulse == 0 && bright_center ? inner : black;
            scene.triangle({WorldVertex{a.inner, 0.f, 0.f, rim_a}, WorldVertex{b.inner, 0.f, 0.f, rim_b},
                            WorldVertex{middle, 0.f, 0.f, core}},
                           style);
        }
        if (now.outer_color != 0) {
            Color rim_a = outer, rim_b = outer;
            if (now.pulse != 0) {
                rim_a = scaled(outer, (128.f - a.wave) * 40.f / 4096.f);
                rim_b = scaled(outer, (128.f - b.wave) * 40.f / 4096.f);
            }
            scene.quad({WorldVertex{a.inner, 0.f, 0.f, rim_a}, WorldVertex{b.inner, 0.f, 0.f, rim_b},
                        WorldVertex{a.outer, 0.f, 0.f, black}, WorldVertex{b.outer, 0.f, 0.f, black}},
                       style);
        }
    }
}

// [80094714] Its size is in pixels of the canvas, whatever the distance.
void WeaponsView::draw_disc(Scene& scene, const GlowDisc& before, const GlowDisc& now) const {
    const float alpha = scene.alpha();
    const auto middle = scene.project(lerp(to_float(before.pos), to_float(now.pos), alpha));
    if (!middle) return;
    const float radius = between(before.radius, now.radius, alpha);
    const Color core = now.blue ? Color{0, 0, 240} : Color{240, 170, 0}, black{0, 0, 0};
    Style style;
    style.blend = Blend::Add;
    style.bias = middle->depth * 0.5f;
    const auto rim = [&](int i) {
        const float angle = static_cast<float>(i) * kTau / 8.f;
        return ScreenVertex{
            {middle->x + std::sin(angle) * radius, middle->y + std::cos(angle) * radius * 0.5f, middle->depth},
            0.f,
            0.f,
            black};
    };
    for (int i = 0; i < 8; ++i) {
        const std::array<ScreenVertex, 3> part{ScreenVertex{*middle, 0.f, 0.f, core}, rim(i), rim(i + 1)};
        scene.projected_triangles(part, style);
    }
}

void WeaponsView::draw_texts(Scene& scene) {
    constexpr int kMiddle = 256, kAmmoY = 15;
    fonts_.set_pixel_scale(static_cast<float>(renderer_.picture().h) / kCanvasH);
    TextLook look{.scale = 0x1400, .order = 1, .translucent = true, .blend = Blend::Add};
    for (const AmmoNumber& number : now_.ammo) {
        if (number.slot != slot_) continue;
        look.color = to_color(number.color);
        fonts_.draw_centered(scene, kMiddle, kAmmoY, std::to_string(number.ammo), look);
    }
    for (const WeaponBanner& banner : now_.banners) {
        if (banner.slot != slot_) continue;
        look.color = to_color(banner.color);
        const auto old = std::find_if(before_.banners.begin(), before_.banners.end(), [&banner](const WeaponBanner& b) {
            return b.slot == banner.slot && b.kind == banner.kind && b.value == banner.value;
        });
        look.offset_y = old != before_.banners.end() ? on_the_way(old->y, banner.y, scene.alpha()) : 0.f;
        std::string text;
        switch (banner.kind) {
            case WeaponBanner::Kind::Weapon:
                if (banner.value >= 0 && banner.value < static_cast<s32>(kWeaponNames.size())) {
                    text = tr(kWeaponNames[static_cast<std::size_t>(banner.value)]);
                }
                break;
            case WeaponBanner::Kind::PistolLevel:
                text = std::to_string(banner.value) + tr(kPistolName);
                break;
            case WeaponBanner::Kind::LaserUpgrade:
                text = tr(kLaserName);
                break;
        }
        fonts_.draw_centered(scene, kMiddle, banner.y, text, look);
    }
}

}  // namespace blasto::view
