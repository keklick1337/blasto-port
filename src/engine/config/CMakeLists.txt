# sh_config: typed settings kept in config.cfg, and their console commands.
add_library(sh_config STATIC config.cpp config_console.cpp)
target_compile_features(sh_config PUBLIC cxx_std_20)
target_include_directories(sh_config PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_config PUBLIC sh_common sh_console)
target_compile_options(sh_config PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
