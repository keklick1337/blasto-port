# The controls on a touch screen: places, gestures, pictures, which of them show, what they do to the actions.
add_executable(test_touch touch_test.cpp play_controls_test.cpp ../framework/main.cpp)
target_include_directories(test_touch PRIVATE ${PROJECT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../framework)
target_link_libraries(test_touch PRIVATE bl_shell sh_touch)
target_compile_definitions(test_touch PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
add_test(NAME touch COMMAND test_touch)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(TARGET BlastoPC AND Python3_Interpreter_FOUND)
    add_test(NAME touch_in_game COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/turns_view.py $<TARGET_FILE:BlastoPC>)
endif()
