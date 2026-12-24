# By hand: they need imported data; bl_fuzz is meant for a build with sanitizers (docs/BUILDING.md).
foreach(_tool fuzz speed)
    add_executable(bl_${_tool} ${_tool}.cpp)
    target_include_directories(bl_${_tool} PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(bl_${_tool} PRIVATE bl_game)
    target_compile_options(bl_${_tool} PRIVATE -Wall -Wextra)
endforeach()
