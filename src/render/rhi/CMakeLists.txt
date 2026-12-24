# The render hardware interface. sh_rhi_gl: the interface and the GL 3.3 backend, always built. sh_rhi: the native
# Vulkan backend (renderer = vulkan) and the SDL3 GPU backend (renderer = sdlgpu).
add_library(sh_rhi_gl STATIC rhi_gl.cpp pipeline_store.cpp shader_overrides.cpp)
target_compile_features(sh_rhi_gl PUBLIC cxx_std_20)
target_include_directories(sh_rhi_gl PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_rhi_gl PUBLIC sh_common)
target_compile_options(sh_rhi_gl PRIVATE -Wall -Wextra -Wpedantic)

# The native Vulkan backend's dependencies, vendored and built from source (COPYRIGHT.md): Vulkan-Headers, volk (opens
# the system's Vulkan loader at run time, so nothing links against libvulkan) and Vulkan Memory Allocator.
add_library(sh_vulkan_deps STATIC "${PROJECT_SOURCE_DIR}/third_party/volk/volk.c" vk_mem_alloc.cpp)
target_include_directories(sh_vulkan_deps SYSTEM PUBLIC
    "${PROJECT_SOURCE_DIR}/third_party/vulkan-headers/include"
    "${PROJECT_SOURCE_DIR}/third_party/volk"
    "${PROJECT_SOURCE_DIR}/third_party/vma/include")
target_compile_definitions(sh_vulkan_deps PUBLIC VK_NO_PROTOTYPES VMA_STATIC_VULKAN_FUNCTIONS=0
                                                 VMA_DYNAMIC_VULKAN_FUNCTIONS=0)
target_compile_features(sh_vulkan_deps PUBLIC cxx_std_20)
target_link_libraries(sh_vulkan_deps PUBLIC ${CMAKE_DL_LIBS})

add_library(sh_rhi STATIC rhi_sdlgpu.cpp rhi_vulkan.cpp vk_rendering.cpp vk_pipeline_warm.cpp)
target_link_libraries(sh_rhi PUBLIC sh_rhi_gl ${SH_SDL3_TARGET} PRIVATE sh_vulkan_deps)
target_compile_options(sh_rhi PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
