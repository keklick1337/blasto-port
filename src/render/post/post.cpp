#include "render/post/post.h"

#include "engine/log/sh_log.h"
#include "render/rhi/shaders/embedded.h"

#include <algorithm>
#include <cmath>

namespace sh::post {

namespace {

constexpr std::array<std::string_view, 9> kLooks{"none",  "crt",     "scanlines", "vignette", "grade",
                                                 "grain", "sharpen", "retro",     "cinematic"};
constexpr std::array<std::string_view, 4> kTonemaps{"none", "reinhard", "aces", "filmic"};

struct PostBlock {
    float mode[4], mix[4], adjust[4], texel[4], grain[4];
};
struct BloomBlock {
    float p[4], texel[4];
};
template <class T>
std::span<const std::byte> bytes_of(const T& v) {
    return std::as_bytes(std::span(&v, 1));
}

}  // namespace

std::string_view look_name(Look l) { return kLooks[static_cast<std::size_t>(l)]; }
std::string_view tonemap_name(Tonemap t) { return kTonemaps[static_cast<std::size_t>(t)]; }
std::optional<Look> look_from_name(std::string_view name) {
    const auto it = std::find(kLooks.begin(), kLooks.end(), name);
    if (it == kLooks.end()) return std::nullopt;
    return static_cast<Look>(it - kLooks.begin());
}
std::optional<Tonemap> tonemap_from_name(std::string_view name) {
    const auto it = std::find(kTonemaps.begin(), kTonemaps.end(), name);
    if (it == kTonemaps.end()) return std::nullopt;
    return static_cast<Tonemap>(it - kTonemaps.begin());
}

std::optional<Settings> preset(std::string_view name) {
    Settings s;
    if (name == "original") return s;
    if (name == "enhanced") {
        s.bloom = 0.35f;
        s.fxaa = true;
        s.saturation = 1.08f;
        return s;
    }
    if (name == "cinematic") {
        s.look = Look::Cinematic;
        s.look_intensity = 0.7f;
        s.bloom = 0.45f;
        s.fxaa = true;
        return s;
    }
    if (name == "crt") {
        s.look = Look::Crt;
        return s;
    }
    return std::nullopt;
}

Pass::Pass(rhi::Device& device) : device_(device) {}

Pass::~Pass() {
    for (const rhi::PipelineH p : {pipeline_, bloom_, bloom_add_})
        if (p) device_.destroy(p);
    for (const rhi::ShaderH s : {vs_, fs_, bloom_fs_})
        if (s) device_.destroy(s);
    if (triangle_) device_.destroy(triangle_);
    if (linear_) device_.destroy(linear_);
    if (nearest_) device_.destroy(nearest_);
}

bool Pass::ensure() {
    if (pipeline_) return true;
    if (failed_) return false;
    failed_ = true;
    static constexpr std::string_view kPost[] = {"PostFs"}, kBloom[] = {"BloomFs"}, kPostSamplers[] = {"s_scene", "s_bloom"},
                                      kBloomSamplers[] = {"s_src"};
    const auto shader = [this](rhi::ShaderStage stage, rhi::embedded::Shader s, std::string_view name,
                               std::span<const std::string_view> samplers, std::span<const std::string_view> blocks) {
        auto made = device_.createShader({.stage = stage, .glsl = s.glsl, .spirv = s.spirv, .samplerNames = samplers,
                                          .uniformBlockNames = blocks, .name = name});
        if (!made) SH_ERR("[POST] %s", made.error().c_str());
        return made ? made.value() : rhi::ShaderH{};
    };
    vs_ = shader(rhi::ShaderStage::Vertex, rhi::embedded::postVert(), "post.vert", {}, {});
    fs_ = shader(rhi::ShaderStage::Fragment, rhi::embedded::postFrag(), "post.frag", kPostSamplers, kPost);
    bloom_fs_ = shader(rhi::ShaderStage::Fragment, rhi::embedded::bloomFrag(), "bloom.frag", kBloomSamplers, kBloom);
    if (!vs_ || !fs_ || !bloom_fs_) return false;
    static constexpr rhi::VertexAttribute kAttributes[] = {{0, rhi::VertexFormat::Float2, 0}};
    rhi::PipelineDesc d;
    d.vertexShader = vs_;
    d.vertexLayout = {8, kAttributes};
    const auto pipeline = [&](rhi::ShaderH fs, bool add, rhi::TextureFormat format) {
        d.fragmentShader = fs;
        d.colorFormat = format;
        d.blend = {};
        if (add) {
            d.blend.enable = true;
            d.blend.dstColor = d.blend.dstAlpha = rhi::BlendFactor::One;
        }
        d.name = "post";
        auto made = device_.createPipeline(d);
        if (!made) SH_ERR("[POST] pipeline: %s", made.error().c_str());
        return made ? made.value() : rhi::PipelineH{};
    };
    const auto glow = device_.caps().floatTargets ? rhi::TextureFormat::RGBA16F : rhi::TextureFormat::RGBA8;
    bloom_ = pipeline(bloom_fs_, false, glow);
    bloom_add_ = pipeline(bloom_fs_, true, glow);
    rhi::SamplerDesc s;
    if (auto made = device_.createSampler(s)) nearest_ = made.value();
    s.minFilter = s.magFilter = rhi::Filter::Linear;
    if (auto made = device_.createSampler(s)) linear_ = made.value();
    if (auto made = device_.createBuffer({rhi::BufferUsage::Vertex, 24, "screen triangle"})) triangle_ = made.value();
    if (!bloom_ || !bloom_add_ || !nearest_ || !linear_ || !triangle_) return false;
    pipeline_ = pipeline(fs_, false, rhi::TextureFormat::RGBA8);
    failed_ = !pipeline_;
    return !failed_;
}

void Pass::bloom(rhi::CommandList& cmd, rhi::TextureH source, int w, int h, const Settings& settings) {
    const float flip = device_.backend() == rhi::Backend::Gl33 ? 0.f : 1.f;
    int lw = w, lh = h;
    for (auto& level : levels_) {
        lw = std::max(1, lw / 2);
        lh = std::max(1, lh / 2);
        if (!level) level.emplace(device_);
        if (!level->ensure({.width = lw, .height = lh, .hdr = true, .depth = false, .name = "bloom"})) return;
    }
    const auto step = [&](rhi::TextureH from, int fw, int fh, gfx::Target& to, bool add, float mode) {
        rhi::RenderPass* pass = to.begin(cmd, add ? std::nullopt : std::optional(std::array<float, 4>{}));
        if (!pass) return;
        pass->bindPipeline(add ? bloom_add_ : bloom_);
        pass->bindVertexBuffer(triangle_, 0);
        pass->setViewport({0.f, 0.f, static_cast<float>(to.width()), static_cast<float>(to.height()), 0.f, 1.f});
        const BloomBlock b{{mode, settings.bloom_threshold, flip, 0.f},
                           {1.f / static_cast<float>(fw), 1.f / static_cast<float>(fh), 0.f, 0.f}};
        pass->bindSampler(rhi::ShaderStage::Fragment, 0, from, linear_);
        pass->pushUniforms(rhi::ShaderStage::Fragment, 0, bytes_of(b));
        pass->draw(3, 0);
        to.end(cmd);
    };
    step(source, w, h, *levels_[0], false, 0.f);
    for (std::size_t i = 1; i < levels_.size(); ++i)
        step(levels_[i - 1]->color(), levels_[i - 1]->width(), levels_[i - 1]->height(), *levels_[i], false, 1.f);
    for (std::size_t i = levels_.size() - 1; i > 0; --i)
        step(levels_[i]->color(), levels_[i]->width(), levels_[i]->height(), *levels_[i - 1], true, 2.f);
}

void Pass::draw(rhi::CommandList& cmd, rhi::TextureH source, int w, int h, rhi::TextureH target, int target_w,
                int target_h, const rhi::Rect& rect, const Settings& s, double time, bool smooth) {
    if (!source || !target || !ensure()) return;
    if (!uploaded_) {
        constexpr float kTriangle[6] = {-1.f, -1.f, 3.f, -1.f, -1.f, 3.f};
        cmd.uploadBuffer(triangle_, 0, std::as_bytes(std::span(kTriangle)));
        uploaded_ = true;
    }
    if (s.bloom > 0.f) bloom(cmd, source, w, h, s);

    rhi::RenderPassDesc d;
    d.name = "post";
    d.color.texture = target;
    d.color.load = rhi::LoadOp::Load;
    rhi::RenderPass* pass = cmd.beginRenderPass(d);
    if (!pass) return;
    pass->bindPipeline(pipeline_);
    pass->bindVertexBuffer(triangle_, 0);
    pass->setViewport({static_cast<float>(rect.x), static_cast<float>(rect.y), static_cast<float>(rect.w),
                       static_cast<float>(rect.h), 0.f, 1.f});
    pass->setScissor(rect);
    const bool same_size = rect.w == w && rect.h == h;
    PostBlock b{};
    b.mode[0] = static_cast<float>(s.look);
    b.mode[1] = static_cast<float>(s.tonemap);
    b.mode[2] = s.fxaa ? 1.f : 0.f;
    // The chain adds its levels up; their mean is the glow.
    b.mode[3] = s.bloom > 0.f ? s.bloom / static_cast<float>(kBloomLevels) * 2.f : 0.f;
    b.mix[0] = s.look == Look::None ? 0.f : std::clamp(s.look_intensity, 0.f, 1.f);
    b.mix[1] = std::clamp(s.tonemap_intensity, 0.f, 1.f);
    b.mix[2] = static_cast<float>(std::fmod(std::floor(time * 24.0) * 0.137, 1.0));
    b.mix[3] = device_.caps().fragCoordTopLeft ? static_cast<float>(target_h) : 0.f;
    b.adjust[0] = s.brightness, b.adjust[1] = s.contrast, b.adjust[2] = s.saturation;
    b.adjust[3] = device_.backend() == rhi::Backend::Gl33 ? 0.f : 1.f;
    b.texel[0] = 1.f / static_cast<float>(w), b.texel[1] = 1.f / static_cast<float>(h);
    b.grain[0] = std::max(1.f, static_cast<float>(target_h) / 720.f);
    b.grain[1] = s.grain;
    b.grain[2] = 1.f / std::max(s.gamma, 0.1f);
    b.grain[3] = 240.f;
    (void)target_w;
    pass->bindSampler(rhi::ShaderStage::Fragment, 0, source, !smooth || (same_size && !s.fxaa && s.look == Look::None) ? nearest_ : linear_);
    const rhi::TextureH glow = s.bloom > 0.f && levels_[0] && levels_[0]->valid() ? levels_[0]->color() : source;
    pass->bindSampler(rhi::ShaderStage::Fragment, 1, glow, linear_);
    pass->pushUniforms(rhi::ShaderStage::Fragment, 0, bytes_of(b));
    pass->draw(3, 0);
    cmd.endRenderPass();
}

}  // namespace sh::post
