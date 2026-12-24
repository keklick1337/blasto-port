# BlastoPC: the program. bl_shell is everything but main(), for tests.
add_library(bl_shell STATIC
    application.cpp options.cpp run_report.cpp settings.cpp test_scene.cpp
    game/blasto_game.cpp game/cheats.cpp game/debug_aids.cpp game/debug_commands.cpp game/debug_view.cpp game/disc_import.cpp game/editor_host.cpp game/feedback.cpp game/input_script.cpp game/journal.cpp game/menu_sounds.cpp game/play_view.cpp game/save_picture.cpp game/saves.cpp game/session.cpp
    game/trace.cpp game/view_parts.cpp
    screens/controls.cpp screens/credits.cpp screens/debug_menu.cpp screens/disc_screen.cpp screens/form_menu.cpp screens/game_menus.cpp screens/list_menu.cpp screens/loading_screen.cpp
    screens/menu_input.cpp screens/message_screen.cpp
    screens/movie_screen.cpp screens/options_pages.cpp screens/save_screen.cpp screens/screen_runner.cpp screens/shell.cpp
    screens/sound_screen.cpp screens/title.cpp
    touch/play_controls.cpp touch/touch_controls.cpp touch/touch_icons.cpp)
target_compile_features(bl_shell PUBLIC cxx_std_20)
target_include_directories(bl_shell PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(bl_shell PUBLIC
    bl_editor bl_game bl_import bl_scene $<TARGET_NAME_IF_EXISTS:bl_view> sh_audio sh_config sh_console sh_crash sh_desktop sh_devtools sh_fmv sh_frame sh_hooks_console sh_i18n sh_input sh_log
    sh_loop sh_platform sh_touch sh_mods sh_mods_console sh_script sh_engine_version sh_vfs ${SH_SDL3_TARGET})
target_compile_options(bl_shell PRIVATE -Wall -Wextra -Wno-missing-field-initializers)

if(ANDROID)
    # The activity (android/) loads libmain.so and calls SDL_main, which SDL_main.h makes of main().
    add_library(BlastoPC SHARED main.cpp)
    set_target_properties(BlastoPC PROPERTIES OUTPUT_NAME main LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    target_link_libraries(BlastoPC PRIVATE log)
else()
    add_executable(BlastoPC main.cpp)
endif()
target_link_libraries(BlastoPC PRIVATE bl_shell)
target_compile_options(BlastoPC PRIVATE -Wall -Wextra)
set_target_properties(BlastoPC PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
if(WIN32)
    set_target_properties(BlastoPC PROPERTIES WIN32_EXECUTABLE ON)
    # Icon, version and manifest. windres looks for what the .rc names along the include path.
    enable_language(RC)
    set(_resources "${PROJECT_SOURCE_DIR}/assets/windows/BlastoPC.rc")
    target_sources(BlastoPC PRIVATE "${_resources}")
    set_source_files_properties("${_resources}" PROPERTIES
        INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/assets/icon;${PROJECT_SOURCE_DIR}/assets/windows;${CMAKE_BINARY_DIR}"
        OBJECT_DEPENDS "${PROJECT_SOURCE_DIR}/assets/icon/app.ico;${PROJECT_SOURCE_DIR}/assets/windows/BlastoPC.manifest;${CMAKE_BINARY_DIR}/sh_version.h")
    add_dependencies(BlastoPC gen_build_info)
endif()

# What the program needs beside it: its own files and the repository's gamedata/. The import and the player's mods add
# to gamedata/ and mods/; the copy never touches what it did not put there.
add_custom_target(deploy_files ALL
    COMMAND ${CMAKE_COMMAND} -DSRC_DIR=${PROJECT_SOURCE_DIR}/assets -DDST_DIR=${CMAKE_BINARY_DIR}/assets
            -P ${PROJECT_SOURCE_DIR}/cmake/copy_gamedata.cmake
    COMMAND ${CMAKE_COMMAND} -DSRC_DIR=${PROJECT_SOURCE_DIR}/gamedata -DDST_DIR=${CMAKE_BINARY_DIR}/gamedata
            -P ${PROJECT_SOURCE_DIR}/cmake/copy_gamedata.cmake
    COMMENT "Copying assets/ and gamedata/ beside the program")
add_dependencies(BlastoPC deploy_files)
