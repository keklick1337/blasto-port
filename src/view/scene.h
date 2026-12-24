// What everything that is drawn goes into, once per frame: the level, actors, effects, weapons and the heads-up display
// add their primitives to one Scene, and it brings them into the right order and onto the screen.
//
// World space is the original's: x right, y DOWN, z forward, integers become floats. Colours are the original's bytes:
// 128 = 1.0 on a textured primitive (up to 255 = 2.0), 255 = full on an untextured one. Texture coordinates are texels
// of the original's picture (0,0 upper left; the whole picture is 0,0 .. width,height, not width - 1).
//
// Depth. The original sorts primitives into an ordering table of 2048 slots, the port has a depth buffer. Slot n holds
// what is n * 8 units of depth away, so a routine that sorts with `(z >> 1)`, z = otz = depth / 4, and subtracts k from
// z before pulls the primitive k * 4 units towards the camera: Style::bias = k * 4.
// Polygons of the level and of rigid models the original puts 300 units further back than their depth, those of bodies
// 32 units nearer. The level is what the depth buffer goes by, so everything else is pulled: kBodiesBeforeWorld,
// kEffectsBeforeWorld. Without it hands vanish in the guns they hold, and arms and glows in the wall beside them.
// Blended primitives do not write depth and are drawn from far to near after everything opaque.
//
// The screen. The canvas of the original is 512 x 240 pixels stretched to 4:3 (a pixel is 0.625 times as wide as high),
// centre 256, 120, projection distance 240. A wider picture shows more on the left and the right: the canvas keeps its
// scale and Anchor says what a position is relative to.
#pragma once

#include "render/gfx/blend.h"
#include "render/gfx/math.h"
#include "render/mesh3d/mesh3d.h"
#include "view/texture_store.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace sh::draw2d {
class Canvas;
}

namespace blasto::view {

using sh::gfx::Blend;  // Opaque, Alpha, and the PlayStation's four: Average, Add, Subtract, AddQuarter
using sh::gfx::Vec3;

inline constexpr float kCanvasW = 512.f, kCanvasH = 240.f;
inline constexpr float kBodiesBeforeWorld = 332.f, kEffectsBeforeWorld = 300.f;  // [8007CC2C, 8007DAE8, 80088B58]
inline constexpr float kProjection = 240.f;  // the GTE's H, for x and y

struct Color {
    std::uint8_t r = 128, g = 128, b = 128;
    bool operator==(const Color&) const = default;
};
// r | g << 8 | b << 16, as the original's fields hold colours.
constexpr Color color_from_word(std::uint32_t word) {
    return {static_cast<std::uint8_t>(word), static_cast<std::uint8_t>(word >> 8), static_cast<std::uint8_t>(word >> 16)};
}
// The PlayStation's blend mode number (ABR): 0 average, 1 add, 2 subtract, 3 add a quarter.
constexpr Blend blend_from_abr(int abr) {
    return abr == 0 ? Blend::Average : abr == 1 ? Blend::Add : abr == 2 ? Blend::Subtract : Blend::AddQuarter;
}

// Time of the picture that is being drawn. The simulation runs at 30 ticks a second; a picture shows a moment between
// the previous tick and the last one.
struct FrameTime {
    float alpha = 1.f;       // 0 = the state of the previous tick, 1 = of the last one
    std::int32_t tick = 0;   // number of the last tick
    double seconds = 0.0;    // since the last picture
    // The moment in ticks, for motion that is a function of time (texture scrolling, flicker).
    double ticks() const { return static_cast<double>(tick) - 1.0 + static_cast<double>(alpha); }
};

inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline Vec3 lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
// Angles of 4096 = 360 degrees, by the shorter way.
float lerp_angle(float a, float b, float t);

// Remembers a value of the last two ticks for each key, for interpolation: call set() for every living thing after a
// tick, then finish(); draw between before() and now(). A thing that is new, or set with `jump`, does not move from its
// old place.
template <class T>
class History {
public:
    void set(std::uint64_t key, const T& value, bool jump = false) {
        auto [it, fresh] = entries_.try_emplace(key);
        Entry& e = it->second;
        e.before = fresh || jump ? value : e.now;
        e.now = value;
        e.seen = true;
    }
    void finish() {
        for (auto it = entries_.begin(); it != entries_.end();) {
            if (!it->second.seen) it = entries_.erase(it);
            else (it++)->second.seen = false;
        }
    }
    void clear() { entries_.clear(); }
    const T* before(std::uint64_t key) const { const Entry* e = find(key); return e ? &e->before : nullptr; }
    const T* now(std::uint64_t key) const { const Entry* e = find(key); return e ? &e->now : nullptr; }

private:
    struct Entry {
        T before{}, now{};
        bool seen = false;
    };
    const Entry* find(std::uint64_t key) const {
        const auto it = entries_.find(key);
        return it == entries_.end() ? nullptr : &it->second;
    }
    std::unordered_map<std::uint64_t, Entry> entries_;
};

// How a primitive is drawn.
struct Style {
    Texture texture;                // empty: only the colour
    Blend blend = Blend::Opaque;    // on a textured primitive only the texels with the STP bit blend, the rest is solid
    float bias = 0.f;               // units towards the camera, for the depth test and the order; negative: away
    float opacity = 1.f;            // of the whole primitive
    bool depth_test = true;         // false: over the world, whatever is in front (markers, glows)
    bool far_fade = false;          // goes with the far end of the level (sh::mesh3d::FarFade)
    bool fog = false;               // fades into the level's fog like its polygons
    bool all_texels_blend = false;  // ignores the STP bits: the whole picture blends
};

struct WorldVertex {
    Vec3 pos;
    float u = 0.f, v = 0.f;
    Color color;
};

// A point of the canvas with the depth it lies at (eye z in world units, > 0).
struct ScreenPoint {
    float x = 0.f, y = 0.f;  // of the 4:3 canvas: x is outside 0..512 at the sides of a wider picture
    float depth = 0.f;
};
struct ScreenVertex {
    ScreenPoint at;
    float u = 0.f, v = 0.f;
    Color color;
};

struct TexelRect {
    float u0 = 0.f, v0 = 0.f, u1 = 0.f, v1 = 0.f;  // all zero: the whole picture
};

// A picture that faces the camera. Its size on the canvas is `half_width * 240 / depth` by `half_height * 240 / depth`
// pixels to each side of the centre, as the original's routines work it out: because the canvas has narrow pixels,
// equal numbers give a picture 0.625 times as wide as high.
struct Billboard {
    Vec3 pos;
    float half_width = 0.f, half_height = 0.f;
    TexelRect texels;
    Color color;
    float angle = 0.f;       // 4096 = 360 degrees, clockwise on the canvas (in its pixels, so it is not a rigid turn)
    float offset_y = 0.f;    // of the centre, in half heights, down: -1 = the point is the middle of the lower edge
};

enum class Anchor : std::uint8_t {
    Center,   // the 4:3 canvas in the middle of the picture
    Left,     // x = 0 is the picture's left edge
    Right,    // x = 512 is the picture's right edge
    Stretch,  // 0..512 is the whole width
};

// Drawn over the finished world, on the canvas. Same `order` (the original's slot of the ordering table: a higher number
// lies further back): in the order they are added, the last on top.
struct ScreenStyle {
    Texture texture;
    Blend blend = Blend::Opaque;
    int order = 4;
    Anchor anchor = Anchor::Center;
    float opacity = 1.f;
    bool all_texels_blend = false;
    bool smooth = true;  // false: never filtered (small fonts)
};

struct CanvasVertex {
    float x = 0.f, y = 0.f;
    float u = 0.f, v = 0.f;
    Color color;
};

struct ScreenSprite {
    float x = 0.f, y = 0.f, width = 0.f, height = 0.f;
    TexelRect texels;
    Color color;
    float angle = 0.f;                    // 4096 = 360 degrees, clockwise as seen (rigid on the 4:3 screen)
    std::optional<std::array<float, 2>> pivot;  // of the turn, from x, y; unset: the centre
};

// The eye, in world space. angles as the original's camera: pitch, yaw, roll, 4096 = 360 degrees.
struct Camera {
    Vec3 pos;
    Vec3 angles;
    Vec3 scale{1.f, 1.f, 1.f};  // PlayerState::view_scale / 4096
    float projection = kProjection;
    // How much of `projection` is the player's choice (field of view, zoom) and not the game's: what the original draws
    // in a size of its own grows with it, what it puts in front of the eye does not.
    float enlarged = 1.f;
};

// Whether the camera was put somewhere else in the last of two ticks instead of moving there: a cut is not smoothed. A
// camera that is already fast (a fall, the rocket) may take steps as large as before. `after_cut`: the step before was
// one, which a second one follows only over a great distance.
bool is_cut(const Camera& older, const Camera& before, const Camera& now, bool after_cut);

class Scene {
public:
    Scene();
    ~Scene();
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // --- the frame -------------------------------------------------------------------------------------------------
    // Called by the view before the parts draw. `aspect` is width / height of the picture.
    void begin(const FrameTime& time, const Camera& camera, float aspect);
    const FrameTime& time() const { return time_; }
    float alpha() const { return time_.alpha; }

    const Camera& camera() const { return camera_; }   // interpolated, what the picture is drawn from
    Vec3 to_eye(Vec3 world) const;                      // x right, y down, z depth, scaled like the original's
    float depth(Vec3 world) const { return to_eye(world).z; }
    Vec3 from_eye(Vec3 eye) const;
    // Nearer than half of the projection distance the console's division gives up: things keep the size they have there.
    // For what is placed in front of the eye that near.
    Vec3 with_console_limit(Vec3 eye) const {
        const float limit = camera_.projection / camera_.enlarged * 0.5f;
        const float size = (eye.z >= limit ? 1.f : eye.z / limit) / camera_.enlarged;
        return {eye.x * size, eye.y * size, eye.z};
    }
    Vec3 eye_right() const;                             // directions in world space
    Vec3 eye_down() const;
    Vec3 eye_forward() const;
    // Null when the point is behind the near plane (the original's limit is depth 120).
    std::optional<ScreenPoint> project(Vec3 world) const;
    Vec3 unproject(const ScreenPoint& point) const { return from_eye({(point.x - 256.f) * point.depth / camera_.projection,
                                                                      (point.y - 120.f) * point.depth / camera_.projection, point.depth}); }
    // Canvas x of the picture's edges: 0 and 512 at 4:3, for example -85.3 and 597.3 at 16:9.
    float canvas_left() const { return 256.f - canvas_half_width_; }
    float canvas_right() const { return 256.f + canvas_half_width_; }

    // --- in the world ---------------------------------------------------------------------------------------------
    // Both sides are visible. Quads: upper left, upper right, lower left, lower right, like the console's.
    void triangle(const std::array<WorldVertex, 3>& corners, const Style& style) { triangles(corners, style); }
    void triangles(std::span<const WorldVertex> corners, const Style& style);
    void quad(const std::array<WorldVertex, 4>& corners, const Style& style);
    // `width` in canvas lines (1 = a line of the console), at least one pixel of the picture.
    void line(Vec3 from, Vec3 to, float width, Color from_color, Color to_color, const Style& style);
    void billboard(const Billboard& billboard, const Style& style);
    // Shapes worked out on the canvas but lying in the world (ribbons, bolts, lock markers): each corner has the depth it
    // is tested at.
    void projected_triangles(std::span<const ScreenVertex> corners, const Style& style);
    void projected_quad(const std::array<ScreenVertex, 4>& corners, const Style& style);

    // --- on the screen --------------------------------------------------------------------------------------------
    void screen_sprite(const ScreenSprite& sprite, const ScreenStyle& style);
    void screen_quad(const std::array<CanvasVertex, 4>& corners, const ScreenStyle& style);
    void screen_triangles(std::span<const CanvasVertex> corners, const ScreenStyle& style);
    void screen_rect(float x, float y, float width, float height, Color color, const ScreenStyle& style);
    void screen_line(float x0, float y0, float x1, float y1, float width, Color color, const ScreenStyle& style);
    // The whole picture in one colour, whatever its width. On the console: a tile of 512 x 240.
    void screen_fill(Color color, Blend blend, int order = 4, float opacity = 1.f);

    // --- for the parts of src/view that draw meshes ------------------------------------------------------------------
    sh::mesh3d::Scene& meshes() { return meshes_; }
    const sh::mesh3d::Camera& mesh_camera() const { return mesh_camera_; }
    const sh::gfx::Mat4& eye_to_world() const { return from_eye_; }
    const sh::gfx::Mat4& world_to_eye() const { return to_eye_; }
    // The same without the place of the eye: for vertices of Layer::Background, which stay around the camera.
    sh::gfx::Mat4 eye_turn() const;

    // --- output -----------------------------------------------------------------------------------------------------
    // Sorts the primitives of the world into meshes(); once, after all parts have drawn.
    void finish_world();
    void draw_screen(sh::draw2d::Canvas& canvas) const;
    std::size_t primitive_count() const { return primitives_.size() + screen_.size(); }

private:
    struct Primitive {
        std::uint32_t first = 0, count = 0;  // corners in vertices_
        float depth = 0.f;                   // of the centre, bias applied
        std::uint32_t style = 0;
    };
    struct ScreenPrimitive {
        std::uint32_t first = 0, count = 0;
        ScreenStyle style;
    };
    void add_eye(std::span<const sh::mesh3d::Vertex> corners, const Style& style);
    std::uint32_t style_index(const Style& style);

    FrameTime time_;
    Camera camera_;
    float canvas_half_width_ = 256.f;
    sh::gfx::Mat4 to_eye_, from_eye_;  // y down, z forward
    sh::mesh3d::Camera mesh_camera_;
    sh::mesh3d::Scene meshes_;
    std::vector<sh::mesh3d::Vertex> vertices_;  // eye space, y down
    std::vector<Primitive> primitives_;
    std::vector<Style> styles_;
    std::vector<CanvasVertex> canvas_vertices_;
    std::vector<ScreenPrimitive> screen_;
};

}  // namespace blasto::view
