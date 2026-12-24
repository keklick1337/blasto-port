# The view's own arithmetic, without a device: camera, canvas, cuts, interpolation.
if(TARGET bl_scene)
    add_executable(bl_view_scene_tests ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp test_scene.cpp)
    target_include_directories(bl_view_scene_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(bl_view_scene_tests PRIVATE bl_scene)
    add_test(NAME view_scene COMMAND bl_view_scene_tests)
endif()
