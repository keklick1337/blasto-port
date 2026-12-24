#include "render/gfx/textures.h"

#include "engine/log/sh_log.h"

#include <algorithm>
#include <array>
#include <bit>

namespace sh::gfx {

std::vector<std::uint8_t> half_size(std::span<const std::uint8_t> rgba, int w, int h) {
    const int hw = std::max(1, w / 2), hh = std::max(1, h / 2);
    std::vector<std::uint8_t> out(static_cast<std::size_t>(hw) * static_cast<std::size_t>(hh) * 4);
    for (int y = 0; y < hh; ++y) {
        for (int x = 0; x < hw; ++x) {
            unsigned colour[3] = {0, 0, 0}, plain[3] = {0, 0, 0}, alpha = 0;
            for (int i = 0; i < 4; ++i) {
                const int sx = std::min(x * 2 + (i & 1), w - 1), sy = std::min(y * 2 + (i >> 1), h - 1);
                const std::uint8_t* p = &rgba[(static_cast<std::size_t>(sy) * static_cast<std::size_t>(w) +
                                               static_cast<std::size_t>(sx)) * 4];
                for (int c = 0; c < 3; ++c) {
                    colour[c] += static_cast<unsigned>(p[c]) * p[3];
                    plain[c] += p[c];
                }
                alpha += p[3];
            }
            std::uint8_t* o = &out[(static_cast<std::size_t>(y) * static_cast<std::size_t>(hw) +
                                    static_cast<std::size_t>(x)) * 4];
            for (int c = 0; c < 3; ++c)
                o[c] = static_cast<std::uint8_t>(alpha ? (colour[c] + alpha / 2) / alpha : (plain[c] + 2) / 4);
            o[3] = static_cast<std::uint8_t>((alpha + 2) / 4);
        }
    }
    return out;
}

Textures::Textures(rhi::Device& device) : device_(device) {
    const std::array<std::uint8_t, 4> white{255, 255, 255, 255};
    white_ = create(1, 1, white, {.mips = false, .filtering = Filtering::Nearest, .name = "white"});
}

Textures::~Textures() {
    for (auto& [id, info] : textures_)
        if (info.owned) device_.destroy(info.texture);
    for (auto& [key, s] : samplers_) device_.destroy(s);
}

TextureId Textures::create(int w, int h, std::span<const std::uint8_t> rgba, const TextureOptions& options) {
    const auto most = device_.caps().maxTextureSize;
    const std::size_t size = w > 0 && h > 0 ? static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4 : 0;
    if (size == 0 || (most && (static_cast<std::uint32_t>(w) > most || static_cast<std::uint32_t>(h) > most)) ||
        (!rgba.empty() && rgba.size() != size)) {
        SH_WARN("[TEXTURE] '%s': bad size %dx%d or %zu bytes", options.name.c_str(), w, h, rgba.size());
        return {};
    }
    rhi::TextureDesc desc;
    desc.width = static_cast<std::uint32_t>(w);
    desc.height = static_cast<std::uint32_t>(h);
    desc.name = options.name;
    const bool mips = options.mips && std::max(w, h) > 1;
    if (mips) desc.mipLevels = static_cast<std::uint32_t>(std::bit_width(static_cast<unsigned>(std::max(w, h))));
    auto made = device_.createTexture(desc);
    if (!made) {
        SH_WARN("[TEXTURE] '%s': %s", options.name.c_str(), made.error().c_str());
        return {};
    }
    const TextureId id{next_++};
    textures_[id.value] = {made.value(), w, h, false, options, true, mips};
    bytes_ += mips ? size * 4 / 3 : size;
    const rhi::Rect all{0, 0, w, h};
    if (rgba.empty())
        queue(id, all, std::vector<std::uint8_t>(size));
    else
        queue(id, all, rgba);
    return id;
}

void Textures::queue(TextureId id, const rhi::Rect& rect, std::span<const std::uint8_t> rgba) {
    pending_.push_back({id, 0, rect, {rgba.begin(), rgba.end()}});
    const Info& info = textures_.at(id.value);
    if (!info.mips || rect.x != 0 || rect.y != 0 || rect.w != info.w || rect.h != info.h) return;
    int w = info.w, h = info.h;
    for (std::uint32_t level = 1; w > 1 || h > 1; ++level) {
        std::vector<std::uint8_t> next = half_size(pending_.back().pixels, w, h);
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
        pending_.push_back({id, level, {0, 0, w, h}, std::move(next)});
    }
}

void Textures::update(TextureId id, int x, int y, int w, int h, std::span<const std::uint8_t> rgba) {
    const auto it = textures_.find(id.value);
    if (it == textures_.end() || !it->second.owned) return;
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > it->second.w || y + h > it->second.h ||
        rgba.size() != static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4)
        return;
    queue(id, {x, y, w, h}, rgba);
}

bool Textures::replace(TextureId id, int w, int h, std::span<const std::uint8_t> rgba) {
    const auto it = textures_.find(id.value);
    if (it == textures_.end() || !it->second.owned) return false;
    const TextureId fresh = create(w, h, rgba, it->second.options);
    if (!fresh) return false;
    std::erase_if(pending_, [id](const Pending& p) { return p.id == id; });
    for (Pending& p : pending_)
        if (p.id == fresh) p.id = id;
    std::swap(textures_.at(id.value), textures_.at(fresh.value));
    destroy(fresh);
    return true;
}

TextureId Textures::adopt(rhi::TextureH texture, int w, int h, const TextureOptions& options) {
    if (!texture) return {};
    const TextureId id{next_++};
    textures_[id.value] = {texture, w, h, device_.backend() == rhi::Backend::Gl33, options, false, false};
    return id;
}

void Textures::readopt(TextureId id, rhi::TextureH texture, int w, int h) {
    const auto it = textures_.find(id.value);
    if (it == textures_.end() || it->second.owned) return;
    it->second.texture = texture;
    it->second.w = w;
    it->second.h = h;
}

void Textures::destroy(TextureId id) {
    if (id && id != white_) doomed_.push_back(id);
}

const Textures::Info* Textures::find(TextureId id) const {
    const auto it = textures_.find(id.value);
    return it == textures_.end() ? nullptr : &it->second;
}

void Textures::set_filtering(Filtering filtering, float anisotropy) {
    filtering_ = filtering;
    anisotropy_ = std::clamp(anisotropy, 1.f, 16.f);
}

rhi::SamplerH Textures::sampler(const TextureOptions& options, Filtering filtering, bool mips) {
    const bool anisotropic = filtering == Filtering::Anisotropic && mips;
    const std::uint32_t key = static_cast<std::uint32_t>(options.wrap_u) | static_cast<std::uint32_t>(options.wrap_v) << 2 |
                              static_cast<std::uint32_t>(filtering) << 4 | (mips ? 1u << 6 : 0u) |
                              (anisotropic ? static_cast<std::uint32_t>(anisotropy_) << 8 : 0u);
    if (const auto it = samplers_.find(key); it != samplers_.end()) return it->second;
    const auto address = [](Wrap w) {
        return w == Wrap::Clamp    ? rhi::AddressMode::ClampToEdge
               : w == Wrap::Mirror ? rhi::AddressMode::MirroredRepeat
                                   : rhi::AddressMode::Repeat;
    };
    rhi::SamplerDesc desc;
    desc.addressU = address(options.wrap_u);
    desc.addressV = address(options.wrap_v);
    if (filtering != Filtering::Nearest) desc.minFilter = desc.magFilter = rhi::Filter::Linear;
    // Nearest keeps its texels up close and still takes smaller levels far away, where it would only shimmer.
    if (mips) desc.mipFilter = filtering >= Filtering::Trilinear ? rhi::MipFilter::Linear : rhi::MipFilter::Nearest;
    if (anisotropic) desc.maxAnisotropy = anisotropy_;
    auto made = device_.createSampler(desc);
    if (!made) {
        SH_WARN("[TEXTURE] sampler: %s", made.error().c_str());
        return {};
    }
    return samplers_[key] = made.value();
}

Textures::Binding Textures::bind(TextureId id, std::optional<Filtering> filtering) {
    const Info* info = find(id);
    if (!info) info = find(white_);
    if (!info) return {};
    return {info->texture, sampler(info->options, filtering.value_or(info->options.filtering.value_or(filtering_)), info->mips),
            info->flipped};
}

void Textures::flush(rhi::CommandList& cmd) {
    for (const Pending& p : pending_) {
        const Info* info = find(p.id);
        if (info) cmd.uploadTextureLevel(info->texture, p.level, p.rect, std::as_bytes(std::span(p.pixels)));
    }
    pending_.clear();
}

void Textures::collect() {
    for (const TextureId id : doomed_) {
        const auto it = textures_.find(id.value);
        if (it == textures_.end()) continue;
        if (it->second.owned) {
            const std::uint64_t size = static_cast<std::uint64_t>(it->second.w) * static_cast<std::uint64_t>(it->second.h) * 4;
            bytes_ -= it->second.mips ? size * 4 / 3 : size;
            device_.destroy(it->second.texture);
        }
        textures_.erase(it);
    }
    doomed_.clear();
}

}  // namespace sh::gfx
