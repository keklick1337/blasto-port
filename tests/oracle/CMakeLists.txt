# The oracle against itself and against known values. The cases that need the player's disc are skipped without it.
if(TARGET oracle)
    add_executable(bl_oracle_tests ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp gte_test.cpp machine_test.cpp)
    target_include_directories(bl_oracle_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(bl_oracle_tests PRIVATE oracle)
    target_compile_definitions(bl_oracle_tests PRIVATE BL_PROJECT_DIR="${PROJECT_SOURCE_DIR}")
    add_test(NAME blasto_oracle COMMAND bl_oracle_tests)
endif()
