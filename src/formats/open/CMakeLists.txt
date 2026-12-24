# Blasto's levels and models as ordinary files: glTF 2.0 and JSON (docs/FORMATS.md, "Open files").
add_library(bl_open STATIC
    exact_part.cpp
    exact_polygons.cpp
    json_fields.cpp
    key_demo.cpp
    level.cpp
    level_build.cpp
    level_list.cpp
    mesh_io.cpp
    named_lists.cpp
    picture.cpp
    placement.cpp
    polygon_kind.cpp
    skin_model.cpp
    static_model.cpp)
target_link_libraries(bl_open PUBLIC bl_formats sh_common sh_gltf)
target_compile_options(bl_open PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wpedantic>)
