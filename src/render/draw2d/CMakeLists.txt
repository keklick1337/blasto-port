# sh_draw2d: the 2D layer: sprites, shapes and text in virtual coordinates.
sh_embed_shaders(_shaders canvas.vert:canvasVert canvas.frag:canvasFrag)
add_library(sh_draw2d STATIC canvas.cpp ${_shaders})
target_compile_features(sh_draw2d PUBLIC cxx_std_20)
target_include_directories(sh_draw2d PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_draw2d PUBLIC sh_gfx sh_text PRIVATE sh_i18n sh_log)
target_compile_options(sh_draw2d PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
