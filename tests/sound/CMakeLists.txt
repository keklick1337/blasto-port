# The sound part: what the simulation decides (banks, choices, fades, lengths) and what the view makes of it. The tests
# that need the disc's files read an import of it (tests/framework/disc_data.h) and are skipped without it.
file(GLOB BL_SOUND_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*_test.cpp")
add_executable(bl_sound_tests ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp ${BL_SOUND_TESTS})
target_include_directories(bl_sound_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_compile_definitions(bl_sound_tests PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
target_link_libraries(bl_sound_tests PRIVATE bl_view bl_game sh_audio sh_log)
add_test(NAME blasto_sound COMMAND bl_sound_tests)
