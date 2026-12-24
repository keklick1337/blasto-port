# Readers of Blasto's formats, over built data and, when the archive's files are at hand, over all of them.
add_executable(bl_formats_tests
    ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp
    disc_files_test.cpp
    import_test.cpp
    readers_test.cpp)
target_include_directories(bl_formats_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(bl_formats_tests PRIVATE bl_formats bl_import sh_common)
target_compile_definitions(bl_formats_tests PRIVATE 
    BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp" BL_BINARY_DIR="${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME blasto_formats COMMAND bl_formats_tests)
