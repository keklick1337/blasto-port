# Whole levels against traces of the original (docs/ORACLE.md, "Lockstep").
add_library(bl_lockstep STATIC runner.cpp ${PROJECT_SOURCE_DIR}/src/app/game/input_script.cpp
    ${PROJECT_SOURCE_DIR}/src/app/game/trace.cpp)
target_include_directories(bl_lockstep PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(bl_lockstep PUBLIC bl_game sh_log)

add_executable(play_level play_main.cpp)
target_link_libraries(play_level PRIVATE bl_lockstep)

# Every level for 1000 ticks with random buttons; with other seeds and longer by hand, see levels.py.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(TARGET blasto_oracle AND Python3_Interpreter_FOUND)
    add_test(NAME blasto_lockstep COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/levels.py ${CMAKE_BINARY_DIR}
        ALL 2 1000)
    set_tests_properties(blasto_lockstep PROPERTIES TIMEOUT 300 PROCESSORS 4
        ENVIRONMENT "BLASTO_ORACLE_LIB=$<TARGET_FILE:blasto_oracle>")
endif()
