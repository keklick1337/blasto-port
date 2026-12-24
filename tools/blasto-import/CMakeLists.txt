# blasto-import: the import of the first start as a command.
add_executable(blasto-import main.cpp)
target_link_libraries(blasto-import PRIVATE bl_import)
