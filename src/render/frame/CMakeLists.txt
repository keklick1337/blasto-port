# sh_frame: the frame of the window: targets, post-processing, layers, screenshots, present.
add_library(sh_frame STATIC renderer.cpp)
target_compile_features(sh_frame PUBLIC cxx_std_20)
target_include_directories(sh_frame PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_frame PUBLIC sh_device sh_mesh3d sh_draw2d sh_post sh_text PRIVATE sh_png sh_log)
target_compile_options(sh_frame PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
