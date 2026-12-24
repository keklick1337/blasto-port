#include "app/game/feedback.h"

#include "game/world.h"

#include <algorithm>
#include <cmath>

namespace blasto::app {
namespace {

constexpr s32 kCheatDisco = 0x4000;
constexpr s32 kGalleryLevel = 3;  // BABES
constexpr std::array<view::Color, 8> kColors = {{  // [D_80034890]
    {0, 0, 0}, {96, 92, 88}, {110, 20, 20}, {20, 96, 20}, {20, 20, 110}, {20, 96, 96}, {96, 20, 96}, {96, 96, 20}}};

}  // namespace

Feedback::~Feedback() {
    for (const auto view : views_)
        if (view) renderer_.destroy_view(view);
}

void Feedback::reset() {
    filled_ = fresh_ = turn_ = on_ = false;
    color_ = 1;
}

void Feedback::tick(const World& world) {
    const GameState& game = world.game();
    if (turn_) {
        last_ ^= 1;
        filled_ = true;
        turn_ = false;
    }
    on_ = (game.cheat_flags & kCheatDisco) != 0;
    if (!on_) {
        filled_ = fresh_ = false;
        return;
    }
    fresh_ = true;
    shown_ = color_;
    const s32 period = game.level_id == kGalleryLevel ? 8 : 256;
    if (game.frame % period == 0) color_ = color_ % 7 + 1;
}

// [80037CA4]
void Feedback::draw(view::Scene& scene) const {
    if (!on_ || !filled_) return;
    constexpr float kLarger = 260.f / 256.f, kDepth = 200.f;
    sh::mesh3d::Material m;
    m.texture = renderer_.view_texture(views_[last_]);
    m.blend = view::Blend::Add;
    m.layer = sh::mesh3d::Layer::Front;  // over the models in front of the world, too
    m.sort_depth = -1e6f;
    m.depth_test = false;
    m.fog = m.sway = false;
    m.filtering = sh::gfx::Filtering::Bilinear;
    const float left = (scene.canvas_left() - 256.f) * kLarger, top = -2.f - 120.f;
    const view::Color color = kColors[static_cast<std::size_t>(shown_)];
    std::array<sh::mesh3d::Vertex, 6> corners;
    constexpr std::array<int, 6> kCorners{0, 1, 2, 2, 1, 3};
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const float u = static_cast<float>(kCorners[i] & 1), v = static_cast<float>(kCorners[i] >> 1);
        auto& c = corners[i];
        c.x = (left - 2.f * left * u) * kDepth / scene.camera().projection;
        c.y = (top + 240.f * kLarger * v) * kDepth / scene.camera().projection;
        c.z = kDepth;
        c.u = u, c.v = v;
        c.rgba = {color.r, color.g, color.b, 255};
    }
    scene.meshes().add_dynamic(corners, m, scene.eye_to_world());
}

void Feedback::keep(view::Scene& scene, const std::array<float, 4>& background) {
    if (!on_ || !fresh_) return;
    fresh_ = false;
    constexpr float kMostLines = 720.f;
    const auto& picture = renderer_.picture();
    const float scale = std::min(1.f, kMostLines / std::max(static_cast<float>(picture.h), 1.f));
    const int width = std::max(1, static_cast<int>(std::lround(static_cast<float>(picture.w) * scale)));
    const int height = std::max(1, static_cast<int>(std::lround(static_cast<float>(picture.h) * scale)));
    auto& view = views_[last_ ^ 1];
    if (!view) view = renderer_.create_view(width, height, 1, "disco");
    renderer_.resize_view(view, width, height);
    if (!view) return;
    renderer_.draw_view(view, scene.meshes(), scene.mesh_camera(), background);
    turn_ = true;
}

}  // namespace blasto::app
