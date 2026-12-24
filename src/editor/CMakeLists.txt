# The level editor and its panels. document: a level and its steps, without a window; view: the level as a picture; style:
# the look; panels: script, texture, model and sound browsers, without the map editor; bl_editor: the editor itself.
foreach(_part IN ITEMS style document view panels)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_part}/CMakeLists.txt")
        add_subdirectory(${_part})
    endif()
endforeach()

add_library(bl_editor STATIC
    actions.cpp
    commands.cpp
    editor.cpp
    level_files.cpp
    setup.cpp
    ui/dialogs.cpp
    ui/gizmo.cpp
    ui/inspector.cpp
    ui/level_window.cpp
    ui/outliner.cpp
    ui/panel_windows.cpp
    ui/picture.cpp
    ui/textures.cpp
    ui/tools.cpp
    ui/widgets.cpp
    ui/workspace.cpp)
target_compile_features(bl_editor PUBLIC cxx_std_20)
target_include_directories(bl_editor PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(bl_editor PUBLIC bl_editor_doc bl_editor_view bl_editor_style bl_view bl_game
    PRIVATE bl_editor_panels bl_open sh_mods sh_vfs sh_i18n sh_log)
target_compile_options(bl_editor PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)
