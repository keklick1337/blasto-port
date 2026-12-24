# sh_gfx: what the 3D and the 2D layer share: matrices, blend modes, textures, render targets.
add_library(sh_gfx STATIC math.cpp textures.cpp target.cpp)
target_compile_features(sh_gfx PUBLIC cxx_std_20)
target_include_directories(sh_gfx PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_gfx PUBLIC sh_rhi_gl PRIVATE sh_log)
target_compile_options(sh_gfx PRIVATE -Wall -Wextra)
