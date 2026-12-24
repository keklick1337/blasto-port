# sh_script: the sandboxed Lua state of the game's scripts and the mods.
add_library(sh_script STATIC script_state.cpp hook_binding.cpp)
target_compile_features(sh_script PUBLIC cxx_std_20)
target_include_directories(sh_script PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_script PUBLIC sh_common sh_hooks lua_static PRIVATE sh_log sh_mods)
target_compile_options(sh_script PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
