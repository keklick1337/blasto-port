add_library(sh_tim STATIC tim_file.cpp)
target_link_libraries(sh_tim PUBLIC sh_common)
target_compile_options(sh_tim PRIVATE -Wall -Wextra -Wpedantic)
