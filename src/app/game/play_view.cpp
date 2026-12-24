#include "app/game/play_view.h"

#include "app/screens/options_pages.h"
#include "game/player/free_view.h"
#include "game/world.h"
#include "view/world/opening.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blasto::app {

namespace {

constexpr float kTurn = 2.f * std::numbers::pi_v<float> / 4096.f;

// The fly camera has y up and looks along -z; the game has y down and looks along +z.
view::Camera camera_of(const sh::gfx::Mat4& view) {
    const auto row = [&](int r) { return sh::gfx::Vec3{view.at(r, 0), view.at(r, 1), view.at(r, 2)}; };
    const sh::gfx::Vec3 t{view.at(0, 3), view.at(1, 3), view.at(2, 3)};
    const sh::gfx::Vec3 pos = (row(0) * t.x + row(1) * t.y + row(2) * t.z) * -1.f;
    const sh::gfx::Vec3 forward = row(2) * -1.f;
    view::Camera c;
    c.pos = {pos.x, -pos.y, -pos.z};
    c.angles.y = std::atan2(forward.x, -forward.z) / kTurn;
    c.angles.x = std::asin(std::clamp(forward.y, -1.f, 1.f)) / kTurn;
    return c;
}

// Of a picture that is one unit away, for an angle in degrees.
float half_width(int angle) { return std::tan(static_cast<float>(angle) * std::numbers::pi_v<float> / 360.f); }

}  // namespace

PlayView::PlayView(Services& services, view::TextureStore& textures, int slot, sh::draw2d::Rect part)
    : services_(services),
      slot_(slot),
      part_(part),
      draw_distance_(dynamic_cast<const sh::config::FloatVar*>(services.config.find("draw_distance"))),
      distance_fade_(dynamic_cast<const sh::config::BoolVar*>(services.config.find("distance_fade"))),
      clear_glass_(dynamic_cast<const sh::config::BoolVar*>(services.config.find("clear_glass"))),
      field_of_view_(dynamic_cast<const sh::config::IntVar*>(services.config.find("field_of_view"))),
      smooth_text_(dynamic_cast<const sh::config::BoolVar*>(services.config.find("smooth_text"))),
      crosshair_on_(dynamic_cast<const sh::config::BoolVar*>(services.config.find("crosshair"))),
      parts_(make_view_parts({services.renderer, textures,
                              [&files = services.files](const std::string& path) { return files.read_text(path); },
                              options_, slot == 0 ? &services.audio : nullptr},
                             services, slot)),
      feedback_(services.renderer),
      debug_view_({services.renderer, textures, {}, options_}) {}

void PlayView::reset() {
    eye_.reset();
    crosshair_.reset();
    debug_view_.reset();
    feedback_.reset();
    for (auto& part : parts_) part->reset();
}

void PlayView::connect(World& world) {
    world_ = &world;
    world.on_phase(Phase::Picture, [this](World& w) { tick(w); });
    reset();
}

void PlayView::after_tick(const World& world) {
    for (auto& part : parts_) part->after_tick(world);
}

void PlayView::tick(World& world) {
    eye_.tick(world, slot_);
    crosshair_.tick(world, slot_);
    const GameState& g = world.game();
    const auto level = [](s16 v) { return static_cast<float>(v) / 255.f; };
    background_ = {level(g.background_red), level(g.background_green), level(g.background_blue), 1.f};
    frame_ = g.frame;
    feedback_.tick(world);
    for (auto& part : parts_) part->tick(world);
    if (debug_ != nullptr) debug_view_.tick(world, *debug_);
}

// The share of the way from what the eye goes round that is free, and a little before the wall.
float PlayView::free_way(const view::Vec3& from, const view::Vec3& to) const {
    constexpr float kBeforeWall = 60.f, kNearest = 0.1f;
    const view::Vec3 way = to - from;
    const float length = std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z);
    if (length < 1.f) return 1.f;
    const float longer = 1.f + kBeforeWall / length;
    const auto point = [](const view::Vec3& v) {
        return Vec3i{static_cast<s32>(std::lround(v.x)), static_cast<s32>(std::lround(v.y)), static_cast<s32>(std::lround(v.z))};
    };
    const s32 free = blasto::free_way(*world_, point(from), point(from + way * longer));
    if (free >= 4096) return 1.f;
    return std::clamp(static_cast<float>(free) / 4096.f * longer - kBeforeWall / length, kNearest, 1.f);
}

void PlayView::draw(const World& world, const FrameInfo& frame, bool exact, view::Look since_tick) {
    if (!view::world_shows(world.game())) {
        scene_.meshes().clear();
        services_.renderer.draw_scene(scene_.meshes(), scene_.mesh_camera(), {0.f, 0.f, 0.f, 1.f}, part_);
        return;
    }
    if (smooth_text_) options_.smooth_text = smooth_text_->get();
    if (draw_distance_) options_.draw_distance = draw_distance_->get();
    if (distance_fade_) options_.distance_fade = distance_fade_->get();
    if (clear_glass_) options_.clear_glass = clear_glass_->get();
    options_.hide_hud = debug_ != nullptr && debug_->hide_hud;
    view::FrameTime time;
    time.alpha = exact ? 1.f : view::opening_alpha(world.game(), frame.alpha);
    time.tick = frame_;
    time.seconds = frame.seconds;
    view::EyeTrack::Picture picture{.alpha = time.alpha, .seconds = frame.seconds, .since_tick = since_tick};
    if (field_of_view_ && field_of_view_->get() != kOriginalFieldOfView)
        picture.narrow = half_width(kOriginalFieldOfView) / half_width(field_of_view_->get());
    view::Camera camera = eye_.at(picture, [this](const view::Vec3& from, const view::Vec3& to) { return free_way(from, to); });
    if (frame.fly_view) camera = camera_of(*frame.fly_view);
    auto& renderer = services_.renderer;
    const bool whole = part_.w == 1.f && part_.h == 1.f;
    scene_.begin(time, camera, renderer.aspect() * part_.w / part_.h);
    for (auto& part : parts_) part->draw(world, scene_);
    if (debug_ != nullptr) debug_view_.draw(world, *debug_, scene_);
    scene_.finish_world();
    if (!frame.fly_view && !options_.hide_hud && world.game().paused == 0 && crosshair_on_ && crosshair_on_->get())
        crosshair_.draw(scene_);
    if (whole) {
        feedback_.draw(scene_);
        feedback_.keep(scene_, background_);
    }
    renderer.draw_scene(scene_.meshes(), scene_.mesh_camera(), background_, part_);
    renderer.set_canvas_part(part_);
    scene_.draw_screen(renderer.canvas());
    renderer.set_canvas_part();
}

std::optional<CameraPose> PlayView::camera_pose() const {
    const view::Camera now = eye_.simulated();
    CameraPose pose;
    pose.position = {now.pos.x, -now.pos.y, -now.pos.z};
    pose.yaw = now.angles.y * kTurn;
    pose.pitch = now.angles.x * kTurn;
    pose.speed = 4000.f;
    return pose;
}

}  // namespace blasto::app
