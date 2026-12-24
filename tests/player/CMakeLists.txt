# Two players in one world; needs the data the import made (tests/level/disc_world.h).
add_executable(test_two_players test_two_players.cpp ../framework/main.cpp)
target_include_directories(test_two_players PRIVATE ${PROJECT_SOURCE_DIR}/tests ${PROJECT_SOURCE_DIR}/tests/level)
target_compile_definitions(test_two_players PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
target_link_libraries(test_two_players PRIVATE bl_game sh_log)
add_test(NAME two_players COMMAND test_two_players)

# The player's code against the original's: every call of the original update is repeated on a copy of its state.
if(TARGET oracle)
    add_library(bl_player_mirror STATIC mirror.cpp player_compare.cpp)
    target_include_directories(bl_player_mirror PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(bl_player_mirror PUBLIC bl_game oracle)
    # By hand: bl_player_compare <snapshot or level> <input file or -> [ticks]
    add_executable(bl_player_compare compare_main.cpp)
    target_link_libraries(bl_player_compare PRIVATE bl_player_mirror)
    target_compile_definitions(bl_player_compare PRIVATE BL_PROJECT_DIR="${PROJECT_SOURCE_DIR}")

    add_executable(test_player_original test_original.cpp ../framework/main.cpp)
    target_link_libraries(test_player_original PRIVATE bl_player_mirror)
    target_compile_definitions(test_player_original PRIVATE BL_PROJECT_DIR="${PROJECT_SOURCE_DIR}")
    add_test(NAME player_original COMMAND test_player_original)
endif()

# The modern controls: aim, buffered jump. The same data.
add_executable(test_modern_controls test_modern_controls.cpp ../framework/main.cpp)
target_include_directories(test_modern_controls PRIVATE ${PROJECT_SOURCE_DIR}/tests ${PROJECT_SOURCE_DIR}/tests/level)
target_compile_definitions(test_modern_controls PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
target_link_libraries(test_modern_controls PRIVATE bl_game sh_log)
add_test(NAME modern_controls COMMAND test_modern_controls)
