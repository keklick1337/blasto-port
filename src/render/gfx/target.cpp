#include "render/gfx/target.h"

#include "engine/log/sh_log.h"

#include <algorithm>

namespace sh::gfx {

void Target::release() {
    for (rhi::TextureH* t : {&color_, &multisampled_, &depth_}) {
        if (*t) device_.destroy(*t);
        *t = {};
    }
}

bool Target::ensure(const TargetDesc& want) {
    int samples = std::clamp(want.samples, 1, static_cast<int>(std::max(1u, device_.caps().maxSamples)));
    samples = samples >= 8 ? 8 : samples >= 4 ? 4 : samples >= 2 ? 2 : 1;
    const auto format =
        want.hdr && device_.caps().floatTargets ? rhi::TextureFormat::RGBA16F : rhi::TextureFormat::RGBA8;
    if (valid() && want.width == desc_.width && want.height == desc_.height && want.samples == desc_.samples &&
        format == format_ && want.depth == desc_.depth)
        return true;
    release();
    desc_ = want;
    format_ = format;
    if (want.width <= 0 || want.height <= 0) return false;
    for (;; samples /= 2) {
        samples_ = samples;
        rhi::TextureDesc d;
        d.width = static_cast<std::uint32_t>(want.width);
        d.height = static_cast<std::uint32_t>(want.height);
        d.format = format;
        d.usage = rhi::kUsageColorTarget | rhi::kUsageSampled;
        d.name = want.name;
        auto color = device_.createTexture(d);
        if (!color) {
            SH_ERR("[GPU] target '%s' %dx%d: %s", want.name, want.width, want.height, color.error().c_str());
            return false;
        }
        color_ = color.value();
        d.samples = static_cast<std::uint32_t>(samples);
        std::string error;
        if (samples > 1) {
            d.usage = rhi::kUsageColorTarget;
            auto ms = device_.createTexture(d);
            if (ms) multisampled_ = ms.value();
            else error = ms.error();
        }
        if (want.depth && error.empty()) {
            d.usage = rhi::kUsageDepthStencilTarget;
            d.format = rhi::TextureFormat::D24S8;
            auto depth = device_.createTexture(d);
            if (depth) depth_ = depth.value();
            else error = depth.error();
        }
        if (error.empty()) return true;
        release();
        SH_WARN("[GPU] target '%s' with %d samples: %s", want.name, samples, error.c_str());
        if (samples == 1) return false;
    }
}

rhi::RenderPass* Target::begin(rhi::CommandList& cmd, std::optional<std::array<float, 4>> clear) {
    if (!valid()) return nullptr;
    rhi::RenderPassDesc d;
    d.name = desc_.name;
    d.color.texture = multisampled_ ? multisampled_ : color_;
    d.color.load = clear ? rhi::LoadOp::Clear : rhi::LoadOp::Load;
    if (clear) d.color.clear = *clear;
    d.depthStencil.texture = depth_;
    d.depthStencil.load = clear ? rhi::LoadOp::Clear : rhi::LoadOp::Load;
    d.depthStencil.store = rhi::StoreOp::Store;
    return cmd.beginRenderPass(d);
}

void Target::end(rhi::CommandList& cmd) {
    cmd.endRenderPass();
    if (multisampled_) cmd.resolveTexture(multisampled_, color_);
}

}  // namespace sh::gfx
