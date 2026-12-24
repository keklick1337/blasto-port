// The textures of the 3D and the 2D layer: made from RGBA8 pixels, uploaded at the next flush (the frame does it), with mip levels built
// here and samplers shared. One instance per device; the main thread only.
#pragma once

#include "render/rhi/rhi.h"

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace sh::gfx {

// 0 = none (drawn as plain white).
struct TextureId {
    std::uint32_t value = 0;
    explicit operator bool() const { return value != 0; }
    auto operator<=>(const TextureId&) const = default;
};

enum class Filtering : std::uint8_t { Nearest, Bilinear, Trilinear, Anisotropic };
enum class Wrap : std::uint8_t { Repeat, Clamp, Mirror };

struct TextureOptions {
    Wrap wrap_u = Wrap::Repeat;
    Wrap wrap_v = Wrap::Repeat;
    bool mips = true;                    // off for textures updated every frame (movies)
    std::optional<Filtering> filtering;  // unset: the player's setting (set_filtering)
    std::string name;
};

class Textures {
public:
    explicit Textures(rhi::Device& device);
    ~Textures();
    Textures(const Textures&) = delete;
    Textures& operator=(const Textures&) = delete;

    // `rgba` holds w * h * 4 bytes, top row first, or is empty (transparent black). Returns no texture for a bad size.
    TextureId create(int w, int h, std::span<const std::uint8_t> rgba, const TextureOptions& options = {});
    // Replaces a rectangle; the pixels are copied. Mip levels follow only an update of the whole texture.
    void update(TextureId id, int x, int y, int w, int h, std::span<const std::uint8_t> rgba);
    // Another picture under the same id, of any size: whoever holds the id draws the new one. False: the old one stays.
    bool replace(TextureId id, int w, int h, std::span<const std::uint8_t> rgba);
    // A texture the caller owns on the device (a render target): drawn like any other, never uploaded.
    TextureId adopt(rhi::TextureH texture, int w, int h, const TextureOptions& options = {});
    void readopt(TextureId id, rhi::TextureH texture, int w, int h);
    // Freed at the next collect(), so a draw queued this frame still finds it.
    void destroy(TextureId id);

    struct Info {
        rhi::TextureH texture;
        int w = 0, h = 0;
        // A render target on OpenGL has its first row at the bottom: v runs the other way.
        bool flipped = false;
        TextureOptions options;
        bool owned = true;
        bool mips = false;
    };
    const Info* find(TextureId id) const;
    int width(TextureId id) const { const Info* i = find(id); return i ? i->w : 0; }
    int height(TextureId id) const { const Info* i = find(id); return i ? i->h : 0; }

    // The filtering of every texture without one of its own. `anisotropy` is the level for Filtering::Anisotropic.
    void set_filtering(Filtering filtering, float anisotropy = 8.f);
    Filtering filtering() const { return filtering_; }

    // What to bind for `id` (the white texture for none or an unknown one).
    struct Binding {
        rhi::TextureH texture;
        rhi::SamplerH sampler;
        bool flipped = false;
    };
    Binding bind(TextureId id, std::optional<Filtering> filtering = {});

    // Records the pending uploads. Outside a render pass, before the draws that use them.
    void flush(rhi::CommandList& cmd);
    void collect();  // frees what was destroyed, once the frame is recorded

    std::size_t count() const { return textures_.size(); }
    std::uint64_t bytes() const { return bytes_; }  // of the textures made here, levels included

private:
    struct Pending {
        TextureId id;
        std::uint32_t level = 0;
        rhi::Rect rect;
        std::vector<std::uint8_t> pixels;
    };
    rhi::SamplerH sampler(const TextureOptions& options, Filtering filtering, bool mips);
    void queue(TextureId id, const rhi::Rect& rect, std::span<const std::uint8_t> rgba);

    rhi::Device& device_;
    std::unordered_map<std::uint32_t, Info> textures_;
    std::map<std::uint32_t, rhi::SamplerH> samplers_;
    std::vector<Pending> pending_;
    std::vector<TextureId> doomed_;
    TextureId white_;
    std::uint32_t next_ = 1;
    Filtering filtering_ = Filtering::Bilinear;
    float anisotropy_ = 8.f;
    std::uint64_t bytes_ = 0;
};

// The next mip level of RGBA8 pixels (box filter; colours weighted by alpha, so a cut-out's hidden colour does not
// bleed into its edge).
std::vector<std::uint8_t> half_size(std::span<const std::uint8_t> rgba, int w, int h);

}  // namespace sh::gfx
