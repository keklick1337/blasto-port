#include "view/effects/effects_view.h"

#include "render/frame/renderer.h"
#include "game/world.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

namespace blasto::view {

namespace {

constexpr float kDepthUnits = 4.f;  // the original's effects count distance in fours
constexpr float kSlotUnits = 8.f;   // and its ordering table in eights
constexpr float kTau = 2.f * std::numbers::pi_v<float>;

Vec3 to_float(const Vec3i& v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }
Color to_color(Rgb c) { return {c.r, c.g, c.b}; }

std::uint8_t to_byte(float value) { return static_cast<std::uint8_t>(std::clamp(value + 0.5f, 0.f, 255.f)); }
Color mix(Rgb a, Rgb b, float t) {
    const auto channel = [&](u8 x, u8 y) { return to_byte(lerp(static_cast<float>(x), static_cast<float>(y), t)); };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
}
Color scaled(Color c, float factor) {
    return {to_byte(static_cast<float>(c.r) * factor), to_byte(static_cast<float>(c.g) * factor),
            to_byte(static_cast<float>(c.b) * factor)};
}

Vec3 transformed(const Transform& t, Vec3 v) {
    const auto& r = t.rotation;
    const auto row = [&](std::size_t i) { return r[i][0] * v.x + r[i][1] * v.y + r[i][2] * v.z + t.translation[i]; };
    return {row(0), row(1), row(2)};
}

// One picture out of a texture that holds several.
TexelRect cell(const Texture& texture, int columns, int rows, int column, int row) {
    const float width = static_cast<float>(texture.width) / static_cast<float>(std::max(columns, 1));
    const float height = static_cast<float>(texture.height) / static_cast<float>(std::max(rows, 1));
    const float u = width * static_cast<float>(column), v = height * static_cast<float>(row);
    return {u, v, u + width, v + height};
}
TexelRect flicker(const Texture& texture, s32 frame) { return cell(texture, 2, 2, frame & 1, (frame & 3) >> 1); }

// Offsets of the four corners from the middle.
using Corners = std::array<std::array<float, 2>, 4>;
Corners box(float left, float top, float right, float bottom) {
    return {{{left, top}, {right, top}, {left, bottom}, {right, bottom}}};
}
// A quad that stands on its corner when `angle` (a full turn is 256) is 0. Width and height are those of the diagonals:
// the pixels of the console are not square, so it is squeezed while it turns, as in the original.
// The original turns a quad over in the tick its angle is exactly 0 (its cosine of 0 does not fit a byte); this does
// not.
Corners turned(float angle, float width, float height) {
    const float s = std::cos(angle * kTau / 256.f), c = -std::sin(angle * kTau / 256.f);
    return {{{-s * width, -c * height}, {c * width, -s * height}, {-c * width, s * height}, {s * width, c * height}}};
}

// The console's GPU leaves out triangles more than 1023 pixels wide or 511 high. The glow of a lamp close by is larger;
// without this it would lie over the whole picture.
bool too_large_for_console(const Corners& corners, float enlarged) {
    const auto left_out = [&](std::size_t first) {
        const auto [x0, x1] = std::minmax({corners[first][0], corners[first + 1][0], corners[first + 2][0]});
        const auto [y0, y1] = std::minmax({corners[first][1], corners[first + 1][1], corners[first + 2][1]});
        return x1 - x0 >= 1024.f * enlarged || y1 - y0 >= 512.f * enlarged;
    };
    return left_out(0) && left_out(1);
}

void draw_corners(Scene& scene, const ScreenPoint& middle, const Corners& corners, const TexelRect& uv, Color color,
                  const Style& style) {
    if (too_large_for_console(corners, scene.camera().enlarged)) return;
    std::array<ScreenVertex, 4> quad;
    for (std::size_t i = 0; i < 4; ++i) {
        quad[i].at = {middle.x + corners[i][0], middle.y + corners[i][1], middle.depth};
        quad[i].u = (i & 1) != 0 ? uv.u1 : uv.u0;
        quad[i].v = (i & 2) != 0 ? uv.v1 : uv.v0;
        quad[i].color = color;
    }
    scene.projected_quad(quad, style);
}

void draw_world_quad(Scene& scene, const std::array<Vec3, 4>& corners, const TexelRect& uv, Color color,
                     const Style& style) {
    std::array<WorldVertex, 4> quad;
    for (std::size_t i = 0; i < 4; ++i) {
        quad[i] = {corners[i], (i & 1) != 0 ? uv.u1 : uv.u0, (i & 2) != 0 ? uv.v1 : uv.v0, color};
    }
    scene.quad(quad, style);
}

// The entry of the tick before that belongs to entry `index`: the same of its kind, counted from the first.
template <class T, class Same>
const T* previous(const std::vector<T>& before, const std::vector<T>& now, std::size_t index, Same same) {
    auto skip = std::count_if(now.begin(), now.begin() + static_cast<std::ptrdiff_t>(index),
                              [&](const T& other) { return same(other, now[index]); });
    for (const T& candidate : before) {
        if (same(candidate, now[index]) && skip-- == 0) return &candidate;
    }
    return nullptr;
}

}  // namespace

void EffectsView::reset() {
    fresh_ = true;
    before_ = now_ = {};
    leaving_.clear();
}

void EffectsView::tick(const World& world) {
    std::swap(before_, now_);
    const Effects& effects = world.system<Effects>();
    now_.emitters = effects.emitters();
    now_.billboards = effects.billboards();
    // The original stops drawing them at a distance from its camera, at once; here the soft distance hides them.
    for (blasto::Billboard& b : now_.billboards) {
        constexpr s32 kNotShown = kBillboardUsesCorners | kBillboardHidden | kBillboardWaitsForTexture |
                                  kBillboardEnding | kBillboardEnded;
        if (!options_.distance_fade || b.used == 0 || b.shown != 0 || b.owner || (b.flags & kNotShown) != 0) continue;
        b.shown = 1;
        b.shown_column = b.column;
        b.shown_row = b.row;
        b.shown_angle = b.angle;
        b.shown_color = b.color;
    }
    now_.sprites = effects.screen_sprites();
    now_.pictures = effects.pictures();
    now_.frame = world.game().frame;
    if (presence_ != nullptr) {
        for (std::size_t i = 0; i < now_.billboards.size() && !fresh_; ++i) {
            const blasto::Billboard &old = before_.billboards[i], &now = now_.billboards[i];
            const bool gone = old.used != 0 && old.shown != 0 && (now.used == 0 || now.serial != old.serial);
            if (gone && old.type != static_cast<u8>(BillboardType::Shadow) && presence_->leaving(old.owner) != nullptr)
                leaving_.push_back(old);
        }
        std::erase_if(leaving_, [this](const auto& b) { return presence_->leaving(b.owner) == nullptr; });
    }
    if (fresh_) before_ = now_;
    fresh_ = false;
}

void EffectsView::draw(const World&, Scene& scene) {
    if (fresh_) return;
    draw_emitters(scene);
    draw_billboards(scene);

    const EffectPictures& pictures = now_.pictures;
    const EffectPictures& earlier = before_.pictures;
    const float alpha = scene.alpha();
    for (std::size_t i = 0; i < pictures.flames.size(); ++i) {
        const JetFlame& flame = pictures.flames[i];
        const JetFlame* old = previous(earlier.flames, pictures.flames, i,
                                       [](const auto& a, const auto& b) { return a.actor == b.actor; });
        draw_flame(
            scene, flame,
            lerp(static_cast<float>(old != nullptr ? old->size : flame.size), static_cast<float>(flame.size), alpha));
    }
    for (std::size_t i = 0; i < pictures.steam_jets.size(); ++i) {
        const SteamJet& jet = pictures.steam_jets[i];
        const SteamJet* old = previous(earlier.steam_jets, pictures.steam_jets, i,
                                       [](const auto& a, const auto& b) { return a.actor == b.actor; });
        draw_steam_jet(scene, old != nullptr ? *old : jet, jet);
    }
    for (const EnergyRibbon& ribbon : pictures.ribbons) draw_ribbon(scene, ribbon);

    draw_sprites(scene);
    for (const ScreenTint& tint : pictures.tints) {
        if (is_mine(tint.slot)) scene.screen_fill(to_color(tint.color), tint.blend ? Blend::Add : Blend::Opaque, 8);
    }
    if (options_.hide_hud) return;
    for (std::size_t i = 0; i < pictures.lives.size(); ++i) {
        const LivesText& text = pictures.lives[i];
        constexpr int kX = 262;  // beside the face
        if (!is_mine(text.slot)) continue;
        const LivesText* old = previous(earlier.lives, pictures.lives, i, [](const auto& a, const auto& b) { return a.slot == b.slot; });
        TextLook look;
        if (old != nullptr) look.offset_y = on_the_way(old->y, text.y, alpha);
        fonts_.set_pixel_scale(static_cast<float>(renderer_.picture().h) / kCanvasH);
        fonts_.draw(scene, kX, text.y, "X " + std::to_string(text.lives), look);
    }
    for (std::size_t i = 0; i < pictures.meters.size(); ++i) {
        const MeterBar& bar = pictures.meters[i];
        if (!is_mine(bar.slot)) continue;
        const MeterBar* old = previous(earlier.meters, pictures.meters, i,
                                       [](const auto& a, const auto& b) { return a.slot == b.slot && a.kind == b.kind; });
        draw_meter(scene, bar, old != nullptr ? on_the_way(old->y, bar.y, alpha) : 0.f);
    }
    for (std::size_t i = 0; i < pictures.look_frames.size(); ++i) {
        const LookFrame& frame = pictures.look_frames[i];
        if (!is_mine(frame.slot)) continue;
        const LookFrame* old = previous(earlier.look_frames, pictures.look_frames, i,
                                        [](const auto& a, const auto& b) { return a.slot == b.slot; });
        draw_look_frame(scene, old != nullptr ? *old : frame, frame);
    }
}

std::optional<Transform> EffectsView::place_of(EntityRef actor, float alpha) const {
    const DrawnActor* drawn = actors_.find(actor);
    if (drawn == nullptr && presence_ != nullptr)
        if (const Presence::Extra* leaving = presence_->leaving(actor)) drawn = &leaving->body;
    if (drawn == nullptr) return std::nullopt;
    return blasto::lerp(drawn->anchor_before, drawn->anchor_now, alpha);
}

float EffectsView::share_of(EntityRef actor, float alpha) const {
    if (presence_ == nullptr || !actor) return 1.f;
    const Presence::Extra* leaving = presence_->leaving(actor);
    return (leaving != nullptr ? leaving->share : presence_->of(actor)).at(alpha);
}

// --- Particles -------------------------------------------------------------------------------------------------------

void EffectsView::draw_emitters(Scene& scene) {
    for (std::size_t i = 0; i < now_.emitters.size(); ++i) {
        const Emitter& now = now_.emitters[i];
        if (now.used == 0 || now.shown == 0) continue;
        const Emitter& before = before_.emitters[i];
        draw_emitter(scene, before.used != 0 && before.serial == now.serial ? before : now, now);
    }
}

void EffectsView::draw_emitter(Scene& scene, const Emitter& before, const Emitter& now) {
    const EmitterDef& def = *emitter_def(now.type);
    const float alpha = scene.alpha();
    const std::optional<ScreenPoint> origin = scene.project(lerp(to_float(before.pos), to_float(now.pos), alpha));
    if (!origin) return;
    const float scale = kProjection * scene.camera().enlarged / origin->depth;
    const bool sized_by_distance =
        (def.flags & kEmitterScalesWithDistance) != 0 || (now.flags & kEmitterSizeNotFixed) != 0;

    Style style;
    style.texture = textures_.find(def.texture);
    style.blend = (def.flags & kEmitterAdditive) != 0 || now.shown_additive != 0 ? Blend::Add : Blend::Opaque;
    style.bias = kEffectsBeforeWorld + 32.f * kDepthUnits;
    for (std::size_t i = 0; i < static_cast<std::size_t>(now.particle_count); ++i) {
        const Particle& particle = now.particles[i];
        if (particle.shown == 0) continue;
        const Particle& last = before.particles[i];
        const Particle& old = last.shown != 0 && last.shown_life == particle.shown_life ? last : particle;
        const auto between = [&](s16 from, s16 to) {
            return lerp(static_cast<float>(from), static_cast<float>(to), alpha);
        };
        ScreenPoint middle = *origin;
        middle.x += between(old.shown_x, particle.shown_x) * scale;
        middle.y += between(old.shown_y, particle.shown_y) * scale;
        float width = particle.width, height = particle.height;
        if (sized_by_distance) {
            width = width * scale + 2.f;
            height = height * scale + 2.f;
        }
        const TexelRect uv = cell(style.texture, def.texture_columns, def.texture_rows, particle.column, particle.row);
        const Color color = mix(old.shown_color, particle.shown_color, alpha);
        if ((def.flags & kEmitterSpins) == 0) {
            draw_corners(scene, middle, box(-width / 2.f, -height / 2.f, width / 2.f, height / 2.f), uv, color, style);
            continue;
        }
        const float step = static_cast<float>(static_cast<s16>(particle.shown_angle - old.shown_angle));
        // The other way round than the billboards.
        Corners corners = turned(128.f - static_cast<float>(old.shown_angle) - step * alpha, width, height);
        if ((def.flags & kEmitterTriangle) != 0) corners[3] = corners[2];
        draw_corners(scene, middle, corners, uv, color, style);
    }
}

// --- Billboards ------------------------------------------------------------------------------------------------------

void EffectsView::draw_billboards(Scene& scene) {
    for (std::size_t i = 0; i < now_.billboards.size(); ++i) {
        const blasto::Billboard& now = now_.billboards[i];
        if (now.used == 0 || now.shown == 0) continue;
        // The shadows are drawn with the actors, where the ground is known (view/shadows.h).
        if (now.type == static_cast<u8>(BillboardType::Shadow)) continue;
        const blasto::Billboard& before = before_.billboards[i];
        const bool same = before.used != 0 && before.serial == now.serial && before.shown != 0 &&
                          ((before.flags ^ now.flags) & kBillboardUsesCorners) == 0;
        draw_billboard(scene, same ? before : now, now);
    }
    for (const blasto::Billboard& b : leaving_) draw_billboard(scene, b, b);
}

void EffectsView::draw_billboard(Scene& scene, const blasto::Billboard& before, const blasto::Billboard& now) {
    const BillboardDef& def = *billboard_def(now.type);
    const float alpha = scene.alpha();
    Style style;
    style.texture = textures_.find(def.texture);
    style.blend = (def.flags & kBillboardShadow) != 0     ? Blend::Subtract
                  : (def.flags & kBillboardAdditive) != 0 ? Blend::Add
                                                          : Blend::Opaque;
    const float bias =
        lerp(static_cast<float>(before.depth_bias), static_cast<float>(now.depth_bias), alpha) * kDepthUnits;
    style.bias = kEffectsBeforeWorld + bias;
    style.far_fade = true;
    style.opacity = share_of(now.owner, alpha);
    if (style.opacity <= 0.f) return;
    const TexelRect uv = cell(style.texture, def.columns, def.rows, now.shown_column, now.shown_row);
    Color color = mix(before.shown_color, now.shown_color, alpha);

    // How near the original's drawing distance, 8000 units, it is: it fades to black over the last quarter.
    const auto visible = [&](float depth) {
        const float z = (depth - bias) / kDepthUnits;
        if (z <= 50.f) return false;
        // With the soft distance everything fades alike, where the place itself does (sh::mesh3d::FarFade).
        if (options_.distance_fade) return true;
        if (z >= 2000.f) return false;
        color = scaled(color, 1.f - std::max(z - 1488.f, 0.f) / 512.f);
        return true;
    };

    if ((now.flags & kBillboardUsesCorners) != 0) {
        std::array<Vec3, 4> corners;
        for (std::size_t i = 0; i < 4; ++i)
            corners[i] = lerp(to_float(before.corners[i]), to_float(now.corners[i]), alpha);
        if (visible(scene.depth(corners[0]))) draw_world_quad(scene, corners, uv, color, style);
        return;
    }

    Vec3 pos = lerp(to_float(before.pos), to_float(now.pos), alpha);
    if (now.owner) {
        const std::optional<Transform> place = place_of(now.owner, alpha);
        if (!place) return;
        pos = transformed(*place, pos);
    }
    const std::optional<ScreenPoint> middle = scene.project(pos);
    if (!middle || !visible(middle->depth)) return;
    if (now.shown == kShownBeside && (scene.canvas_left() >= 0.f || (middle->x >= 0.f && middle->x <= 512.f))) return;
    // Pulled towards the camera it grows, but stays in its place.
    const float scale = kProjection * scene.camera().enlarged / (middle->depth - bias);
    const float width = lerp(static_cast<float>(before.width), static_cast<float>(now.width), alpha) * scale + 1.f;
    const float height = lerp(static_cast<float>(before.height), static_cast<float>(now.height), alpha) * scale + 1.f;

    Corners corners;
    if ((def.flags & kBillboardHangsFromPos) != 0) {
        corners = box(-width, 0.f, width, height);
    } else if ((def.flags & kBillboardStandsOnPos) != 0) {
        corners = box(-width, -height, width, 0.f);
    } else if ((def.flags & kBillboardDiamond) != 0) {
        corners = {{{-width, 0.f}, {0.f, -height}, {0.f, height}, {width, 0.f}}};
    } else if ((def.flags & kBillboardSpins) != 0) {
        const float step = static_cast<float>(static_cast<s16>(now.shown_angle - before.shown_angle));
        corners = turned(static_cast<float>(before.shown_angle) + step * alpha, width, height);
    } else if ((def.flags & kBillboardTurnsWithView) != 0) {
        corners = turned(std::ldexp(middle->x, -def.spin), width, height);
    } else {
        corners = box(-width, -height, width, height);
    }
    draw_corners(scene, *middle, corners, uv, color, style);
}

// --- Flames, steam, ribbons ------------------------------------------------------------------------------------------

// [80093E64]
void EffectsView::draw_flame(Scene& scene, const JetFlame& flame, float size) {
    const std::optional<Transform> place = place_of(flame.actor, scene.alpha());
    if (!place) return;
    Style style;
    style.texture = textures_.find("JET");
    style.blend = Blend::Add;
    style.bias = kEffectsBeforeWorld + 40.f * kDepthUnits;
    style.opacity = share_of(flame.actor, scene.alpha());
    const TexelRect uv = flicker(style.texture, now_.frame);
    const float x = flame.offset.x, y = flame.offset.y, z = flame.offset.z;
    const float end = y + size * 10.f + 40.f, half = size * 3.f + 10.f;
    std::array<Vec3, 4> across{Vec3{x - half, y, z}, Vec3{x + half, y, z}, Vec3{x - half, end, z},
                               Vec3{x + half, end, z}};
    std::array<Vec3, 4> along{Vec3{x, y, z - half}, Vec3{x, y, z + half}, Vec3{x, end, z - half},
                              Vec3{x, end, z + half}};
    for (std::array<Vec3, 4>* corners : {&across, &along}) {
        for (Vec3& corner : *corners) corner = transformed(*place, corner);
        draw_world_quad(scene, *corners, uv, {}, style);
    }
}

// [80089ACC]
void EffectsView::draw_steam_jet(Scene& scene, const SteamJet& before, const SteamJet& now) {
    constexpr float kPiece = 800.f;
    const float alpha = scene.alpha();
    const Vec3 pos = lerp(to_float(before.pos), to_float(now.pos), alpha);
    const float top = lerp(static_cast<float>(before.top), static_cast<float>(now.top), alpha);
    const float end = lerp(static_cast<float>(before.end), static_cast<float>(now.end), alpha);
    const Vec3 right = scene.eye_right();
    const float length = std::max(std::hypot(right.x, right.z), 0.001f);
    const Vec3 side{right.x / length, 0.f, right.z / length};

    Style style;
    style.texture = textures_.find("STEAM1");
    style.blend = Blend::Add;
    style.bias = kEffectsBeforeWorld;
    float half = 100.f;  // grows from piece to piece on the way up
    s32 frame = now.frame;
    for (float bottom = end; bottom > top; bottom -= kPiece, half += 35.f, ++frame) {
        const float upper = std::max(bottom - kPiece, top);
        const Vec3 low{pos.x, bottom, pos.z}, high{pos.x, upper, pos.z};
        draw_world_quad(
            scene, {high - side * (half + 35.f), high + side * (half + 35.f), low - side * half, low + side * half},
            flicker(style.texture, frame), {}, style);
    }
}

// Five strands of triangles that twist round the line between two points of the screen.  // [80090C8C]
void EffectsView::draw_ribbon(Scene& scene, const EnergyRibbon& ribbon) {
    const float alpha = scene.alpha();
    const auto end_point = [&](EntityRef actor, float height) -> std::optional<ScreenPoint> {
        const std::optional<Transform> place = place_of(actor, alpha);
        if (!place) return std::nullopt;
        return scene.project({place->translation[0], place->translation[1] + height, place->translation[2]});
    };
    const std::optional<ScreenPoint> from = end_point(ribbon.from, 400.f);
    const std::optional<ScreenPoint> to = end_point(ribbon.to, -600.f);
    if (!from || !to) return;

    Style style;
    style.blend = Blend::Add;
    style.bias = kEffectsBeforeWorld;
    const float time = static_cast<float>(ribbon.time) - 1.f + alpha;
    const auto wave = [](float turns) { return std::sin(turns * kTau); };
    for (int strand = 5; strand > 0; --strand) {
        for (int i = 0; i < ribbon.length; ++i) {
            const float at = static_cast<float>(i) / 25.f;
            const float spread = static_cast<float>(i + 3) / 25.f;
            const float phase = static_cast<float>(strand) * 0.2f + static_cast<float>(i) / 8.f;
            const float x0 = 32.f * spread * wave(phase - (time + 1.f) / 8.f);
            const float x1 = 32.f * spread * wave(phase - (time - 1.f) / 8.f);
            const float y0 = 16.f * spread * wave(phase - (time + 1.f) / 8.f + 0.25f);
            const float y1 = 16.f * spread * wave(phase - (time - 1.f) / 8.f + 0.25f);
            ScreenPoint middle{lerp(from->x, to->x, at), lerp(from->y, to->y, at),
                               lerp(from->depth, to->depth, static_cast<float>(i + 4) / 25.f)};
            const auto corner = [&](float x, float y) { return ScreenPoint{middle.x + x, middle.y + y, middle.depth}; };
            const float light = static_cast<float>((((i - ribbon.time) & 0xF) + 2) * 12);
            const Color color{to_byte(light), to_byte(light / 4.f), to_byte(light / 2.f)};
            const std::array<ScreenVertex, 3> triangle{
                ScreenVertex{corner(x0, y0), 0.f, 0.f, color}, ScreenVertex{corner(x1, y1), 0.f, 0.f, color},
                ScreenVertex{corner(-x0 - x1, -y0 - y1), 0.f, 0.f, scaled(color, 0.5f)}};
            scene.projected_triangles(triangle, style);
        }
    }
}

// --- The screen ------------------------------------------------------------------------------------------------------

// [800884C8]
void EffectsView::draw_sprites(Scene& scene) {
    const float alpha = scene.alpha();
    for (const blasto::ScreenSprite& sprite : now_.sprites) {
        if ((sprite.flags & kSpriteHidden) != 0 || !is_mine(sprite.slot)) continue;
        constexpr int kLastScreenSlot = 16;
        if (options_.hide_hud && sprite.depth <= kLastScreenSlot) continue;
        const auto found = std::ranges::find(before_.sprites, sprite.handle, &blasto::ScreenSprite::handle);
        const blasto::ScreenSprite& old = found != before_.sprites.end() && found->width != 0 ? *found : sprite;
        const auto between = [&](s16 from, s16 to) {
            return lerp(static_cast<float>(from), static_cast<float>(to), alpha);
        };
        const Texture picture = textures_.find(sprite.texture);
        const Blend blend = (sprite.flags & kSpriteAverage) != 0      ? Blend::Average
                            : (sprite.flags & kSpriteAdd) != 0        ? Blend::Add
                            : (sprite.flags & kSpriteSubtract) != 0   ? Blend::Subtract
                            : (sprite.flags & kSpriteAddQuarter) != 0 ? Blend::AddQuarter
                                                                      : Blend::Opaque;
        const Color color = mix(old.color, sprite.color, alpha);
        const float x = between(old.x, sprite.x), y = between(old.y, sprite.y);
        const float width = between(old.width, sprite.width), height = between(old.height, sprite.height);
        Corners corners = box(0.f, 0.f, width, height);
        if ((sprite.flags & kSpriteTurned) != 0) {
            const float pivot_x = between(old.pivot_x, sprite.pivot_x), pivot_y = between(old.pivot_y, sprite.pivot_y);
            const float angle = lerp_angle(old.angle, sprite.angle, alpha) * kTau / 4096.f;
            const float s = std::sin(angle), c = std::cos(angle);
            for (auto& corner : corners) {
                const float dx = corner[0] - pivot_x, dy = corner[1] - pivot_y;
                corner = {pivot_x + 2.f * (c * dx - s * dy), pivot_y + s * dx + c * dy};
            }
        }
        const TexelRect uv = cell(picture, 1, 1, 0, 0);
        // Far behind means in the world: what stands before it covers it.
        if (sprite.depth > kLastScreenSlot) {
            Style style;
            style.texture = picture;
            style.blend = blend;
            draw_corners(scene, {x, y, static_cast<float>(sprite.depth) * kSlotUnits}, corners, uv, color, style);
            continue;
        }
        ScreenStyle style;
        style.texture = picture;
        style.blend = blend;
        style.order = sprite.depth;
        std::array<CanvasVertex, 4> quad;
        for (std::size_t i = 0; i < 4; ++i) {
            quad[i] = {x + corners[i][0], y + corners[i][1], (i & 1) != 0 ? uv.u1 : uv.u0, (i & 2) != 0 ? uv.v1 : uv.v0,
                       color};
        }
        scene.screen_quad(quad, style);
    }
}

// [8008A908]
void EffectsView::draw_meter(Scene& scene, const MeterBar& bar, float offset_y) {
    ScreenStyle style;
    style.texture = textures_.find("HEALTH");
    style.order = 0;
    style.smooth = false;  // lines one texel wide; a filter would wash them out
    const float width = static_cast<float>(bar.segments * 3);
    const float height = static_cast<float>((style.texture.height >> bar.shift) - 1);
    const float x = 251.f - width, y = static_cast<float>(bar.y) + offset_y;
    // The console takes the texel at the upper left corner of a pixel, not at its middle: for a picture made smaller
    // that is a visible part of a line.
    const float rows = static_cast<float>(style.texture.height) - 1.f, step = rows / height;
    const float upper = 0.5f - 0.5f * step, lower = upper + rows;
    // The picture is one half of the bar; the other is its mirror image. The hair keeps a pixel whose middle falls on
    // an edge from taking the texel beyond it.
    constexpr float kHair = 1.f / 64.f;
    const auto halves = [&](float left, float top, Color color) {
        scene.screen_sprite({left, top, width, height, {60.f - width + kHair, upper, 60.f + kHair, lower}, color},
                            style);
        scene.screen_sprite(
            {left + width, top, width, height, {61.f - kHair, upper, 61.f - width - kHair, lower}, color}, style);
    };
    const auto grey = static_cast<std::uint8_t>((bar.color.r + bar.color.g + bar.color.b) / 3);
    style.blend = Blend::Subtract;
    halves(x - 1.f, y + 1.f, {grey, grey, grey});
    style.blend = Blend::Add;
    halves(x, y, to_color(bar.color));
}

// [80096514]
void EffectsView::draw_look_frame(Scene& scene, const LookFrame& before, const LookFrame& now) {
    const float alpha = scene.alpha();
    const auto centred = [](float angle) {
        return angle > 2048.f ? angle - 4096.f : angle < -2048.f ? angle + 4096.f : angle;
    };
    const float yaw = centred(lerp_angle(static_cast<float>(before.yaw), static_cast<float>(now.yaw), alpha));
    const float pitch = centred(lerp_angle(static_cast<float>(before.pitch), static_cast<float>(now.pitch), alpha));
    const float x = 171.f - yaw / 32.f, y = 48.f - pitch / 16.f;
    ScreenStyle style;
    style.blend = Blend::Add;
    style.order = 5;
    const Color bright{50, 50, 160}, dark{25, 25, 80};
    // One pixel of the console thick, its last pixel included.
    const auto line = [&](float x0, float y0, float x1, float y1, Color color) {
        const bool upright = x0 == x1;
        if (upright && y1 < y0) std::swap(y0, y1);
        scene.screen_rect(x0, y0, upright ? 1.f : x1 - x0 + 1.f, upright ? y1 - y0 + 1.f : 1.f, color, style);
    };
    line(x + 1.f, y, x + 169.f, y, dark);
    line(x + 1.f, y + 80.f, x + 169.f, y + 80.f, dark);
    for (const float side : {x, x + 170.f}) {
        line(side, y + 1.f, side, y + 11.f, bright);
        line(side, y + 79.f, side, y + 69.f, bright);
    }
    line(x + 85.f, y - 1.f, x + 85.f, y - 11.f, bright);
    line(x + 85.f, y + 81.f, x + 85.f, y + 91.f, bright);
}

}  // namespace blasto::view
