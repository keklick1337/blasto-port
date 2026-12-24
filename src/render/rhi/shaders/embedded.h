#pragma once

// Built-in shaders, embedded at build time by cmake/rhi_embed_shader.cmake: the GLSL 450 text (for the GL
// backend) and the SPIR-V glslc made from it (for SDL3 GPU).

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace sh::rhi::embedded {

struct Shader {
    std::string_view glsl;
    std::span<const std::uint32_t> spirv;
};

// One function per shader, defined by the file sh_embed_shaders (cmake/embed_shaders.cmake) writes:
Shader meshVert();
Shader meshFrag();
Shader canvasVert();
Shader canvasFrag();
Shader postVert();
Shader postFrag();
Shader bloomFrag();

}  // namespace sh::rhi::embedded
