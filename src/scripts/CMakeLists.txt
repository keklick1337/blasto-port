# The translator of the disc's script modules (.GP) into Lua, for tools/blasto-scripts, which made the first form of gamedata/scripts/, and for the tests. It knows
# the names of fields and commands from the lists in src/game (fields.def, commands.def, events.def), not the game.
add_library(bl_scripts STATIC analysis.cpp expression.cpp gp_module.cpp names.cpp structure.cpp translate.cpp translate_function.cpp)
target_link_libraries(bl_scripts PUBLIC sh_common)
target_compile_options(bl_scripts PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)
