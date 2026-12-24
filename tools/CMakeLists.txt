# Command line tools: every directory here with a CMakeLists.txt.
file(GLOB _tool_dirs CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*/CMakeLists.txt")
# The oracle and the tests against it are for developers and need <format>, which the compiler of the packages (GCC 12)
# has not.
include(CheckIncludeFileCXX)
check_include_file_cxx(format BL_HAVE_FORMAT -std=c++20)
if(NOT BL_HAVE_FORMAT)
    message(STATUS "The C++ library has no <format>: no oracle, and no tests beside it")
    list(FILTER _tool_dirs EXCLUDE REGEX "/oracle/")
endif()
foreach(_file IN LISTS _tool_dirs)
    get_filename_component(_dir "${_file}" DIRECTORY)
    add_subdirectory("${_dir}")
endforeach()
