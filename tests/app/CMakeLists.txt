# The program around the game: command line, input files, traces, what the menus remember.
add_executable(test_app movie_test.cpp session_test.cpp screens_test.cpp ../framework/main.cpp)
target_include_directories(test_app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../framework)
target_link_libraries(test_app PRIVATE bl_shell)
target_compile_definitions(test_app PRIVATE BL_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
add_test(NAME app COMMAND test_app)
