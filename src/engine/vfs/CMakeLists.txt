# sh_vfs: the layered file tree (gamedata, mods, disc).
add_library(sh_vfs STATIC vfs.cpp)
target_link_libraries(sh_vfs PUBLIC sh_common sh_disc sh_iso9660)
target_compile_options(sh_vfs PRIVATE -Wall -Wextra -Wpedantic)
