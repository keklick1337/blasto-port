# What the debug menu and the console may do to a game: src/game/debug and src/app/game/debug_aids.
add_executable(test_debug_menu debug_aids_test.cpp debug_tools_test.cpp debug_texts_test.cpp ../framework/main.cpp)
target_include_directories(test_debug_menu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/.. ${CMAKE_CURRENT_SOURCE_DIR}/../framework)
target_link_libraries(test_debug_menu PRIVATE bl_shell)
target_compile_definitions(test_debug_menu PRIVATE BL_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
add_test(NAME debug_menu COMMAND test_debug_menu)
