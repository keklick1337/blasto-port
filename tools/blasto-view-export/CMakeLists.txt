# Draws models and levels to PNG with a software renderer. A developer's tool.
add_executable(blasto-view-export main.cpp scene.cpp)
target_link_libraries(blasto-view-export PRIVATE bl_formats sh_common sh_png)
target_compile_options(blasto-view-export PRIVATE -Wall -Wextra)
