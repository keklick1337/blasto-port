# The document of the level editor: operations, steps, and levels of the disc read and written again.
add_executable(bl_editor_tests
    ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp
    document_test.cpp
    disc_test.cpp
    files_test.cpp
    geometry_test.cpp
    things_test.cpp)
target_include_directories(bl_editor_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(bl_editor_tests PRIVATE bl_editor bl_open)
target_compile_definitions(bl_editor_tests PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
add_test(NAME blasto_editor COMMAND bl_editor_tests)
