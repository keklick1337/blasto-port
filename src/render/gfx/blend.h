// The blend modes of the 3D and the 2D layer. The four middle ones are the PlayStation's semi-transparency modes
// (B: what is on screen, F: the drawn colour).
#pragma once

#include "render/rhi/rhi.h"

#include <cstdint>

namespace sh::gfx {

enum class Blend : std::uint8_t {
    Opaque,      // F
    Alpha,       // B * (1 - alpha) + F * alpha
    Average,     // B / 2 + F / 2
    Add,         // B + F
    Subtract,    // B - F
    AddQuarter,  // B + F / 4
};

// The shaders put out premultiplied colour with "how much of B goes away" in alpha, so one fixed-function state serves
// every mode but Subtract, and an opaque texel can sit beside a semi-transparent one in the same draw.
struct BlendWeights {
    float source = 1.f;  // weight of F
    float keep = 0.f;    // weight of B
};
constexpr BlendWeights blend_weights(Blend blend) {
    switch (blend) {
        case Blend::Opaque: return {1.f, 0.f};
        case Blend::Alpha: return {1.f, 0.f};
        case Blend::Average: return {0.5f, 0.5f};
        case Blend::Add: return {1.f, 1.f};
        case Blend::Subtract: return {1.f, 1.f};
        case Blend::AddQuarter: return {0.25f, 1.f};
    }
    return {};
}

inline rhi::BlendState blend_state(Blend blend) {
    rhi::BlendState s;
    if (blend == Blend::Opaque) return s;
    s.enable = true;
    s.srcColor = rhi::BlendFactor::One;
    s.dstColor = blend == Blend::Subtract ? rhi::BlendFactor::One : rhi::BlendFactor::OneMinusSrcAlpha;
    s.colorOp = blend == Blend::Subtract ? rhi::BlendOp::ReverseSubtract : rhi::BlendOp::Add;
    // The target's own alpha stays what it is: nothing reads it, and a screenshot is opaque.
    s.srcAlpha = rhi::BlendFactor::Zero;
    s.dstAlpha = rhi::BlendFactor::One;
    return s;
}

}  // namespace sh::gfx
