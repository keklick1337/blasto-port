# Tests: every directory here with a CMakeLists.txt of its own is one test program (framework/sh_test.h has the macros
# and framework/main.cpp the runner: `<program> [name-substring]`).

# Every test may say that it had nothing to check. The property has to be set in the test's own directory (from outside
# only CMake 3.28 and newer can), so the command itself does it.
function(add_test)
    _add_test(${ARGV})
    if(ARGV0 STREQUAL "NAME")
        set_tests_properties(${ARGV1} PROPERTIES SKIP_RETURN_CODE 77)
    endif()
endfunction()

# The game's scripts are read from the repository, whatever an import of an older version still has.
add_compile_definitions(BL_GAMEDATA="${PROJECT_SOURCE_DIR}/gamedata")

file(GLOB _test_dirs CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*/CMakeLists.txt")
foreach(_file IN LISTS _test_dirs)
    get_filename_component(_dir "${_file}" DIRECTORY)
    add_subdirectory("${_dir}")
endforeach()
