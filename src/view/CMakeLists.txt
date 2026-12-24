# bl_scene: what the game draws with, without the simulation: the scene, the textures, meshes of levels and models.
add_library(bl_scene STATIC
    level_mesh.cpp
    model_mesh.cpp
    scene.cpp
    shadows.cpp
    sky.cpp
    static_mesh.cpp
    texture_store.cpp)
target_compile_features(bl_scene PUBLIC cxx_std_20)
target_include_directories(bl_scene PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(bl_scene PUBLIC bl_formats sh_frame sh_mesh3d sh_draw2d sh_gfx PRIVATE bl_open sh_log sh_png sh_i18n)
target_compile_options(bl_scene PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)

# bl_view: the presentation of a World. Every .cpp file in effects/, weapons/, hud/ and sound/ belongs to it.
file(GLOB_RECURSE BL_VIEW_PARTS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/effects/*.cpp" "${CMAKE_CURRENT_LIST_DIR}/weapons/*.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/hud/*.cpp" "${CMAKE_CURRENT_LIST_DIR}/sound/*.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/world/*.cpp")
if(BL_VIEW_PARTS)
    add_library(bl_view STATIC ${BL_VIEW_PARTS})
    target_link_libraries(bl_view PUBLIC bl_scene bl_game sh_audio PRIVATE sh_log)
    target_compile_options(bl_view PRIVATE
        $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)
endif()
