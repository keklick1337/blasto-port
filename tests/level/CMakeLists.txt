# Levels, placements and collision. The data of the player's disc is read from an import of it
# (tests/framework/disc_data.h), the original's memory from .tmp/reference; without them the tests are skipped.
add_executable(test_level test_bare_level.cpp test_levels.cpp test_opening.cpp test_passages.cpp test_state.cpp ../framework/main.cpp)
target_include_directories(test_level PRIVATE ${PROJECT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(test_level PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
target_link_libraries(test_level PRIVATE bl_game sh_log)
add_test(NAME level COMMAND test_level)

# Against the original's own functions.
if(TARGET oracle)
    add_executable(test_level_original test_original.cpp test_original_move.cpp original.cpp ../player/mirror.cpp ../framework/main.cpp)
    target_include_directories(test_level_original PRIVATE ${PROJECT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(test_level_original PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
    target_link_libraries(test_level_original PRIVATE bl_game sh_log oracle)
    add_test(NAME level_original COMMAND test_level_original)
endif()
