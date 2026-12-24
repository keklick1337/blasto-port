# sh_devtools: what a developer sees over the picture: the console, the frame counter and profiler, Dear ImGui panels,
# and the fly camera. Drawn through the 2D layer, so it works on every backend.
add_library(sh_devtools STATIC console_overlay.cpp fly_camera.cpp imgui_layer.cpp stats_overlay.cpp)
target_compile_features(sh_devtools PUBLIC cxx_std_20)
target_include_directories(sh_devtools PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_devtools
    PUBLIC sh_console sh_frame sh_loop sh_imgui
    PRIVATE sh_log sh_desktop sh_text ${SH_SDL3_TARGET})
target_compile_options(sh_devtools PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
