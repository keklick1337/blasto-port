# The fixed point functions of the simulation against the original's own code.
if(TARGET oracle)
    add_executable(bl_game_math_tests ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp fixed_math_test.cpp)
    target_include_directories(bl_game_math_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(bl_game_math_tests PRIVATE bl_game oracle)
    target_compile_definitions(bl_game_math_tests PRIVATE BL_PROJECT_DIR="${PROJECT_SOURCE_DIR}")
    add_test(NAME blasto_game_math COMMAND bl_game_math_tests)
endif()
