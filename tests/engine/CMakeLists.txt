# sh_tests: the engine's unit tests, one folder per module.
file(GLOB_RECURSE _sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp")
add_executable(sh_tests ../framework/main.cpp ${_sources})
target_include_directories(sh_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests" "${CMAKE_CURRENT_SOURCE_DIR}"
                                            "${PROJECT_SOURCE_DIR}/third_party")
# Files the tests write: in the build folder, so that two builds of one tree can be tested at once.
target_compile_definitions(sh_tests PRIVATE "SH_PROJECT_ROOT=\"${PROJECT_SOURCE_DIR}\"" "SH_TEST_SCRATCH=\"${CMAKE_BINARY_DIR}/test-files\"")
target_compile_options(sh_tests PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
target_link_libraries(sh_tests PRIVATE
    bl_shell sh_audio sh_audio_formats sh_common sh_config sh_console sh_crash sh_desktop sh_disc sh_fmv sh_frame sh_gfx
    sh_gltf sh_hooks sh_i18n sh_input sh_iso9660 sh_log sh_loop sh_miniz sh_mods sh_mods_console sh_net sh_png sh_post
    sh_script sh_tim sh_utf8 sh_vfs ${SH_SDL3_TARGET})
add_test(NAME sh_tests COMMAND sh_tests)
