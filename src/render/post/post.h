// Post-processing of the finished 3D picture on its way to the window: look filters, bloom, tone mapping, FXAA, and
// brightness / contrast / saturation / gamma.
#pragma once

#include "render/gfx/target.h"

#include <array>
#include <optional>
#include <string_view>

namespace sh::post {

enum class Look : int { None, Crt, Scanlines, Vignette, ColorGrade, FilmGrain, Sharpen, Retro, Cinematic };
enum class Tonemap : int { None, Reinhard, Aces, Filmic };

struct Settings {
    Look look = Look::None;
    float look_intensity = 1.f;  // 0..1
    Tonemap tonemap = Tonemap::None;
    float tonemap_intensity = 1.f;
    bool fxaa = false;
    float bloom = 0.f;            // 0 = off; 0.3..1 usual
    float bloom_threshold = 0.8f; // light above it glows
    float grain = 1.f;
    float brightness = 1.f, contrast = 1.f, saturation = 1.f, gamma = 1.f;
    bool operator==(const Settings&) const = default;
};

// Names for the config file; nullopt for an unknown one.
std::string_view look_name(Look look);
std::optional<Look> look_from_name(std::string_view name);
std::string_view tonemap_name(Tonemap tonemap);
std::optional<Tonemap> tonemap_from_name(std::string_view name);

// Whole sets a menu offers: "original", "enhanced", "cinematic", "crt". nullopt for an unknown name.
std::optional<Settings> preset(std::string_view name);

class Pass {
public:
    explicit Pass(rhi::Device& device);
    ~Pass();
    Pass(const Pass&) = delete;
    Pass& operator=(const Pass&) = delete;

    // Draws `source` (w x h) into `rect` of `target` (RGBA8, target_w x target_h), whose other pixels stay. `time` in
    // seconds moves the film grain; `smooth` filters a source of
    // another size. Outside a render pass.
    void draw(rhi::CommandList& cmd, rhi::TextureH source, int w, int h, rhi::TextureH target, int target_w, int target_h,
              const rhi::Rect& rect, const Settings& settings, double time, bool smooth = true);

private:
    bool ensure();
    void bloom(rhi::CommandList& cmd, rhi::TextureH source, int w, int h, const Settings& settings);

    static constexpr int kBloomLevels = 5;
    rhi::Device& device_;
    rhi::ShaderH vs_, fs_, bloom_fs_;
    rhi::PipelineH pipeline_, bloom_, bloom_add_;
    rhi::BufferH triangle_;
    rhi::SamplerH linear_, nearest_;
    std::array<std::optional<gfx::Target>, kBloomLevels> levels_;
    bool failed_ = false, uploaded_ = false;
};

}  // namespace sh::post
