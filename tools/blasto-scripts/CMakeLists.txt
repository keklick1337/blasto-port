# blasto-scripts: translates the script modules of the disc, checks the result and lists the commands still to be
# written.
add_executable(blasto-scripts main.cpp)
target_link_libraries(blasto-scripts PRIVATE bl_scripts bl_game sh_log)
