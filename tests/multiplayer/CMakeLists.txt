# Several players in one world; needs the data the import made (tests/level/disc_world.h).
add_executable(test_multiplayer test_players.cpp ../framework/main.cpp)
target_include_directories(test_multiplayer PRIVATE ${PROJECT_SOURCE_DIR}/tests ${PROJECT_SOURCE_DIR}/tests/level)
target_compile_definitions(test_multiplayer PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
target_link_libraries(test_multiplayer PRIVATE bl_game sh_log)
add_test(NAME multiplayer COMMAND test_multiplayer)

# A host and clients of src/session/ with a bad network between them.
add_executable(test_session test_session.cpp ../framework/main.cpp)
target_include_directories(test_session PRIVATE ${PROJECT_SOURCE_DIR}/tests ${PROJECT_SOURCE_DIR}/tests/level)
target_compile_definitions(test_session PRIVATE BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")
target_link_libraries(test_session PRIVATE bl_session bl_game sh_log)
add_test(NAME session COMMAND test_session)
