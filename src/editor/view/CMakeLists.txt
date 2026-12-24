# bl_editor_view: how a document looks: the eye, the geometry, the models at their places. No windows.
add_library(bl_editor_view STATIC
    camera.cpp
    gallery.cpp
    knowledge.cpp
    level_view.cpp
    polygon_mesh.cpp)
target_compile_features(bl_editor_view PUBLIC cxx_std_20)
target_include_directories(bl_editor_view PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(bl_editor_view PUBLIC bl_editor_doc bl_scene bl_game)
target_compile_options(bl_editor_view PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)
