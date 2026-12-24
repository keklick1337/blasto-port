# Levels and models as glTF and JSON: made ones, and all of the disc when an import is at hand.
add_executable(bl_open_tests
    ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp
    disc_test.cpp
    level_test.cpp
    model_test.cpp
    placement_test.cpp
    play_test.cpp)
target_include_directories(bl_open_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(bl_open_tests PRIVATE bl_open bl_game)
target_compile_definitions(bl_open_tests PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
add_test(NAME blasto_open COMMAND bl_open_tests)
