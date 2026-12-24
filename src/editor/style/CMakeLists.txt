# bl_editor_style: the look of the editor: palette, fonts, icons, widgets, toasts (style.h says how to use it). Knows
# Dear ImGui and the texts, nothing of the game.
set(BL_FONT_INTER "${PROJECT_SOURCE_DIR}/third_party/fonts/inter/Inter-Regular.ttf")
configure_file(font.S.in "${CMAKE_CURRENT_BINARY_DIR}/font.S" @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/font.S" PROPERTIES OBJECT_DEPENDS "${BL_FONT_INTER}")
add_library(bl_editor_style STATIC icons.cpp style.cpp toasts.cpp "${CMAKE_CURRENT_BINARY_DIR}/font.S")
target_compile_features(bl_editor_style PUBLIC cxx_std_20)
target_include_directories(bl_editor_style PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(bl_editor_style PUBLIC sh_imgui sh_common PRIVATE sh_i18n sh_text)
target_compile_options(bl_editor_style PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wno-missing-field-initializers>)
