# sh_input: keyboard, mouse and controllers as actions, their bindings and the prompts for them.
add_library(sh_input STATIC input.cpp stick_shape.cpp)
target_compile_features(sh_input PUBLIC cxx_std_20)
target_include_directories(sh_input PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_input PUBLIC sh_common ${SH_SDL3_TARGET} PRIVATE sh_config sh_log)
target_compile_options(sh_input PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
