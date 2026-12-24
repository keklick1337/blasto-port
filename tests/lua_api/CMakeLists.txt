# docs/LUA-API.md describes every command, event and field that scripts have, and is up to date.
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME blasto_lua_api COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/scripts/gen_lua_api.py --check)
endif()
