# sh_mesh3d: meshes, materials and the draw queue of a 3D view.
sh_embed_shaders(_shaders mesh.vert:meshVert mesh.frag:meshFrag)
add_library(sh_mesh3d STATIC mesh3d.cpp ${_shaders})
target_compile_features(sh_mesh3d PUBLIC cxx_std_20)
target_include_directories(sh_mesh3d PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_mesh3d PUBLIC sh_gfx PRIVATE sh_log)
target_compile_options(sh_mesh3d PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
