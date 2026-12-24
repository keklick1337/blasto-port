# The game played from its first level to the end by Lua scripts (docs/WALKTHROUGH.md); needs the data of an import.
add_executable(bl_playthrough main.cpp pilot.cpp)
target_include_directories(bl_playthrough PRIVATE ${PROJECT_SOURCE_DIR}/src ${PROJECT_SOURCE_DIR}/tests)
target_link_libraries(bl_playthrough PRIVATE bl_shell lua_static)
target_compile_definitions(bl_playthrough PRIVATE BL_PLAY_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}"
                                                  BL_WORK_DIR="${PROJECT_SOURCE_DIR}/.tmp")

function(blasto_playthrough name)
    add_test(NAME playthrough_${name} COMMAND bl_playthrough ${ARGN})
    set_tests_properties(playthrough_${name} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
endfunction()

blasto_playthrough(game game.lua)
blasto_playthrough(game_with_everything game.lua all)
foreach(level SPORT1 SPORT2 SPORT3 DESERT1 CITY1 SPIRE1 FORT1 FORT7 CITY3 FORT8)
    blasto_playthrough(${level} level.lua ${level} all)
endforeach()
blasto_playthrough(FORT5 level.lua FORT5)
foreach(name secrets hub giant game_over drown pause)
    blasto_playthrough(${name} extras.lua ${name})
endforeach()
