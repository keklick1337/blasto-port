# The weapons against the original's own code, call by call.
if(TARGET oracle)
    add_executable(bl_weapons_tests ${PROJECT_SOURCE_DIR}/tests/framework/main.cpp weapons_oracle_test.cpp)
    target_include_directories(bl_weapons_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
    target_link_libraries(bl_weapons_tests PRIVATE bl_game oracle)
    target_compile_definitions(bl_weapons_tests PRIVATE BL_PROJECT_DIR="${PROJECT_SOURCE_DIR}")
    # Every case is an entry of its own, so that ctest -j runs them side by side.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS weapons_oracle_test.cpp)
    file(STRINGS weapons_oracle_test.cpp _cases REGEX "^SH_TEST\\(")
    foreach(_case IN LISTS _cases)
        string(REGEX REPLACE "^SH_TEST\\(([a-z0-9_]+)\\).*" "\\1" _case "${_case}")
        string(REGEX REPLACE "_equals?_the_original$|_like_the_original$" "" _name "${_case}")
        add_test(NAME blasto_weapons_${_name} COMMAND bl_weapons_tests ${_case})
    endforeach()
    # Whole levels with shooting, frame by frame beside the original; by hand but for this one.
    add_executable(bl_weapons_lockstep lockstep.cpp)
    target_link_libraries(bl_weapons_lockstep PRIVATE bl_game oracle)
    target_compile_definitions(bl_weapons_lockstep PRIVATE BL_PROJECT_DIR="${PROJECT_SOURCE_DIR}")
    add_test(NAME blasto_weapons_force_field
        COMMAND bl_weapons_lockstep ${CMAKE_BINARY_DIR}/gamedata SPORT2
            ${CMAKE_CURRENT_SOURCE_DIR}/sport2_force_field.txt 600 0 0 health)
endif()
# For shooting.py.
add_executable(play_weapons play_weapons.cpp)
target_link_libraries(play_weapons PRIVATE bl_lockstep)
add_executable(bl_weapons_soak soak.cpp)
target_link_libraries(bl_weapons_soak PRIVATE bl_game)
