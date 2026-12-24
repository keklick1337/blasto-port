# Readers of Blasto's own formats (docs/FORMATS.md): bytes in, structures out.
add_library(bl_formats STATIC
    blf.cpp
    blo.cpp
    bof.cpp
    level_files.cpp
    lfs.cpp
    music.cpp
    nmc.cpp
    sound_bank.cpp
    speech.cpp
    static_polygon.cpp
    texture.cpp)
target_link_libraries(bl_formats PUBLIC sh_common sh_tim)
target_compile_options(bl_formats PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wpedantic>)
