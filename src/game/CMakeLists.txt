# The simulation (docs/ARCHITECTURE.md, section 4): no rendering, no audio, no window. Every .cpp file under this
# directory belongs to the target; add files without editing this list.
file(GLOB_RECURSE BL_GAME_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*.cpp")
add_library(bl_game STATIC ${BL_GAME_SOURCES})
target_link_libraries(bl_game PUBLIC bl_formats bl_open sh_script lua_static PRIVATE sh_log)
target_compile_options(bl_game PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)
