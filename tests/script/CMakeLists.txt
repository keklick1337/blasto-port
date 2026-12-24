# The script layer: the interpreter's rules, the translator, and the translated scripts against a reference interpreter.
# The tests that need the disc's modules look for them in an import (tests/framework/disc_data.h) and are skipped without them.
add_executable(test_script test_runtime.cpp test_translated.cpp reference.cpp ../framework/main.cpp)
target_include_directories(test_script PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../framework)
target_compile_definitions(test_script PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp"
    BL_GUIDE="${PROJECT_SOURCE_DIR}/docs/SCRIPTING.md" BL_EXAMPLES="${PROJECT_SOURCE_DIR}/examples/mods")
target_link_libraries(test_script PRIVATE bl_scripts bl_game sh_log)
add_test(NAME script COMMAND test_script)
