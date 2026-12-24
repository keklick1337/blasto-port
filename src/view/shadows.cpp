#include "view/shadows.h"

#include "render/frame/renderer.h"

#include <algorithm>
#include <cmath>

namespace blasto::view {

namespace mesh3d = sh::mesh3d;
namespace gfx = sh::gfx;

namespace {

constexpr float kAbove = 250.f;  // how far the ground may lie above and below the middle of a patch
constexpr float kPull = 0.004f;
constexpr int kViewSize = 512;

// The part of a triangle over the patch, in the patch's coordinates (-1..1), with the height in z.
std::size_t clip_to_patch(std::array<Vec3, 10>& corners, std::size_t count) {
    std::array<Vec3, 10> next;
    for (int side = 0; side < 4; ++side) {
        const auto distance = [side](const Vec3& p) {
            return side == 0 ? 1.f - p.x : side == 1 ? 1.f + p.x : side == 2 ? 1.f - p.y : 1.f + p.y;
        };
        std::size_t kept = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const Vec3 &a = corners[i], &b = corners[(i + 1) % count];
            const float da = distance(a), db = distance(b);
            if (da >= 0.f) next[kept++] = a;
            if ((da >= 0.f) != (db >= 0.f)) next[kept++] = lerp(a, b, da / (da - db));
        }
        std::copy_n(next.begin(), kept, corners.begin());
        count = kept;
        if (count < 3) return 0;
    }
    return count;
}

bool over_middle(const std::array<Vec3, 3>& t) {
    const auto side = [](const Vec3& a, const Vec3& b) { return a.x * b.y - a.y * b.x; };
    const float a = side(t[0], t[1]), b = side(t[1], t[2]), c = side(t[2], t[0]);
    return (a >= 0.f && b >= 0.f && c >= 0.f) || (a <= 0.f && b <= 0.f && c <= 0.f);
}

}  // namespace

Shadows::~Shadows() {
    for (const std::uint32_t v : views_) renderer_.destroy_view({v});
}

void Shadows::begin() {
    levels_.clear();
    used_ = 0;
}

void Shadows::draw_patch(Scene& scene, const GroundPatch& patch, const Texture& texture, Color color, Blend blend) {
    if (patch.half_width <= 0.f || patch.half_depth <= 0.f) return;
    const float reach = patch.half_width + patch.half_depth;
    if (!in_view(scene, patch.center - Vec3{reach, kAbove, reach}, patch.center + Vec3{reach, kAbove, reach})) return;
    vertices_.clear();
    bool grounded = false;
    const auto vertex = [&](const Vec3& p) {
        const Vec3 w = patch.center + patch.right * (p.x * patch.half_width) + patch.forward * (p.y * patch.half_depth);
        mesh3d::Vertex v;
        v.x = w.x, v.y = p.z, v.z = w.z;
        v.u = p.x * 0.5f + 0.5f, v.v = 0.5f - p.y * 0.5f;
        v.rgba = {color.r, color.g, color.b, 255};
        return v;
    };
    const auto add = [&](const std::array<Vec3, 3>& world) {
        std::array<Vec3, 3> flat;
        for (std::size_t i = 0; i < 3; ++i) {
            const Vec3 d = world[i] - patch.center;
            flat[i] = {(d.x * patch.right.x + d.z * patch.right.z) / patch.half_width,
                       (d.x * patch.forward.x + d.z * patch.forward.z) / patch.half_depth, world[i].y};
        }
        grounded = grounded || over_middle(flat);
        std::array<Vec3, 10> cut;
        std::copy(flat.begin(), flat.end(), cut.begin());
        const std::size_t count = clip_to_patch(cut, 3);
        for (std::size_t i = 1; i + 1 < count; ++i)
            for (const std::size_t c : {std::size_t{0}, i, i + 1}) vertices_.push_back(vertex(cut[c]));
    };
    for (const Ground& g : levels_)
        g.level->floors(patch.center + g.offset - Vec3{reach, kAbove, reach}, patch.center + g.offset + Vec3{reach, kAbove, reach},
                        [&](const std::array<Vec3, 3>& t) { add({t[0] - g.offset, t[1] - g.offset, t[2] - g.offset}); });
    if (!grounded) {
        vertices_.clear();
        const float y = patch.center.y;
        for (const Vec3& p : {Vec3{-1.f, 1.f, y}, Vec3{1.f, 1.f, y}, Vec3{-1.f, -1.f, y}, Vec3{-1.f, -1.f, y}, Vec3{1.f, 1.f, y},
                              Vec3{1.f, -1.f, y}})
            vertices_.push_back(vertex(p));
    }
    mesh3d::Material m;
    m.texture = texture.id;
    m.blend = blend;
    m.depth_pull = grounded ? kPull : kPull * 3.f;
    // Under everything else that blends at the same place.
    m.sort_depth = scene.depth(patch.center) + 100.f;
    scene.meshes().add_dynamic(vertices_, m);
}

void Shadows::draw_outline(Scene& scene, std::span<const Vec3> corners, Vec3 body, float floor_y) {
    const Vec3 middle = scene.to_eye(body);
    if (corners.empty() || middle.z < 1.f) return;
    // A map of 128 x 128 pixels over 1400 x 800 units: across a pixel is two of the canvas, in depth 8 units of the eye.
    constexpr float kHalfWidth = 700.f, kHalfDepth = 400.f;
    const float h = scene.camera().projection;
    std::vector<mesh3d::Vertex> flat(corners.size());
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const Vec3 e = scene.to_eye(corners[i]);
        const float z = std::max(e.z, 1.f);
        flat[i].x = (e.x * h / z - middle.x * h / middle.z) / 2.f / 64.f;
        flat[i].y = (e.z - middle.z) / 8.f / 64.f;
        flat[i].z = 0.f;
        flat[i].rgba = {255, 255, 255, 255};
    }
    if (used_ == views_.size()) {
        const sh::frame::ViewId view = renderer_.create_view(kViewSize, kViewSize, 1, "shadow");
        if (!view) return;
        views_.push_back(view.value);
    }
    const sh::frame::ViewId view{views_[used_++]};
    mesh3d::Scene map;
    mesh3d::Material m;
    m.layer = mesh3d::Layer::Background;
    m.fog = false;
    map.add_dynamic(flat, m);
    renderer_.draw_view(view, map, {}, std::array<float, 4>{0.f, 0.f, 0.f, 0.f});

    const float yaw = scene.camera().angles.y * (6.2831853f / 4096.f);
    GroundPatch patch;
    patch.center = {body.x, floor_y, body.z};
    patch.right = {std::cos(yaw), 0.f, -std::sin(yaw)};
    patch.forward = {std::sin(yaw), 0.f, std::cos(yaw)};
    patch.half_width = kHalfWidth;
    patch.half_depth = kHalfDepth;
    Texture texture;
    texture.id = renderer_.view_texture(view);
    texture.width = texture.height = kViewSize;
    // A grey of 128 times 0x28 / 128 is taken from the floor.
    draw_patch(scene, patch, texture, {20, 20, 20}, Blend::Subtract);
}

}  // namespace blasto::view
