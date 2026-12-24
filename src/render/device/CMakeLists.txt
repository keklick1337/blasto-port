# sh_device: the game window and its RHI device, with the fall back from Vulkan to OpenGL.
add_library(sh_device STATIC backend_name.cpp device_host.cpp software_gl.cpp)
target_compile_features(sh_device PUBLIC cxx_std_20)
target_include_directories(sh_device PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_device PUBLIC sh_rhi sh_rhi_gl ${SH_SDL3_TARGET} PRIVATE sh_log sh_desktop sh_platform)
target_compile_options(sh_device PRIVATE -Wall -Wextra)
