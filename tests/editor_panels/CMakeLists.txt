# The panels of the editor: the logic of the script editor and the writing of files without the disc, and with an import
# (BLASTO_DATA) every script, texture, model and sound.
if(TARGET bl_editor_panels)
    file(GLOB BL_PANEL_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*.cpp")
    add_executable(bl_editor_panels_tests ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp ${BL_PANEL_TESTS})
    target_include_directories(bl_editor_panels_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_compile_definitions(bl_editor_panels_tests PRIVATE BLASTO_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
    target_link_libraries(bl_editor_panels_tests PRIVATE bl_editor_panels sh_i18n sh_mods)
    add_test(NAME editor_panels COMMAND bl_editor_panels_tests)
endif()
