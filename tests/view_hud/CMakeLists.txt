# The letters of menus and texts as outlines, without a device.
if(TARGET bl_view)
    add_executable(bl_view_hud_tests ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp letters_test.cpp)
    target_include_directories(bl_view_hud_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests/framework")
    target_link_libraries(bl_view_hud_tests PRIVATE bl_view sh_i18n)
    target_compile_definitions(bl_view_hud_tests PRIVATE BL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
    add_test(NAME view_hud COMMAND bl_view_hud_tests)
endif()
