// The 2D layer: rectangles, sprites, lines and text in a virtual coordinate system laid over the picture.
//
// begin() says where the picture is on the target and how many units it is wide and high: with 320 x 240 units the
// original's coordinates work at every window size. Everything is queued in order and drawn over the target by
// record(). Colours are straight (not premultiplied) 0..1; above 1 brightens a texture.
#pragma once

#include "render/gfx/blend.h"
#include "render/gfx/target.h"
#include "render/gfx/textures.h"
#include "render/text/font.h"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace sh::draw2d {

struct Color {
    float r = 1.f, g = 1.f, b = 1.f, a = 1.f;
    // PlayStation texture shading: 128 = the texture's own brightness.
    static constexpr Color ps1(int r, int g, int b) {
        return {static_cast<float>(r) / 128.f, static_cast<float>(g) / 128.f, static_cast<float>(b) / 128.f, 1.f};
    }
    static constexpr Color rgb(std::uint32_t hex, float a = 1.f) {
        return {static_cast<float>(hex >> 16 & 255) / 255.f, static_cast<float>(hex >> 8 & 255) / 255.f,
                static_cast<float>(hex & 255) / 255.f, a};
    }
    Color faded(float k) const { return {r, g, b, a * k}; }
};

struct Rect {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

struct Point {
    float x = 0.f, y = 0.f, u = 0.f, v = 0.f;
    Color color;
};

// How a sprite is put on the picture.
struct SpriteOptions {
    Color color;
    gfx::Blend blend = gfx::Blend::Alpha;
    bool texel_blend = false;    // texel alpha 128 blends, 255 is opaque (Material::texel_blend of mesh3d)
    bool flip_x = false, flip_y = false;
    float rotation = 0.f;        // radians, clockwise, about the centre
    bool opaque = false;         // the texture's alpha is not read (movies, off-screen pictures)
    std::optional<gfx::Filtering> filtering;
};

enum class Align : std::uint8_t { Left, Center, Right };

struct TextStyle {
    float size = 12.f;           // line height in units
    Color color;
    Align align = Align::Left;   // x is the left edge, the centre or the right edge
    float wrap = 0.f;            // units; lines break at spaces before they are wider. 0: only at '\n'
    float line_spacing = 1.f;
    Color shadow{0.f, 0.f, 0.f, 0.f};  // drawn when its alpha is not 0
    float shadow_offset = 1.f;         // units, down and to the right
    gfx::Blend blend = gfx::Blend::Alpha;
};

class Canvas {
public:
    Canvas(rhi::Device& device, gfx::Textures& textures);
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    // Drops what was queued. `picture` in pixels of the target. Units are square when the picture has their aspect.
    void begin(int target_w, int target_h, const Rect& picture, float units_w, float units_h);
    // Another coordinate system for what follows, over the same picture: `units_h` units high; the original width
    // `units_w` is centred, so positions keep their place in a wider picture. left() and right() are its edges then.
    void set_units_centered(float units_w, float units_h);
    // Another picture for what follows, a part of the first one: nothing is drawn outside of it. Its units have to be
    // set again. Not within push_clip().
    void set_picture(const Rect& picture);
    float left() const { return -origin_x_; }
    float right() const { return picture_.w / scale_x_ - origin_x_; }
    float height() const { return picture_.h / scale_y_; }
    float pixel_scale() const { return scale_y_; }  // target pixels per unit
    const Rect& picture() const { return picture_; }
    // Target pixels to units (the mouse).
    std::array<float, 2> to_units(float px, float py) const {
        return {(px - picture_.x) / scale_x_ - origin_x_, (py - picture_.y) / scale_y_};
    }

    void rect(const Rect& r, const Color& color, gfx::Blend blend = gfx::Blend::Alpha);
    void frame(const Rect& r, float width, const Color& color);  // the outline, inside the rectangle
    void gradient(const Rect& r, const Color& top, const Color& bottom, gfx::Blend blend = gfx::Blend::Alpha);
    void line(float x0, float y0, float x1, float y1, float width, const Color& color,
              gfx::Blend blend = gfx::Blend::Alpha);
    // `source` in texels; empty = the whole texture.
    void sprite(gfx::TextureId texture, const Rect& to, const Rect& source = {}, const SpriteOptions& options = {});
    // Free quads and triangles: uv 0..1. The quad's corners go upper left, upper right, lower left, lower right.
    void quad(gfx::TextureId texture, const std::array<Point, 4>& corners, const SpriteOptions& options = {});
    void triangles(gfx::TextureId texture, std::span<const Point> points, const SpriteOptions& options = {});
    // The whole picture in one colour (fades, flashes).
    void fill(const Color& color, gfx::Blend blend = gfx::Blend::Alpha);

    // Returns the height of the drawn lines.
    float text(text::Font& font, float x, float y, std::string_view utf8, const TextStyle& style = {});
    std::array<float, 2> measure(text::Font& font, std::string_view utf8, const TextStyle& style = {}) const;
    std::vector<std::string> wrap(text::Font& font, std::string_view utf8, const TextStyle& style) const;

    // Clips what follows to the rectangle (and to the ones pushed before) until pop_clip().
    void push_clip(const Rect& r);
    void pop_clip();

    bool empty() const { return batches_.empty(); }
    // Draws the queue over `target` (its size is begin()'s). Outside a render pass.
    void record(rhi::CommandList& cmd, rhi::TextureH target, const char* pass_name = "canvas");

private:
    struct Vertex {
        float x, y, u, v;
        float color[4];
    };
    struct Batch {
        gfx::TextureId texture;
        std::optional<gfx::Filtering> filtering;
        gfx::Blend blend;
        bool texel_blend, opaque;
        rhi::Rect scissor;
        std::uint32_t first, count;
        bool same_state(const Batch& o) const {
            return texture == o.texture && filtering == o.filtering && blend == o.blend &&
                   texel_blend == o.texel_blend && opaque == o.opaque && scissor.x == o.scissor.x &&
                   scissor.y == o.scissor.y && scissor.w == o.scissor.w && scissor.h == o.scissor.h;
        }
    };
    void push(gfx::TextureId texture, std::span<const Vertex> vertices, const SpriteOptions& options);
    Vertex vertex(float x, float y, float u, float v, const Color& c) const;
    bool ensure_pipelines();
    float line_width(text::Font& font, std::string_view line, float size) const;

    rhi::Device& device_;
    gfx::Textures& textures_;
    int target_w_ = 0, target_h_ = 0;
    Rect picture_;
    float scale_x_ = 1.f, scale_y_ = 1.f, origin_x_ = 0.f;
    std::vector<rhi::Rect> clips_;
    std::vector<Vertex> vertices_;
    std::vector<Batch> batches_;
    rhi::ShaderH vs_, fs_;
    std::array<rhi::PipelineH, 3> pipelines_{};  // opaque, blended, subtract
    rhi::BufferH buffer_;
    std::uint32_t buffer_size_ = 0;
    bool failed_ = false;
};

}  // namespace sh::draw2d
