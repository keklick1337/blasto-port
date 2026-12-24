# The effects of the simulation against the original's own code.
if(TARGET oracle)
    add_executable(bl_game_effects_tests ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp effects_test.cpp)
    target_include_directories(bl_game_effects_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(bl_game_effects_tests PRIVATE bl_game oracle)
    target_compile_definitions(bl_game_effects_tests PRIVATE BL_PROJECT_DIR="${PROJECT_SOURCE_DIR}")
    add_test(NAME blasto_game_effects COMMAND bl_game_effects_tests)
endif()
