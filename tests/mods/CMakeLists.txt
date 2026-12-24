# A level made from nothing, played in the program itself.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(TARGET BlastoPC AND Python3_Interpreter_FOUND)
    add_test(NAME blasto_new_level COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/new_level.py
        ${CMAKE_BINARY_DIR} ${CMAKE_CURRENT_BINARY_DIR}/work)
    set_tests_properties(blasto_new_level PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
endif()
