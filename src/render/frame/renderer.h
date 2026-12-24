// The frame: the window's device with everything that draws on it, and the order it goes in.
//
//   renderer.begin_frame();                       sizes, the command list
//   renderer.draw_scene(scene, camera, clear);    3D into the scene target (render scale, MSAA)
//   renderer.canvas() ...                         2D over the finished 3D picture, at the window's resolution
//   renderer.overlay() ...                        over the whole window in its pixels: console, developer panels
//   renderer.end_frame();                         resolve, post-processing, 2D, screenshot, present
//
// Off-screen pictures (a map, a second camera) are drawn between begin_frame() and end_frame() with draw_view() and used
// as textures by either layer.
#pragma once

#include "render/device/device_host.h"
#include "render/draw2d/canvas.h"
#include "render/frame/picture.h"
#include "render/gfx/target.h"
#include "render/gfx/textures.h"
#include "render/mesh3d/mesh3d.h"
#include "render/post/post.h"
#include "render/text/system_fonts.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace sh::frame {

struct Settings {
    float aspect = 0.f;          // of the picture; 0 = the window's
    int render_height = 0;       // lines of the 3D picture (240 = the original's); 0 = the window's times render_scale
    float render_scale = 1.f;    // 0.25..4
    int msaa = 0;                // 0, 2, 4, 8
    bool hdr = true;             // half-float scene target: light above white survives until bloom and tone mapping
    gfx::Filtering filtering = gfx::Filtering::Bilinear;
    float anisotropy = 8.f;
    bool smooth_scaling = true;  // the 3D picture is filtered when its size is not the window's
    int swap_interval = 1;       // 0 off, 1 vsync, -1 adaptive
    post::Settings post;
};

struct Image {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;  // top row first
};

struct FrameStats {
    mesh3d::Stats scene;
    rhi::ProfileStats device;
    int scene_w = 0, scene_h = 0, window_w = 0, window_h = 0;
};

// 0 = none.
struct ViewId {
    std::uint32_t value = 0;
    explicit operator bool() const { return value != 0; }
};

class Renderer {
public:
    // The units of the canvas: the original's picture.
    static constexpr float kUnitsW = 320.f, kUnitsH = 240.f;

    explicit Renderer(gpu::DeviceHost& host);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void apply(const Settings& settings) { settings_ = settings; }
    const Settings& settings() const { return settings_; }

    gfx::Textures& textures() { return textures_; }
    mesh3d::Renderer& meshes() { return meshes_; }
    text::OutlineTextFont& ui_font() { return ui_font_; }
    text::OutlineTextFont& mono_font() { return mono_font_; }
    rhi::Device& device() { return host_.device(); }
    gpu::DeviceHost& host() { return host_; }

    // Starts a frame; false when there is nothing to draw on (a minimised window): skip the draw calls then, end_frame()
    // still has to follow.
    bool begin_frame();
    const PictureRect& picture() const { return picture_; }
    float aspect() const { return picture_.aspect(); }
    int window_width() const { return window_w_; }
    int window_height() const { return window_h_; }

    // The first call of a frame clears the picture (to `clear`, or black); later ones draw over it, with the depth of the
    // first. `viewport` in fractions of the picture (x y w h), for split screens; a camera's projection needs its aspect.
    void draw_scene(const mesh3d::Scene& scene, const mesh3d::Camera& camera, std::array<float, 4> clear = {0, 0, 0, 1},
                    draw2d::Rect viewport = {0.f, 0.f, 1.f, 1.f});

    // Off-screen views. The texture keeps its id when the view changes size.
    ViewId create_view(int w, int h, int samples = 1, const char* name = "view");
    void resize_view(ViewId view, int w, int h);
    void destroy_view(ViewId view);
    gfx::TextureId view_texture(ViewId view) const;
    void draw_view(ViewId view, const mesh3d::Scene& scene, const mesh3d::Camera& camera,
                   std::optional<std::array<float, 4>> clear);

    // 320 x 240 units centred in the picture (set_units_centered); left() / right() reach the edges of a wide one.
    draw2d::Canvas& canvas() { return canvas_; }
    // The canvas becomes that of a part of the picture (fractions, as for draw_scene) or of all of it again.
    void set_canvas_part(draw2d::Rect viewport = {0.f, 0.f, 1.f, 1.f});
    draw2d::Canvas& overlay() { return overlay_; }

    void end_frame();

    // Called with the next finished frame (the window's picture with everything on it, before the overlay when `clean`).
    void capture(std::function<void(const Image&)> done, bool clean = false);
    // The same into a PNG file. The result of the write goes to the log.
    void capture_png(std::filesystem::path file, bool clean = false);

    std::uint64_t frame_number() const { return frame_; }
    double gpu_ms() const { return gpu_ms_; }  // of the last take_stats() with profiling on (Device::setProfiling)
    FrameStats take_stats();

private:
    struct View {
        std::unique_ptr<gfx::Target> target;
        gfx::TargetDesc desc;
        std::string name;
        gfx::TextureId texture;
    };
    gpu::DeviceHost& host_;
    gfx::Textures textures_;
    mesh3d::Renderer meshes_;
    text::SystemFonts system_fonts_;
    text::OutlineTextFont ui_font_, mono_font_;
    draw2d::Canvas canvas_, overlay_;
    post::Pass post_;
    gfx::Target scene_, output_;
    Settings settings_;
    std::map<std::uint32_t, View> views_;
    std::uint32_t next_view_ = 1;
    PictureRect picture_;
    int window_w_ = 0, window_h_ = 0;
    bool drawing_ = false, scene_drawn_ = false;
    std::uint64_t frame_ = 0;
    double gpu_ms_ = 0.0;
    struct Capture {
        std::function<void(const Image&)> done;
        bool clean;
    };
    std::vector<Capture> captures_;
    std::int64_t start_ = 0;
};

}  // namespace sh::frame
