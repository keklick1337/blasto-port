# sh_i18n: what text needs before it is drawn: the languages found in the text directories, Unicode properties,
# bidirectional ordering, Arabic shaping, line breaking, and the fonts a character missing from the game's own font is
# drawn with (the drawing of their glyphs).
add_library(sh_i18n STATIC
    arabic.cpp
    bidi.cpp
    font_catalog.cpp
    font_file.cpp
    language_set.cpp
    mini_json.cpp
    outline_font.cpp
    strings.cpp
    text_prepare.cpp
    unicode.cpp)
target_compile_features(sh_i18n PUBLIC cxx_std_20)
target_include_directories(sh_i18n PUBLIC ${PROJECT_SOURCE_DIR}/src)
# stb_truetype is header-only; outline_font.cpp compiles its own static copy.
target_include_directories(sh_i18n SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party)
target_link_libraries(sh_i18n PUBLIC sh_common)
target_compile_options(sh_i18n PRIVATE -Wall -Wextra -Wpedantic)
