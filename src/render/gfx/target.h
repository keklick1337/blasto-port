// A place to draw a scene into: colour (with MSAA resolved on end) and depth. The main view and every off-screen
// picture (a map, a monitor, a picture in picture) are one of these.
#pragma once

#include "render/rhi/rhi.h"

#include <array>
#include <optional>

namespace sh::gfx {

struct TargetDesc {
    int width = 0, height = 0;
    int samples = 1;      // rounded down to what the device has
    bool hdr = false;     // RGBA16F where the device has float targets
    bool depth = true;
    const char* name = "target";
};

class Target {
public:
    explicit Target(rhi::Device& device) : device_(device) {}
    ~Target() { release(); }
    Target(const Target&) = delete;
    Target& operator=(const Target&) = delete;

    // Makes the textures anew when the description differs. False (logged) when the device refuses; MSAA is given up
    // before the target is.
    bool ensure(const TargetDesc& desc);
    void release();
    bool valid() const { return static_cast<bool>(color_); }

    int width() const { return desc_.width; }
    int height() const { return desc_.height; }
    int samples() const { return samples_; }
    rhi::TextureFormat format() const { return format_; }
    bool has_depth() const { return static_cast<bool>(depth_); }
    rhi::TextureH color() const { return color_; }  // single-sample: sample it, blit it, read it back

    // `clear` unset keeps the picture (and the depth) of the pass before. end() resolves the samples.
    rhi::RenderPass* begin(rhi::CommandList& cmd, std::optional<std::array<float, 4>> clear);
    void end(rhi::CommandList& cmd);

private:
    rhi::Device& device_;
    TargetDesc desc_;
    int samples_ = 1;
    rhi::TextureFormat format_ = rhi::TextureFormat::RGBA8;
    rhi::TextureH color_, multisampled_, depth_;
};

}  // namespace sh::gfx
