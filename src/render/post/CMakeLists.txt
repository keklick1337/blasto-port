# sh_post: post-processing of the 3D picture.
sh_embed_shaders(_shaders post.vert:postVert post.frag:postFrag bloom.frag:bloomFrag)
add_library(sh_post STATIC post.cpp ${_shaders})
target_compile_features(sh_post PUBLIC cxx_std_20)
target_include_directories(sh_post PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_post PUBLIC sh_gfx PRIVATE sh_log)
target_compile_options(sh_post PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
