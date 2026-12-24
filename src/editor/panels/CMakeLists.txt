# bl_editor_panels: the panels of the editor that stand on their own: scripts, textures, models, sounds. host.h says what
# they need from the program around them; they know nothing of the map editor.
file(GLOB BL_EDITOR_PANELS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*.cpp")
add_library(bl_editor_panels STATIC ${BL_EDITOR_PANELS})
target_compile_features(bl_editor_panels PUBLIC cxx_std_20)
target_include_directories(bl_editor_panels PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(bl_editor_panels PUBLIC bl_editor_style bl_view bl_game sh_audio sh_vfs
    PRIVATE sh_script lua_static sh_png sh_mods sh_log)
target_compile_options(bl_editor_panels PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)
