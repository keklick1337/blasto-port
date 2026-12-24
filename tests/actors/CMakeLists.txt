# The actors against the original's own functions: animation, bones, senses, meshes, kinds of characters. Needs the disc,
# the data the import wrote and the snapshots of docs/ORACLE.md; skipped without them.
if(TARGET oracle)
    add_executable(test_actors_original test_original.cpp actor_bench.cpp ../level/original.cpp ../player/mirror.cpp
                                        ../framework/main.cpp)
    target_include_directories(test_actors_original PRIVATE ${PROJECT_SOURCE_DIR}/tests
                                                            ${PROJECT_SOURCE_DIR}/tests/level)
    target_compile_definitions(test_actors_original PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
    target_link_libraries(test_actors_original PRIVATE bl_game sh_log oracle)
    add_test(NAME actors_original COMMAND test_actors_original)
endif()
