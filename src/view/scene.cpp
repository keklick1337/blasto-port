#include "view/scene.h"

#include "render/draw2d/canvas.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blasto::view {

namespace gfx = sh::gfx;
namespace mesh3d = sh::mesh3d;

namespace {

constexpr float kNear = 20.f, kFar = 400000.f;
constexpr float kPicture43 = 4.f / 3.f;
// A canvas pixel is 0.625 lines wide.
constexpr float kPixelAspect = kPicture43 * kCanvasH / kCanvasW;

constexpr float radians(float angle4096) { return angle4096 * (2.f * std::numbers::pi_v<float> / 4096.f); }

struct UvRect {
    float u0, v0, u1, v1;
};
UvRect rect_of(const TexelRect& t, const Texture& texture) {
    if (t.u0 == 0.f && t.v0 == 0.f && t.u1 == 0.f && t.v1 == 0.f)
        return {0.f, 0.f, static_cast<float>(texture.width), static_cast<float>(texture.height)};
    return {t.u0, t.v0, t.u1, t.v1};
}

std::uint8_t opacity_byte(float opacity) {
    return static_cast<std::uint8_t>(std::clamp(opacity, 0.f, 1.f) * 255.f + 0.5f);
}

// Whether the blend mode has anything to act on: texels without the STP bit are solid whatever the mode.
Blend effective_blend(const Texture& texture, Blend blend, bool all_texels) {
    if (blend == Blend::Opaque || all_texels || !texture) return blend;
    return !texture.translucent && texture.solid ? Blend::Opaque : blend;
}

}  // namespace

float lerp_angle(float a, float b, float t) {
    float d = std::fmod(b - a, 4096.f);
    if (d > 2048.f) d -= 4096.f;
    if (d < -2048.f) d += 4096.f;
    return a + d * t;
}

bool is_cut(const Camera& older, const Camera& before, const Camera& now, bool after_cut) {
    const auto length = [](Vec3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); };
    const auto turned = [](const Camera& a, const Camera& b) {
        const auto way = [](float x, float y) { return std::abs(lerp_angle(0.f, y - x, 1.f)); };
        return std::max(way(a.angles.x, b.angles.x), way(a.angles.y, b.angles.y));
    };
    const float step = length(now.pos - before.pos);
    if (step > 4000.f) return true;
    if (after_cut) return false;
    return step > 600.f + 2.f * length(before.pos - older.pos) || turned(before, now) > 500.f + 2.f * turned(older, before);
}

Scene::Scene() = default;
Scene::~Scene() = default;

void Scene::begin(const FrameTime& time, const Camera& camera, float aspect) {
    time_ = time;
    camera_ = camera;
    meshes_.clear();
    vertices_.clear();
    primitives_.clear();
    styles_.clear();
    canvas_vertices_.clear();
    screen_.clear();
    if (aspect <= 0.f) aspect = kPicture43;
    canvas_half_width_ = kCanvasW * 0.5f * aspect / kPicture43;

    // [8003AC8C] The camera's matrix is Ry * Rx * Rz with scaled columns; the view is its transpose.
    const gfx::Mat4 turn = gfx::rotation_y(radians(camera.angles.y)) * gfx::rotation_x(radians(camera.angles.x)) *
                           gfx::rotation_z(radians(camera.angles.z));
    gfx::Mat4 back;
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c) back.at(r, c) = turn.at(c, r);
    to_eye_ = gfx::scaling(camera.scale) * back * gfx::translation(camera.pos * -1.f);
    from_eye_ = gfx::translation(camera.pos) * turn *
                gfx::scaling({1.f / camera.scale.x, 1.f / camera.scale.y, 1.f / camera.scale.z});
    mesh_camera_.view = gfx::view_from_ps1(to_eye_);
    mesh_camera_.projection =
        gfx::perspective_ps1(camera.projection, kCanvasW, kCanvasH, aspect / kPicture43, kNear, kFar);
}

gfx::Mat4 Scene::eye_turn() const {
    gfx::Mat4 m = from_eye_;
    m.at(0, 3) = m.at(1, 3) = m.at(2, 3) = 0.f;
    return m;
}

Vec3 Scene::to_eye(Vec3 world) const { return to_eye_.point(world); }
Vec3 Scene::from_eye(Vec3 eye) const { return from_eye_.point(eye); }
Vec3 Scene::eye_right() const { return gfx::normalize(from_eye_.direction({1.f, 0.f, 0.f})); }
Vec3 Scene::eye_down() const { return gfx::normalize(from_eye_.direction({0.f, 1.f, 0.f})); }
Vec3 Scene::eye_forward() const { return gfx::normalize(from_eye_.direction({0.f, 0.f, 1.f})); }

std::optional<ScreenPoint> Scene::project(Vec3 world) const {
    const Vec3 e = to_eye(world);
    if (e.z < kNear) return std::nullopt;
    return ScreenPoint{256.f + e.x * camera_.projection / e.z, 120.f + e.y * camera_.projection / e.z, e.z};
}

std::uint32_t Scene::style_index(const Style& s) {
    const auto same = [&s](const Style& o) {
        return o.texture.id == s.texture.id && o.blend == s.blend && o.depth_test == s.depth_test && o.fog == s.fog && o.far_fade == s.far_fade &&
               o.all_texels_blend == s.all_texels_blend;
    };
    // Neighbours usually share their style.
    for (std::size_t i = styles_.size(); i-- > 0;)
        if (same(styles_[i])) return static_cast<std::uint32_t>(i);
    styles_.push_back(s);
    return static_cast<std::uint32_t>(styles_.size() - 1);
}

void Scene::add_eye(std::span<const mesh3d::Vertex> corners, const Style& wanted) {
    Style style = wanted;
    style.blend = effective_blend(style.texture, style.blend, style.all_texels_blend);
    if (style.opacity < 1.f && style.blend == Blend::Opaque) style.blend = Blend::Alpha;
    const std::uint32_t index = style_index(style);
    const float su = style.texture.width ? 1.f / static_cast<float>(style.texture.width) : 0.f;
    const float sv = style.texture.height ? 1.f / static_cast<float>(style.texture.height) : 0.f;
    for (std::size_t i = 0; i + 3 <= corners.size(); i += 3) {
        Primitive p;
        p.first = static_cast<std::uint32_t>(vertices_.size());
        p.count = 3;
        p.style = index;
        for (std::size_t c = 0; c < 3; ++c) {
            mesh3d::Vertex v = corners[i + c];
            p.depth += v.z / 3.f;
            // Along the ray to the eye: the place on the screen stays, the depth changes by the bias.
            if (style.bias != 0.f && v.z > kNear * 1.5f) {
                const float k = std::max(v.z - style.bias, kNear * 1.5f) / v.z;
                v.x *= k, v.y *= k, v.z *= k;
            }
            v.u *= su, v.v *= sv;
            v.rgba[3] = opacity_byte(style.opacity);
            vertices_.push_back(v);
        }
        p.depth -= style.bias;
        primitives_.push_back(p);
    }
}

void Scene::triangles(std::span<const WorldVertex> corners, const Style& style) {
    std::array<mesh3d::Vertex, 3> out;
    for (std::size_t i = 0; i + 3 <= corners.size(); i += 3) {
        for (std::size_t c = 0; c < 3; ++c) {
            const WorldVertex& w = corners[i + c];
            const Vec3 e = to_eye(w.pos);
            mesh3d::Vertex& v = out[c];
            v.x = e.x, v.y = e.y, v.z = e.z;
            v.u = w.u, v.v = w.v;
            v.rgba = {w.color.r, w.color.g, w.color.b, 255};
        }
        add_eye(out, style);
    }
}

void Scene::quad(const std::array<WorldVertex, 4>& q, const Style& style) {
    const std::array<WorldVertex, 6> corners{q[0], q[1], q[2], q[2], q[1], q[3]};
    triangles(corners, style);
}

void Scene::projected_triangles(std::span<const ScreenVertex> corners, const Style& style) {
    std::array<mesh3d::Vertex, 3> out;
    for (std::size_t i = 0; i + 3 <= corners.size(); i += 3) {
        for (std::size_t c = 0; c < 3; ++c) {
            const ScreenVertex& w = corners[i + c];
            const float z = std::max(w.at.depth, kNear * 1.5f);
            mesh3d::Vertex& v = out[c];
            v.x = (w.at.x - 256.f) * z / camera_.projection;
            v.y = (w.at.y - 120.f) * z / camera_.projection;
            v.z = z;
            v.u = w.u, v.v = w.v;
            v.rgba = {w.color.r, w.color.g, w.color.b, 255};
        }
        add_eye(out, style);
    }
}

void Scene::projected_quad(const std::array<ScreenVertex, 4>& q, const Style& style) {
    const std::array<ScreenVertex, 6> corners{q[0], q[1], q[2], q[2], q[1], q[3]};
    projected_triangles(corners, style);
}

void Scene::line(Vec3 from, Vec3 to, float width, Color from_color, Color to_color, const Style& style) {
    Vec3 a = to_eye(from), b = to_eye(to);
    constexpr float kLimit = kNear * 1.5f;
    if (a.z < kLimit && b.z < kLimit) return;
    if (a.z < kLimit) a = lerp(a, b, (kLimit - a.z) / (b.z - a.z));
    if (b.z < kLimit) b = lerp(b, a, (kLimit - b.z) / (a.z - b.z));
    const auto on_canvas = [this](Vec3 e) {
        return ScreenPoint{256.f + e.x * camera_.projection / e.z, 120.f + e.y * camera_.projection / e.z, e.z};
    };
    const ScreenPoint p = on_canvas(a), q = on_canvas(b);
    // The width is square on the screen: worked out with x in lines.
    const float dx = (q.x - p.x) * kPixelAspect, dy = q.y - p.y, length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.f) return;
    const float nx = -dy / length * width * 0.5f / kPixelAspect, ny = dx / length * width * 0.5f;
    projected_quad({ScreenVertex{{p.x + nx, p.y + ny, p.depth}, 0.f, 0.f, from_color},
                    ScreenVertex{{q.x + nx, q.y + ny, q.depth}, 0.f, 0.f, to_color},
                    ScreenVertex{{p.x - nx, p.y - ny, p.depth}, 0.f, 0.f, from_color},
                    ScreenVertex{{q.x - nx, q.y - ny, q.depth}, 0.f, 0.f, to_color}},
                   style);
}

void Scene::billboard(const Billboard& b, const Style& style) {
    const Vec3 e = to_eye(b.pos);
    if (e.z < kNear) return;
    const UvRect uv = rect_of(b.texels, style.texture);
    const float s = std::sin(radians(b.angle)), c = std::cos(radians(b.angle));
    std::array<mesh3d::Vertex, 4> v;
    for (int i = 0; i < 4; ++i) {
        const float x = (i & 1) ? 1.f : -1.f, y = ((i & 2) ? 1.f : -1.f) + b.offset_y;
        const float px = (x * c - y * s) * b.half_width, py = (x * s + y * c) * b.half_height;
        mesh3d::Vertex& o = v[static_cast<std::size_t>(i)];
        o.x = e.x + px, o.y = e.y + py, o.z = e.z;
        o.u = (i & 1) ? uv.u1 : uv.u0;
        o.v = (i & 2) ? uv.v1 : uv.v0;
        o.rgba = {b.color.r, b.color.g, b.color.b, 255};
    }
    const std::array<mesh3d::Vertex, 6> corners{v[0], v[1], v[2], v[2], v[1], v[3]};
    add_eye(corners, style);
}

void Scene::finish_world() {
    std::vector<std::uint32_t> order(primitives_.size());
    for (std::uint32_t i = 0; i < order.size(); ++i) order[i] = i;
    const auto group = [this](const Primitive& p) {
        const Style& s = styles_[p.style];
        return !s.depth_test ? 2 : s.blend == Blend::Opaque ? 0 : 1;
    };
    std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
        const Primitive &p = primitives_[a], &q = primitives_[b];
        const int g = group(p), h = group(q);
        if (g != h) return g < h;
        if (g == 0) return p.style < q.style;
        return p.depth > q.depth;
    });
    std::vector<mesh3d::Vertex> batch;
    for (std::size_t i = 0; i < order.size();) {
        const Primitive& first = primitives_[order[i]];
        const Style& style = styles_[first.style];
        const int g = group(first);
        batch.clear();
        float last_depth = first.depth;
        for (; i < order.size(); ++i) {
            const Primitive& p = primitives_[order[i]];
            // Blended meshes of the level sort between the batches, so one must not span much depth.
            if (p.style != first.style || group(p) != g || (g == 1 && first.depth - p.depth > 256.f)) break;
            batch.insert(batch.end(), vertices_.begin() + p.first, vertices_.begin() + p.first + p.count);
            last_depth = p.depth;
        }
        mesh3d::Material m;
        m.texture = style.texture.id;
        m.blend = style.blend;
        m.texel_blend = style.texture && !style.all_texels_blend;
        m.depth_test = style.depth_test;
        if (!style.depth_test) m.depth_write = false;
        m.fog = style.fog;
        m.far_fade = style.far_fade;
        m.sway = false;  // under water the level sways, effects do not  // [80088B58]
        if (g == 1) m.sort_depth = (first.depth + last_depth) * 0.5f;
        if (g == 2) {
            m.sort_depth = -1e6f;
            // Opaque draws come before the blended ones: over everything only as a blended draw that hides what is behind.
            if (m.blend == Blend::Opaque) m.blend = Blend::Alpha;
        }
        meshes_.add_dynamic(batch, m, from_eye_);
    }
}

// --- screen ------------------------------------------------------------------------------------------------------

void Scene::screen_triangles(std::span<const CanvasVertex> corners, const ScreenStyle& style) {
    if (corners.size() < 3) return;
    ScreenPrimitive p;
    p.first = static_cast<std::uint32_t>(canvas_vertices_.size());
    p.count = static_cast<std::uint32_t>(corners.size() / 3 * 3);
    p.style = style;
    p.style.blend = effective_blend(style.texture, style.blend, style.all_texels_blend);
    const float su = style.texture.width ? 1.f / static_cast<float>(style.texture.width) : 0.f;
    const float sv = style.texture.height ? 1.f / static_cast<float>(style.texture.height) : 0.f;
    for (std::uint32_t i = 0; i < p.count; ++i) {
        CanvasVertex v = corners[i];
        switch (style.anchor) {
            case Anchor::Center: break;
            case Anchor::Left: v.x += canvas_left(); break;
            case Anchor::Right: v.x += canvas_right() - kCanvasW; break;
            case Anchor::Stretch: v.x = canvas_left() + v.x * (canvas_half_width_ * 2.f / kCanvasW); break;
        }
        v.u *= su, v.v *= sv;
        canvas_vertices_.push_back(v);
    }
    screen_.push_back(std::move(p));
}

void Scene::screen_quad(const std::array<CanvasVertex, 4>& q, const ScreenStyle& style) {
    const std::array<CanvasVertex, 6> corners{q[0], q[1], q[2], q[2], q[1], q[3]};
    screen_triangles(corners, style);
}

void Scene::screen_sprite(const ScreenSprite& s, const ScreenStyle& style) {
    const UvRect uv = rect_of(s.texels, style.texture);
    std::array<CanvasVertex, 4> q{CanvasVertex{s.x, s.y, uv.u0, uv.v0, s.color},
                                  CanvasVertex{s.x + s.width, s.y, uv.u1, uv.v0, s.color},
                                  CanvasVertex{s.x, s.y + s.height, uv.u0, uv.v1, s.color},
                                  CanvasVertex{s.x + s.width, s.y + s.height, uv.u1, uv.v1, s.color}};
    if (s.angle != 0.f) {
        const float cx = s.x + (s.pivot ? (*s.pivot)[0] : s.width * 0.5f);
        const float cy = s.y + (s.pivot ? (*s.pivot)[1] : s.height * 0.5f);
        const float sn = std::sin(radians(s.angle)), cs = std::cos(radians(s.angle));
        for (CanvasVertex& v : q) {
            const float dx = (v.x - cx) * kPixelAspect, dy = v.y - cy;
            v.x = cx + (dx * cs - dy * sn) / kPixelAspect;
            v.y = cy + dx * sn + dy * cs;
        }
    }
    screen_quad(q, style);
}

void Scene::screen_rect(float x, float y, float width, float height, Color color, const ScreenStyle& style) {
    screen_quad({CanvasVertex{x, y, 0.f, 0.f, color}, CanvasVertex{x + width, y, 0.f, 0.f, color},
                 CanvasVertex{x, y + height, 0.f, 0.f, color}, CanvasVertex{x + width, y + height, 0.f, 0.f, color}},
                style);
}

void Scene::screen_line(float x0, float y0, float x1, float y1, float width, Color color, const ScreenStyle& style) {
    const float dx = (x1 - x0) * kPixelAspect, dy = y1 - y0, length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.f) return;
    const float nx = -dy / length * width * 0.5f / kPixelAspect, ny = dx / length * width * 0.5f;
    screen_quad({CanvasVertex{x0 + nx, y0 + ny, 0.f, 0.f, color}, CanvasVertex{x1 + nx, y1 + ny, 0.f, 0.f, color},
                 CanvasVertex{x0 - nx, y0 - ny, 0.f, 0.f, color}, CanvasVertex{x1 - nx, y1 - ny, 0.f, 0.f, color}},
                style);
}

void Scene::screen_fill(Color color, Blend blend, int order, float opacity) {
    ScreenStyle style;
    style.blend = blend;
    style.order = order;
    style.opacity = opacity;
    style.anchor = Anchor::Stretch;
    screen_rect(-1.f, -1.f, kCanvasW + 2.f, kCanvasH + 2.f, color, style);
}

void Scene::draw_screen(sh::draw2d::Canvas& canvas) const {
    std::vector<const ScreenPrimitive*> order;
    order.reserve(screen_.size());
    for (const ScreenPrimitive& p : screen_) order.push_back(&p);
    std::stable_sort(order.begin(), order.end(),
                     [](const ScreenPrimitive* a, const ScreenPrimitive* b) { return a->style.order > b->style.order; });
    // Square units, 240 lines high, the 4:3 canvas in the middle.
    canvas.set_units_centered(kCanvasW * kPixelAspect, kCanvasH);
    std::vector<sh::draw2d::Point> points;
    for (const ScreenPrimitive* p : order) {
        const ScreenStyle& s = p->style;
        const float scale = s.texture ? 1.f / 128.f : 1.f / 255.f;
        points.clear();
        for (std::uint32_t i = 0; i < p->count; ++i) {
            const CanvasVertex& v = canvas_vertices_[p->first + i];
            points.push_back({v.x * kPixelAspect, v.y, v.u, v.v,
                              {static_cast<float>(v.color.r) * scale, static_cast<float>(v.color.g) * scale,
                               static_cast<float>(v.color.b) * scale, s.opacity}});
        }
        sh::draw2d::SpriteOptions o;
        // Alpha with the texel rule: holes stay holes and every other texel is solid.
        o.blend = s.blend == Blend::Opaque ? Blend::Alpha : s.blend;
        o.texel_blend = s.texture && !s.all_texels_blend;
        if (!s.smooth) o.filtering = gfx::Filtering::Nearest;
        canvas.triangles(s.texture.id, points, o);
    }
}

}  // namespace blasto::view
