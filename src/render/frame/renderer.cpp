#include "render/frame/renderer.h"

#include "engine/log/sh_log.h"
#include "formats/common/real_number.h"
#include "formats/png/sh_png.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <cmath>
#include <fstream>

namespace sh::frame {

float parse_aspect(std::string_view text) {
    const auto number = [](std::string_view s) {
        float v = 0.f;
        return parse_real(s, v) && v > 0.f ? v : 0.f;
    };
    const std::size_t colon = text.find(':');
    float a = 0.f;
    if (colon == std::string_view::npos) {
        a = number(text);
    } else {
        const float w = number(text.substr(0, colon)), h = number(text.substr(colon + 1));
        a = w > 0.f && h > 0.f ? w / h : 0.f;
    }
    return a >= 0.5f && a <= 5.f ? a : 0.f;
}

Renderer::Renderer(gpu::DeviceHost& host)
    : host_(host),
      textures_(host.device()),
      meshes_(host.device(), textures_),
      ui_font_(textures_),
      mono_font_(textures_),
      canvas_(host.device(), textures_),
      overlay_(host.device(), textures_),
      post_(host.device()),
      scene_(host.device()),
      output_(host.device()),
      start_(static_cast<std::int64_t>(SDL_GetTicksNS())) {
    const auto ui = text::builtin_ui_font(), mono = text::builtin_mono_font();
    ui_font_.add_face({ui.begin(), ui.end()});
    for (const text::LanguageFont& font : text::builtin_language_fonts())
        ui_font_.add_face({font.bytes.begin(), font.bytes.end()}, std::string(font.language));
    ui_font_.set_finder([this](char32_t cp) { return system_fonts_.find(cp); });
    mono_font_.add_face({mono.begin(), mono.end()});
    mono_font_.add_face({ui.begin(), ui.end()});
}

Renderer::~Renderer() {
    host_.device().waitIdle();
    views_.clear();
}

bool Renderer::begin_frame() {
    scene_drawn_ = false;
    host_.set_swap_interval(settings_.swap_interval);
    textures_.set_filtering(settings_.filtering, settings_.anisotropy);
    host_.drawable_size(&window_w_, &window_h_);
    drawing_ = window_w_ > 0 && window_h_ > 0 &&
               output_.ensure({.width = window_w_, .height = window_h_, .depth = false, .name = "output"});
    if (!drawing_) window_w_ = window_h_ = 0;
    picture_ = fit_picture(window_w_, window_h_, settings_.aspect);
    const draw2d::Rect picture{static_cast<float>(picture_.x), static_cast<float>(picture_.y),
                               static_cast<float>(picture_.w), static_cast<float>(picture_.h)};
    canvas_.begin(window_w_, window_h_, picture, kUnitsW, kUnitsH);
    if (drawing_) canvas_.set_units_centered(kUnitsW, kUnitsH);
    overlay_.begin(window_w_, window_h_, {0.f, 0.f, static_cast<float>(window_w_), static_cast<float>(window_h_)},
                   static_cast<float>(window_w_), static_cast<float>(window_h_));
    return drawing_;
}

void Renderer::set_canvas_part(draw2d::Rect viewport) {
    if (!drawing_) return;
    const float w = static_cast<float>(picture_.w), h = static_cast<float>(picture_.h);
    canvas_.set_picture({static_cast<float>(picture_.x) + viewport.x * w, static_cast<float>(picture_.y) + viewport.y * h,
                         viewport.w * w, viewport.h * h});
    canvas_.set_units_centered(kUnitsW, kUnitsH);
}

void Renderer::draw_scene(const mesh3d::Scene& scene, const mesh3d::Camera& camera, std::array<float, 4> clear,
                          draw2d::Rect viewport) {
    if (!drawing_ || picture_.w <= 0 || picture_.h <= 0) return;
    if (!scene_drawn_) {
        const float lines = settings_.render_height > 0 ? static_cast<float>(settings_.render_height)
                                                        : static_cast<float>(picture_.h) * settings_.render_scale;
        const float k = std::clamp(lines / static_cast<float>(picture_.h), 0.05f, 4.f);
        const auto most = static_cast<int>(host_.device().caps().maxTextureSize ? host_.device().caps().maxTextureSize : 16384);
        gfx::TargetDesc d;
        d.width = std::clamp(static_cast<int>(std::lround(static_cast<float>(picture_.w) * k)), 1, most);
        d.height = std::clamp(static_cast<int>(std::lround(static_cast<float>(picture_.h) * k)), 1, most);
        d.samples = std::max(1, settings_.msaa);
        d.hdr = settings_.hdr;
        d.name = "scene";
        if (!scene_.ensure(d)) return;
    }
    const float w = static_cast<float>(scene_.width()), h = static_cast<float>(scene_.height());
    const int x0 = static_cast<int>(std::lround(viewport.x * w)), y0 = static_cast<int>(std::lround(viewport.y * h));
    const rhi::Rect rect{x0, y0, static_cast<int>(std::lround((viewport.x + viewport.w) * w)) - x0,
                         static_cast<int>(std::lround((viewport.y + viewport.h) * h)) - y0};
    rhi::CommandList& cmd = host_.frame();
    textures_.flush(cmd);
    meshes_.draw(cmd, scene_, camera, scene, scene_drawn_ ? std::nullopt : std::optional(clear), rect);
    scene_drawn_ = true;
}

ViewId Renderer::create_view(int w, int h, int samples, const char* name) {
    const ViewId id{next_view_++};
    View v;
    v.name = name;
    v.desc.width = w;
    v.desc.height = h;
    v.desc.samples = samples;
    v.target = std::make_unique<gfx::Target>(host_.device());
    View& kept = views_[id.value] = std::move(v);
    kept.desc.name = kept.name.c_str();
    if (!kept.target->ensure(kept.desc)) {
        views_.erase(id.value);
        return {};
    }
    kept.texture = textures_.adopt(kept.target->color(), w, h, {.wrap_u = gfx::Wrap::Clamp, .wrap_v = gfx::Wrap::Clamp});
    return id;
}

void Renderer::resize_view(ViewId id, int w, int h) {
    const auto it = views_.find(id.value);
    if (it == views_.end() || (it->second.desc.width == w && it->second.desc.height == h)) return;
    View& v = it->second;
    v.desc.width = w;
    v.desc.height = h;
    if (v.target->ensure(v.desc)) textures_.readopt(v.texture, v.target->color(), w, h);
}

void Renderer::destroy_view(ViewId id) {
    const auto it = views_.find(id.value);
    if (it == views_.end()) return;
    textures_.destroy(it->second.texture);
    textures_.collect();
    views_.erase(it);
}

gfx::TextureId Renderer::view_texture(ViewId id) const {
    const auto it = views_.find(id.value);
    return it == views_.end() ? gfx::TextureId{} : it->second.texture;
}

void Renderer::draw_view(ViewId id, const mesh3d::Scene& scene, const mesh3d::Camera& camera,
                         std::optional<std::array<float, 4>> clear) {
    const auto it = views_.find(id.value);
    if (it == views_.end() || !drawing_) return;
    rhi::CommandList& cmd = host_.frame();
    textures_.flush(cmd);
    meshes_.draw(cmd, *it->second.target, camera, scene, clear);
}

void Renderer::end_frame() {
    ++frame_;
    if (!drawing_) {
        host_.submit();
        return;
    }
    rhi::CommandList& cmd = host_.frame();
    textures_.flush(cmd);
    if (output_.begin(cmd, std::array<float, 4>{0.f, 0.f, 0.f, 1.f})) output_.end(cmd);
    if (scene_drawn_) {
        const double seconds = static_cast<double>(static_cast<std::int64_t>(SDL_GetTicksNS()) - start_) * 1e-9;
        const rhi::Rect to{picture_.x, picture_.y, picture_.w, picture_.h};
        post_.draw(cmd, scene_.color(), scene_.width(), scene_.height(), output_.color(), window_w_, window_h_, to,
                   settings_.post, seconds, settings_.smooth_scaling);
    }
    canvas_.record(cmd, output_.color(), "canvas");

    const auto wants = [this](bool clean) {
        return std::any_of(captures_.begin(), captures_.end(), [clean](const Capture& c) { return c.clean == clean; });
    };
    gfx::Target clean(host_.device());
    const rhi::Rect all{0, 0, window_w_, window_h_};
    const bool has_clean =
        wants(true) && clean.ensure({.width = window_w_, .height = window_h_, .depth = false, .name = "capture"});
    if (has_clean) cmd.copyTexture(output_.color(), all, clean.color(), 0, 0);
    overlay_.record(cmd, output_.color(), "overlay");

    std::uint32_t sw = 0, sh = 0;
    if (const rhi::TextureH window = cmd.acquireSwapchainTexture(&sw, &sh); window && sw > 0 && sh > 0)
        cmd.blitTexture(output_.color(), all, window, {0, 0, static_cast<int>(sw), static_cast<int>(sh)}, rhi::Filter::Linear);
    host_.submit();
    textures_.collect();

    if (!captures_.empty()) {
        std::vector<Capture> captures;
        captures.swap(captures_);
        for (const Capture& c : captures) {
            Image image;
            image.width = window_w_;
            image.height = window_h_;
            image.rgba.resize(static_cast<std::size_t>(window_w_) * static_cast<std::size_t>(window_h_) * 4);
            const auto r = host_.device().readback(c.clean && has_clean ? clean.color() : output_.color(), all,
                                                   std::as_writable_bytes(std::span(image.rgba)));
            if (!r) {
                SH_WARN("[CAPTURE] %s", r.error().c_str());
                continue;
            }
            for (std::size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = 255;
            c.done(image);
        }
    }
}

void Renderer::capture(std::function<void(const Image&)> done, bool clean) { captures_.push_back({std::move(done), clean}); }

void Renderer::capture_png(std::filesystem::path file, bool clean) {
    capture(
        [file = std::move(file)](const Image& image) {
            png::Image out;
            out.width = static_cast<std::uint32_t>(image.width);
            out.height = static_cast<std::uint32_t>(image.height);
            out.color_type = png::ColorType::Rgba;
            out.pixels = image.rgba;
            const auto bytes = png::encode(out, 6);
            if (!bytes) {
                SH_WARN("[CAPTURE] %s", bytes.error().c_str());
                return;
            }
            std::error_code ec;
            if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(), ec);
            std::ofstream f(file, std::ios::binary);
            f.write(reinterpret_cast<const char*>(bytes.value().data()), static_cast<std::streamsize>(bytes.value().size()));
            if (f.flush()) SH_LOG("[CAPTURE] %s (%dx%d)", file.string().c_str(), image.width, image.height);
            else SH_WARN("[CAPTURE] cannot write %s", file.string().c_str());
        },
        clean);
}

FrameStats Renderer::take_stats() {
    FrameStats s;
    s.scene = meshes_.take_stats();
    s.device = host_.device().takeProfileStats();
    if (s.device.gpuMs >= 0.0) gpu_ms_ = s.device.gpuMs;
    s.scene_w = scene_.width();
    s.scene_h = scene_.height();
    s.window_w = window_w_;
    s.window_h = window_h_;
    return s;
}

}  // namespace sh::frame
