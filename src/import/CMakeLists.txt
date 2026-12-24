# The import of the game's disc into gamedata/convert (docs/ARCHITECTURE.md, section 3).
find_package(Threads REQUIRED)
add_library(bl_import STATIC
    game_disc.cpp
    import.cpp
    movies.cpp
    open_files.cpp
    output.cpp
    sounds.cpp
    speech.cpp
    tables.cpp
    tasks.cpp
    textures.cpp)
target_include_directories(bl_import PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(bl_import
    PUBLIC sh_common
    PRIVATE bl_formats bl_open sh_disc sh_iso9660 sh_png sh_audio_formats sh_miniz Threads::Threads)
target_compile_options(bl_import PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)
