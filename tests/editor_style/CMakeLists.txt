# The look of the editor without a window: scale, fonts, texts, toasts, and every widget drawn once.
if(TARGET bl_editor_style)
    add_executable(bl_editor_style_tests ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp style_test.cpp)
    target_include_directories(bl_editor_style_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(bl_editor_style_tests PRIVATE bl_editor_style sh_i18n)
    add_test(NAME editor_style COMMAND bl_editor_style_tests)
endif()
