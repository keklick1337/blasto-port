# Pictures of weapons beside the original's: a tool to look at, not a test. Needs the disc and imported data.
#     bl_weapons_pictures GAMEDATA/convert OUT_DIR
if(TARGET bl_player_mirror AND TARGET bl_view)
    add_executable(bl_weapons_pictures weapons_pictures.cpp)
    target_link_libraries(bl_weapons_pictures PRIVATE bl_view bl_player_mirror bl_game bl_scene oracle sh_device sh_png SDL3::SDL3)
    target_compile_definitions(bl_weapons_pictures PRIVATE BL_PROJECT_DIR="${PROJECT_SOURCE_DIR}")
endif()
