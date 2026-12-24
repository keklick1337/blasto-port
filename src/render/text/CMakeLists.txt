# sh_text: fonts and their glyph textures. The engine's own fonts are compiled in, so text can be drawn before any
# file of the game is there.
set(SH_FONT_UI "${PROJECT_SOURCE_DIR}/third_party/fonts/inter/Inter-SemiBold.ttf")
set(SH_FONT_MONO "${PROJECT_SOURCE_DIR}/third_party/fonts/jetbrains-mono/JetBrainsMonoNL-Regular.ttf")
set(SH_FONT_LANGUAGES "${PROJECT_SOURCE_DIR}/third_party/fonts/noto-sans")
file(GLOB SH_FONT_LANGUAGE_FILES CONFIGURE_DEPENDS "${SH_FONT_LANGUAGES}/*.otf" "${SH_FONT_LANGUAGES}/*.ttf")
configure_file(builtin_fonts.S.in "${CMAKE_CURRENT_BINARY_DIR}/builtin_fonts.S" @ONLY)
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/builtin_fonts.S" PROPERTIES
    OBJECT_DEPENDS "${SH_FONT_UI};${SH_FONT_MONO};${SH_FONT_LANGUAGE_FILES}")
add_library(sh_text STATIC font.cpp system_fonts.cpp "${CMAKE_CURRENT_BINARY_DIR}/builtin_fonts.S")
target_compile_features(sh_text PUBLIC cxx_std_20)
target_include_directories(sh_text PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_text PUBLIC sh_gfx PRIVATE sh_i18n sh_log)
target_compile_options(sh_text PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>)
