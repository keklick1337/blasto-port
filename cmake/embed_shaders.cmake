# SPDX-License-Identifier: GPL-3.0-or-later
#
# sh_embed_shaders(<variable> <file>:<symbol>...)
#
# Compiles GLSL 450 shaders of <current dir>/shaders/ to SPIR-V and writes, for each, a C++ file defining
# sh::rhi::embedded::<symbol>() (render/rhi/shaders/embedded.h) with the text for the GL backend and the SPIR-V for the
# others. The C++ files are listed in <variable>. A shader is one file: "#include" is not
# supported, the GL backend compiles the text as it is.
find_program(SH_GLSLC glslc)
find_program(SH_GLSLANG NAMES glslangValidator glslang)
if(NOT SH_GLSLC AND NOT SH_GLSLANG)
    if(SH_RHI_SDL3)
        message(FATAL_ERROR "SH_RHI_SDL3: glslc or glslangValidator is needed to build SPIR-V")
    endif()
    message(WARNING "No glslc or glslangValidator: only the OpenGL renderer will work")
endif()

function(sh_embed_shaders variable)
    set(_gen "${CMAKE_CURRENT_BINARY_DIR}/gen")
    file(MAKE_DIRECTORY "${_gen}")
    set(_out "")
    foreach(_pair IN LISTS ARGN)
        string(REPLACE ":" ";" _pair "${_pair}")
        list(GET _pair 0 _file)
        list(GET _pair 1 _symbol)
        set(_src "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_file}")
        set(_spv "${_gen}/${_file}.spv")
        set(_cpp "${_gen}/${_file}.cpp")
        if(SH_GLSLC)
            set(_compile "${SH_GLSLC}" --target-env=vulkan1.0 -DSH_RHI_VULKAN -DSH_RHI_CLIP_Z01 "${_src}" -o "${_spv}")
        elseif(SH_GLSLANG)
            set(_compile "${SH_GLSLANG}" -V --target-env vulkan1.0 -DSH_RHI_VULKAN -DSH_RHI_CLIP_Z01 "${_src}" -o "${_spv}")
        else()
            set(_compile "${CMAKE_COMMAND}" -E touch "${_spv}")
        endif()
        add_custom_command(OUTPUT "${_spv}" COMMAND ${_compile} DEPENDS "${_src}" COMMENT "SPIR-V ${_file}" VERBATIM)
        add_custom_command(OUTPUT "${_cpp}"
            COMMAND "${CMAKE_COMMAND}" -DGLSL=${_src} -DSPIRV=${_spv} -DSYMBOL=${_symbol} -DOUT=${_cpp}
                    -P "${PROJECT_SOURCE_DIR}/cmake/rhi_embed_shader.cmake"
            DEPENDS "${_src}" "${_spv}" "${PROJECT_SOURCE_DIR}/cmake/rhi_embed_shader.cmake"
            COMMENT "Embed ${_file}" VERBATIM)
        list(APPEND _out "${_cpp}")
    endforeach()
    set(${variable} "${_out}" PARENT_SCOPE)
endfunction()
