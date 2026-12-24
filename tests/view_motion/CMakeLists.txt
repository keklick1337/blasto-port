# The motion of the picture at several frame rates over real levels: the eye and what stands in the world move without
# a doubled or a reversed step. Needs the data of an import (tests/level/disc_world.h).
if(TARGET bl_view)
    add_executable(bl_view_motion_tests ../framework/main.cpp test_motion.cpp)
    target_include_directories(bl_view_motion_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests ${PROJECT_SOURCE_DIR}/tests/level)
    target_compile_definitions(bl_view_motion_tests PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
    target_link_libraries(bl_view_motion_tests PRIVATE bl_view)
    # What appears or vanishes from one picture to the next.
    add_executable(bl_pops pops.cpp)
    target_include_directories(bl_pops PRIVATE ${PROJECT_SOURCE_DIR}/tests ${PROJECT_SOURCE_DIR}/tests/level)
    target_compile_definitions(bl_pops PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
    target_link_libraries(bl_pops PRIVATE bl_view sh_device sh_png SDL3::SDL3)
    add_test(NAME view_motion COMMAND bl_view_motion_tests)
    add_executable(bl_pop_tests ../framework/main.cpp test_pops.cpp)
    target_include_directories(bl_pop_tests PRIVATE ${PROJECT_SOURCE_DIR}/tests ${PROJECT_SOURCE_DIR}/tests/level)
    target_compile_definitions(bl_pop_tests PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
    target_link_libraries(bl_pop_tests PRIVATE bl_view sh_device SDL3::SDL3)
    add_test(NAME view_pops COMMAND bl_pop_tests)
endif()
