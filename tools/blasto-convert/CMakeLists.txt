# blasto-convert: files of the disc into open ones and what of them goes back; says what is wrong with a level or a model
# made in another program.
add_executable(blasto-convert check.cpp main.cpp)
target_link_libraries(blasto-convert PRIVATE bl_import bl_open bl_formats)
target_compile_options(blasto-convert PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra>)
