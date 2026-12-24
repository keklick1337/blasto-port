// Walks through a level and compares each picture with the one before: what appears or vanishes from one picture to the
// next is a "pop". The eye moves so little between two pictures that everything else stays within a pixel of its place.
#pragma once

#include "disc_world.h"
#include "game/player/player_system.h"
#include "render/frame/renderer.h"
#include "view/effects/effects_view.h"
#include "view/scene.h"
#include "view/texture_store.h"
#include "view/view_part.h"
#include "view/world/world_view.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace blasto::test {

struct PopFilmOptions {
    int level = 0;
    int seconds = 40;
    int pictures_per_tick = 8;  // 240 a second
    int seed = 0;               // another way through the level
    int stay = 12;              // seconds until he is put to another place of the level, 0: never
    bool effects = false;
    view::ViewOptions view;
};

struct Pop {
    int picture = 0;
    s32 tick = 0;
    int area = 0;  // of the largest patch, pixels
    std::array<int, 4> box{};
    std::vector<std::array<int, 2>> pixels;  // some of the patch
    view::Vec3 eye;
    std::string body;  // the actor that is there, if any
};

// What of two pictures is not the same thing at almost the same place: the pixels whose colours are nowhere around them
// in the other picture.
class Changes {
public:
    static constexpr int kTolerance = 12, kBlock = 8;

    void compare(const sh::frame::Image& before, const sh::frame::Image& now) {
        width_ = now.width, height_ = now.height;
        marks_.assign(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), 0);
        blocks_.assign(static_cast<std::size_t>(width_ / kBlock + 3) * static_cast<std::size_t>(height_ / kBlock + 3),
                       0);
        if (before.width != now.width) return;
        for (int y = 1; y + 1 < height_; ++y)
            for (int x = 1; x + 1 < width_; ++x)
                if (differs(before, now, x, y) && (is_new(before, now, x, y) || is_new(now, before, x, y)))
                    mark(width_, x, y) = 1, ++block(x, y);
    }

    // The patches that changed here and neither in the picture before nor in the one after: what goes on moving
    // is no pop.
    std::vector<Pop> alone(const Changes& earlier, const Changes& later, int least) {
        const int w = width_, h = height_;
        for (int y = 1; y + 1 < h; ++y)
            for (int x = 1; x + 1 < w; ++x)
                if (mark(w, x, y) == 1 && (earlier.moves(x, y) || later.moves(x, y))) mark(w, x, y) = 0;
        std::vector<Pop> found;
        for (int y = 1; y + 1 < h; ++y)
            for (int x = 1; x + 1 < w; ++x)
                if (mark(w, x, y) == 1) flood(w, x, y, least, found);
        return found;
    }

private:
    int& block(int x, int y) {
        return blocks_[static_cast<std::size_t>((y / kBlock + 1) * (width_ / kBlock + 3) + x / kBlock + 1)];
    }
    bool moves(int x, int y) const {
        int sum = 0;
        for (int dy = 0; dy < 3; ++dy)
            for (int dx = 0; dx < 3; ++dx)
                sum += blocks_[static_cast<std::size_t>((y / kBlock + dy) * (width_ / kBlock + 3) + x / kBlock + dx)];
        return sum > 4;
    }
    std::uint8_t& mark(int w, int x, int y) {
        return marks_[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)];
    }
    static const std::uint8_t* at(const sh::frame::Image& i, int x, int y) {
        return i.rgba.data() +
               (static_cast<std::size_t>(y) * static_cast<std::size_t>(i.width) + static_cast<std::size_t>(x)) * 4;
    }
    static bool differs(const sh::frame::Image& a, const sh::frame::Image& b, int x, int y) {
        const std::uint8_t *p = at(a, x, y), *q = at(b, x, y);
        for (int c = 0; c < 3; ++c)
            if (std::abs(p[c] - q[c]) > kTolerance) return true;
        return false;
    }
    static bool is_new(const sh::frame::Image& before, const sh::frame::Image& now, int x, int y) {
        const std::uint8_t* p = at(now, x, y);
        for (int c = 0; c < 3; ++c) {
            int low = 255, high = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    const int v = at(before, x + dx, y + dy)[c];
                    low = std::min(low, v), high = std::max(high, v);
                }
            if (p[c] < low - kTolerance || p[c] > high + kTolerance) return true;
        }
        return false;
    }
    void flood(int w, int x, int y, int least, std::vector<Pop>& found) {
        stack_.assign(1, {x, y});
        mark(w, x, y) = 2;
        Pop p;
        std::vector<std::array<int, 2>> patch;
        p.box = {x, y, x, y};
        while (!stack_.empty()) {
            const auto [cx, cy] = stack_.back();
            stack_.pop_back();
            ++p.area;
            patch.push_back({cx, cy});
            p.box = {std::min(p.box[0], cx), std::min(p.box[1], cy), std::max(p.box[2], cx), std::max(p.box[3], cy)};
            for (const auto& [nx, ny] : {std::pair{cx - 1, cy}, {cx + 1, cy}, {cx, cy - 1}, {cx, cy + 1}})
                if (mark(w, nx, ny) == 1) {
                    mark(w, nx, ny) = 2;
                    stack_.push_back({nx, ny});
                }
        }
        // Thin ones are edges of walls that turn.
        if (p.area < least || p.box[2] - p.box[0] < 3 || p.box[3] - p.box[1] < 3) return;
        for (const std::size_t i :
             {std::size_t{0}, patch.size() / 4, patch.size() / 2, patch.size() * 3 / 4, patch.size() - 1})
            p.pixels.push_back(patch[i]);
        found.push_back(std::move(p));
    }
    int width_ = 0, height_ = 0;
    std::vector<std::uint8_t> marks_;
    std::vector<int> blocks_;
    std::vector<std::pair<int, int>> stack_;
};

class PopFilm {
public:
    static constexpr int kLeastArea = 20;  // pixels
    PopFilm(sh::frame::Renderer& renderer, PopFilmOptions options)
        : options_(std::move(options)),
          renderer_(renderer),
          textures_(renderer.textures(), disc_source().read),
          services_{renderer, textures_, disc_source().read, options_.view},
          world_view_(services_),
          effects_view_(services_, world_view_.actors(), &world_view_.presence()),
          world_(disc_source()) {
        levels(world_).begin_level(options_.level);
        world_.on_phase(Phase::Picture, [this](World& w) {
            // The eye stands where he does.
            if (Actor* body = w.actor(w.player(0).actor)) body->not_drawn = 1;
            world_view_.tick(w);
            effects_view_.tick(w);
        });
        const auto waits = [this] { return world_.game().paused != 0 || world_.player(0).controls_locked != 0; };
        for (int i = 0; i < 40 || (i < 900 && waits()); ++i) world_.tick({});
    }

    World& world() { return world_; }

    // What the last picture costs, drawn again and again: milliseconds of the processor and of the graphics card.
    struct Cost {
        double cpu = 0.0, gpu = 0.0;
        unsigned draws = 0;
    };
    Cost cost(bool fade, int loops) {
        const bool chosen = std::exchange(options_.view.distance_fade, fade);
        for (int i = 0; i < 20; ++i) draw(camera_, alpha_);
        renderer_.take_stats();
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < loops; ++i) draw(camera_, alpha_);
        Cost c;
        c.cpu = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / loops;
        const auto stats = renderer_.take_stats();
        c.gpu = stats.device.gpuMs / loops;
        c.draws = stats.scene.draws / static_cast<unsigned>(loops);
        options_.view.distance_fade = chosen;
        return c;
    }

    // `seen` gets each picture with what popped in it (area 0: nothing).
    using Seen = std::function<void(const Pop&, const sh::frame::Image& before, const sh::frame::Image& now)>;
    void play(const Seen& seen) {
        int settled = 0, number = 0;
        view::Vec3 body = place();
        yaw_ = heading_ = view_yaw();
        for (int tick = 0; tick < options_.seconds * 30; ++tick) {
            const view::Vec3 last = body;
            const float last_yaw = yaw_;
            if (options_.stay > 0 && tick % (options_.stay * 30) == 0)
                go_on(tick / (options_.stay * 30) + options_.seed);
            step();
            body = place();
            if (length(body - last) > 700.f || wiped()) settled = 0;
            for (int i = 1; i <= options_.pictures_per_tick; ++i, ++number) {
                const float alpha = static_cast<float>(i) / static_cast<float>(options_.pictures_per_tick);
                view::Camera camera;
                camera.pos = view::lerp(last, body, alpha) + view::Vec3{0.f, -600.f, 0.f};
                camera.angles = {0.f, view::lerp(last_yaw, yaw_, alpha), 0.f};
                const auto& scale = world_.player(0).view_scale;
                camera.scale =
                    view::Vec3{static_cast<float>(scale.x), static_cast<float>(scale.y), static_cast<float>(scale.z)} *
                    (1.f / 4096.f);
                Pop here;
                here.picture = number;
                here.tick = world_.game().frame;
                here.eye = camera.pos;
                add(picture(camera, alpha), camera, here, settled++ > 2 * options_.pictures_per_tick, seen);
            }
        }
    }

private:
    static constexpr float kNearBody = 2500.f;
    static float length(const view::Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

    // The skull that covers the picture when he has died or a level begins.
    bool wiped() const {
        return std::ranges::any_of(world_view_.actors().actors(),
                                   [](const DrawnActor& a) { return a.model.view().starts_with("SKULL"); });
    }

    // A body nearer than that is there by the game's will (or moves by itself); the film is about the distance.
    bool is_near_body(Pop& pop) const {
        view::Scene scene;
        scene.begin({}, shots_[1].camera, renderer_.aspect());
        const float w = static_cast<float>(shots_[1].image.width), h = static_cast<float>(shots_[1].image.height);
        const float left = scene.canvas_left(), right = scene.canvas_right();
        float nearest = 1e9f;
        for (const DrawnActor& a : world_view_.actors().actors()) {
            const view::Vec3 at{a.now.translation[0], a.now.translation[1], a.now.translation[2]};
            const auto point = scene.project(at);
            if (!point || point->depth > nearest) continue;
            const float x = (point->x - left) / (right - left) * w, y = point->y / 240.f * h,
                        reach = 1000.f * h / point->depth;
            if (x < static_cast<float>(pop.box[0]) - reach || x > static_cast<float>(pop.box[2]) + reach ||
                y < static_cast<float>(pop.box[1]) - reach || y > static_cast<float>(pop.box[3]) + reach)
                continue;
            nearest = point->depth;
            pop.body = std::string(a.model.view()) + " " + std::to_string(static_cast<int>(point->depth));
        }
        return nearest < kNearBody;
    }

    // Not a wall that passes close by, nor a surface that blinks by a script: whether most of the patch lies on the
    // level near the eye or on such a polygon.
    bool is_far(const Pop& pop) {
        int not_counted = 0;
        for (const auto& [x, y] : pop.pixels) {
            bool out = false;
            for (std::size_t shot = 0; shot < 2; ++shot) {
                view::Scene scene;
                scene.begin({}, shots_[shot].camera, renderer_.aspect());
                const float w = static_cast<float>(shots_[1].image.width),
                            h = static_cast<float>(shots_[1].image.height);
                const float left = scene.canvas_left(), right = scene.canvas_right();
                const view::Vec3 from = shots_[shot].camera.pos;
                const view::Vec3 to = scene.unproject({left + (static_cast<float>(x) + 0.5f) / w * (right - left),
                                                       (static_cast<float>(y) + 0.5f) / h * 240.f, 1000.f});
                out = out || hits_uncounted(from, to - from);
            }
            not_counted += out;
        }
        return not_counted * 2 <= static_cast<int>(pop.pixels.size());
    }

    bool hits_uncounted(const view::Vec3& from, const view::Vec3& way) {
        constexpr float kNear = 3000.f;
        float nearest = 1e9f;
        bool effect = false;
        const float size = length(way);
        for (const LevelInstance* level = world_.level(world_.first_level()); level;
             level = world_.level(level->next)) {
            const LevelData* data = levels(world_).data(level->self);
            if (data == nullptr || level->visible == 0) continue;
            for (const fmt::LevelCell& cell : data->geometry->file.cells) {
                const view::Vec3 origin{static_cast<float>(cell.origin_x - level->offset.x),
                                        static_cast<float>(-level->offset.y),
                                        static_cast<float>(cell.origin_z - level->offset.z)};
                for (const fmt::StaticPolygon& p : cell.polygons) {
                    if (!p.visible) continue;
                    std::array<view::Vec3, 3> c;
                    for (std::size_t i = 0; i < 3; ++i)
                        c[i] = origin + view::Vec3{static_cast<float>(p.vertices[i].x),
                                                   static_cast<float>(p.vertices[i].y),
                                                   static_cast<float>(p.vertices[i].z)};
                    const view::Vec3 a = c[1] - c[0], b = c[2] - c[0], s = from - c[0];
                    const auto cross = [](const view::Vec3& u, const view::Vec3& v) {
                        return view::Vec3{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
                    };
                    const auto dot = [](const view::Vec3& u, const view::Vec3& v) {
                        return u.x * v.x + u.y * v.y + u.z * v.z;
                    };
                    const view::Vec3 h = cross(way, b), q = cross(s, a);
                    const float det = dot(a, h);
                    if (std::abs(det) < 1e-3f) continue;
                    const float u = dot(s, h) / det, v = dot(way, q) / det, t = dot(b, q) / det;
                    if (u < 0.f || v < 0.f || u + v > 1.f || t <= 0.f || t * size > nearest) continue;
                    nearest = t * size;
                    effect = p.effect() != 0;
                }
            }
        }
        return nearest < kNear || (effect && nearest < 1e8f);
    }

    // A pop is known a picture later.
    void add(sh::frame::Image image, const view::Camera& camera, const Pop& here, bool settled, const Seen& seen) {
        std::rotate(shots_.begin(), shots_.begin() + 1, shots_.end());
        std::rotate(changes_.begin(), changes_.begin() + 1, changes_.end());
        shots_[2] = {std::move(image), camera, here, settled};
        changes_[2].compare(shots_[1].image, shots_[2].image);
        if (shots_[0].image.width == 0) return;
        Pop pop = shots_[1].at;
        if (shots_[0].settled && settled) {
            for (Pop& found : changes_[1].alone(changes_[0], changes_[2], kLeastArea))
                if (found.area > pop.area && is_far(found) && !is_near_body(found))
                    pop.area = found.area, pop.box = found.box, pop.body = found.body;
        }
        seen(pop, shots_[0].image, shots_[1].image);
    }

    view::Vec3 place() {
        const Actor* body = world_.actor(world_.player(0).actor);
        if (body == nullptr) return {};
        return {static_cast<float>(body->pos.x), static_cast<float>(body->pos.y), static_cast<float>(body->pos.z)};
    }

    float view_yaw() { return static_cast<float>(world_.system<PlayerSystem>().body(0).view_yaw); }

    // To what lies in the level to be picked up: always a place to stand.
    void go_on(int visit) {
        const LevelData* data = levels(world_).data(world_.first_level());
        if (data == nullptr || visit == 0) return;
        std::vector<Vec3i> places;
        for (const PlacementState& p : data->placements)
            if (p.kind == PlacementKind::Powerup && p.pos() != Vec3i{}) places.push_back(p.pos());
        if (places.empty()) return;
        levels(world_).set_players_to(places[static_cast<std::size_t>(visit) * 7 % places.size()], visit * 900 % 4096);
        yaw_ = heading_ = view_yaw();
    }

    // Straight on; another way when something stops him.
    void step() {
        TickInput input;
        PlayerInput& in = input.players[0];
        in.has_view = kViewFree;
        const view::Vec3 from = place();
        if (Actor* body = world_.actor(world_.player(0).actor)) body->health = 100;
        const float turn = std::clamp(view::lerp_angle(0.f, heading_ - yaw_, 1.f), -12.f, 12.f);
        yaw_ += turn;
        in.view_yaw = static_cast<s16>(std::lround(view::lerp_angle(0.f, yaw_ - view_yaw(), 1.f)));
        if (std::abs(turn) < 12.f) in.left_y = 127;
        world_.tick(input);
        const view::Vec3 way = place() - from;
        slow_ = std::hypot(way.x, way.z) < 25.f && std::abs(turn) < 12.f ? slow_ + 1 : 0;
        if (slow_ < 8) return;
        slow_ = 0;
        constexpr std::array<float, 7> kTurns{700.f, -1100.f, 1500.f, 500.f, -800.f, 2048.f, -400.f};
        heading_ = yaw_ + kTurns[static_cast<std::size_t>(turns_++ + options_.seed) % kTurns.size()];
    }

    sh::frame::Image picture(const view::Camera& camera, float alpha) {
        sh::frame::Image image;
        renderer_.capture([&](const sh::frame::Image& i) { image = i; });
        camera_ = camera;
        alpha_ = alpha;
        draw(camera, alpha);
        return image;
    }

    void draw(const view::Camera& camera, float alpha) {
        if (renderer_.begin_frame()) {
            view::FrameTime time;
            time.alpha = alpha;
            time.tick = world_.game().frame;
            time.seconds = 1.0 / (30.0 * options_.pictures_per_tick);
            scene_.begin(time, camera, renderer_.aspect());
            world_view_.draw(world_, scene_);
            if (options_.effects) effects_view_.draw(world_, scene_);
            scene_.finish_world();
            const GameState& g = world_.game();
            const auto level = [](s16 v) { return static_cast<float>(v) / 255.f; };
            renderer_.draw_scene(scene_.meshes(), scene_.mesh_camera(),
                                 {level(g.background_red), level(g.background_green), level(g.background_blue), 1.f});
        }
        renderer_.end_frame();
    }

    PopFilmOptions options_;
    sh::frame::Renderer& renderer_;
    view::TextureStore textures_;
    view::ViewServices services_;
    view::WorldView world_view_;
    view::EffectsView effects_view_;
    view::Scene scene_;
    view::Camera camera_;  // of the last picture
    float alpha_ = 1.f;
    World world_;
    struct Shot {
        sh::frame::Image image;
        view::Camera camera;
        Pop at;
        bool settled = false;
    };
    std::array<Shot, 3> shots_;
    std::array<Changes, 3> changes_;  // of each shot against the one before it
    float yaw_ = 0.f, heading_ = 0.f;
    int slow_ = 0, turns_ = 0;
};

}  // namespace blasto::test
