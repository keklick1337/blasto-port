# bl_editor_doc: a level being edited, its operations and steps. No window, no drawing, no Dear ImGui.
add_library(bl_editor_doc STATIC
    document.cpp
    file_polygons.cpp
    geometry.cpp
    selection.cpp
    piece.cpp
    edit_things.cpp
    parameters.cpp
    check.cpp
    import_mesh.cpp)
target_compile_features(bl_editor_doc PUBLIC cxx_std_20)
target_include_directories(bl_editor_doc PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(bl_editor_doc PUBLIC bl_formats PRIVATE sh_gltf)
target_compile_options(bl_editor_doc PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)
