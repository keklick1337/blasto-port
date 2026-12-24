# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)

# The version is set by hand in the VERSION file (MAJOR.MINOR.PATCH, or MAJOR.MINOR.PATCH-rc.1 before a release; the
# only place). Mods require the three numbers with "min_engine_version"; what follows them is only shown.
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/VERSION" SH_ENGINE_VERSION LIMIT_COUNT 1)
string(STRIP "${SH_ENGINE_VERSION}" SH_ENGINE_VERSION)
if(NOT SH_ENGINE_VERSION MATCHES "^((0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*))(-[0-9A-Za-z.-]+)?$")
    message(FATAL_ERROR "VERSION must hold MAJOR.MINOR.PATCH or MAJOR.MINOR.PATCH-rc.N, found '${SH_ENGINE_VERSION}'")
endif()
set(SH_ENGINE_VERSION "${CMAKE_MATCH_1}")
set(SH_ENGINE_PRERELEASE "${CMAKE_MATCH_5}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/VERSION")
project(BlastoPC VERSION ${SH_ENGINE_VERSION} LANGUAGES C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

# No CMAKE_BUILD_TYPE means -O0 for the whole game. RelWithDebInfo keeps -g for crash investigations. An explicit
# -DCMAKE_BUILD_TYPE wins.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
    message(STATUS "CMAKE_BUILD_TYPE unset -> defaulting to RelWithDebInfo")
endif()

# The game's fixed-point rules expect signed arithmetic to wrap, and the readers of the disc formats look at the
# same bytes through several record types. Both are undefined behaviour an optimizer may exploit.
add_compile_options(-fno-strict-aliasing -fwrapv)
# No fused multiply-add: arm64 would otherwise contract a*b+c into one rounding where x86-64 rounds twice.
add_compile_options(-ffp-contract=off)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# The test and tool targets name some module libraries twice to resolve their cycles; Apple's linker warns about
# every repeated one.
if(APPLE)
    include(CheckLinkerFlag)
    check_linker_flag(CXX "LINKER:-no_warn_duplicate_libraries" SH_LINKER_NO_DUPLICATE_WARNING)
    if(SH_LINKER_NO_DUPLICATE_WARNING)
        add_link_options("LINKER:-no_warn_duplicate_libraries")
    endif()
endif()

# =============================================================================
# Options
# =============================================================================
option(SH_ASAN "Build with AddressSanitizer" OFF)
option(SH_RELEASE "Build for a package: the C++ runtime inside the program, no paths of this machine in it" OFF)
set(SH_SDL3_SOURCE "" CACHE PATH "Source tree of SDL3 to compile in instead of the system's library (tools/deps/fetch.sh)")
option(SH_RHI_SDL3 "Fail the configure step without a SPIR-V compiler (needed by the SDL3 GPU and Vulkan backends)" OFF)

if(SH_ASAN)
    add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address)
endif()

if(SH_RELEASE)
    # The names of source files in assertions and messages begin at the project.
    foreach(_dir IN ITEMS "${SH_SDL3_SOURCE}=SDL3" "${CMAKE_BINARY_DIR}=build" "${PROJECT_SOURCE_DIR}=.")
        if(NOT _dir MATCHES "^=")
            add_compile_options("-ffile-prefix-map=${_dir}")
        endif()
    endforeach()
    # Line numbers for addr2line; tools/ci/package.sh keeps them beside the package, not in it.
    add_compile_options(-g1)
    # On macOS both belong to the system; the APK carries the runtime as libc++_shared.so.
    if(NOT APPLE AND NOT ANDROID)
        add_link_options(-static-libgcc $<$<LINK_LANGUAGE:CXX>:-static-libstdc++>)
    endif()
    set(CMAKE_SKIP_RPATH ON)
endif()

# Roots for #include: src/ and third_party/; generated headers (engine/version/engine_version_numbers.h).
include_directories("${PROJECT_SOURCE_DIR}/src" "${CMAKE_BINARY_DIR}/generated")

# =============================================================================
# Vendored libraries
# =============================================================================
add_library(sh_miniz STATIC "${PROJECT_SOURCE_DIR}/third_party/miniz/src/miniz.c")
target_include_directories(sh_miniz PUBLIC "${PROJECT_SOURCE_DIR}/third_party")
target_compile_options(sh_miniz PRIVATE -w)

# Lua 5.4. The generic ISO C luaconf (no LUA_USE_* define) keeps it portable and leaves out the loading of C
# libraries, which scripts must not do.
file(GLOB LUA_SOURCES "${PROJECT_SOURCE_DIR}/third_party/lua/src/*.c")
add_library(lua_static STATIC ${LUA_SOURCES})
target_include_directories(lua_static PUBLIC "${PROJECT_SOURCE_DIR}/third_party/lua/src")
target_compile_options(lua_static PRIVATE -w)
# A fixed hash seed: the order of pairs() is the same in every run and on every machine, which a simulation that has to
# replay (and to agree between players) needs.
target_compile_options(lua_static PRIVATE "-Dluai_makeseed(L)=0x5BA5707u")

# SDL3: window, GL context, input, audio, threads and the SDL3 GPU backend of the RHI. The system's, otherwise a
# source tree in third_party/SDL3 built inside the project. Code includes <SDL3/...>.
if(NOT SH_SDL3_SOURCE)
    if(NOT ANDROID)
        find_package(SDL3 3.2 CONFIG QUIET)
    endif()
    if(NOT SDL3_FOUND AND EXISTS "${PROJECT_SOURCE_DIR}/third_party/SDL3/CMakeLists.txt")
        set(SH_SDL3_SOURCE "${PROJECT_SOURCE_DIR}/third_party/SDL3")
    endif()
endif()
if(NOT SH_SDL3_SOURCE AND SDL3_FOUND)
    set(SH_SDL3_TARGET SDL3::SDL3)
    message(STATUS "SDL3: ${SDL3_VERSION} (${SDL3_DIR})")
elseif(EXISTS "${SH_SDL3_SOURCE}/CMakeLists.txt")
    # On Android SDL is a library of its own: its Java classes load it by name (android/).
    set(_sdl_shared OFF)
    set(_sdl_static ON)
    set(SH_SDL3_TARGET SDL3::SDL3-static)
    if(ANDROID)
        set(_sdl_shared ON)
        set(_sdl_static OFF)
        set(SH_SDL3_TARGET SDL3::SDL3-shared)
    endif()
    set(SDL_SHARED ${_sdl_shared} CACHE BOOL "" FORCE)
    set(SDL_STATIC ${_sdl_static} CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    add_subdirectory("${SH_SDL3_SOURCE}" "${CMAKE_BINARY_DIR}/third_party/SDL3" EXCLUDE_FROM_ALL)
    message(STATUS "SDL3: compiled in from ${SH_SDL3_SOURCE}")
else()
    message(FATAL_ERROR "SDL3 >= 3.2 not found: install its development files, or run tools/deps/fetch.sh to have it "
                        "compiled in")
endif()

enable_testing()

# Dear ImGui: the developer panels.
add_library(sh_imgui STATIC
    third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp third_party/imgui/backends/imgui_impl_sdl3.cpp)
target_include_directories(sh_imgui PUBLIC "${PROJECT_SOURCE_DIR}/third_party/imgui")
target_compile_definitions(sh_imgui PUBLIC IMGUI_DISABLE_DEMO_WINDOWS IMGUI_DISABLE_DEBUG_TOOLS
                                           IMGUI_DISABLE_OBSOLETE_FUNCTIONS)
target_link_libraries(sh_imgui PRIVATE ${SH_SDL3_TARGET})
target_compile_options(sh_imgui PRIVATE -w)

include("${PROJECT_SOURCE_DIR}/cmake/net.cmake")

# =============================================================================
# Modules. A directory joins the build when it has a CMakeLists.txt; targets may name each other in any order.
# =============================================================================
# The engine (from silent-hill-pc): targets sh_*.
# The game: bl_formats, bl_import, bl_game, bl_view, then the program BlastoPC.
# The tools and the tests run on the build machine; an Android build has nothing to run them on.
set(_desktop_modules tools tests)
if(ANDROID)
    set(_desktop_modules)
endif()
foreach(_module IN ITEMS
        src/formats
        src/engine
        src/media
        src/render
        src/audio
        src/input
        src/input/touch
        src/i18n
        src/net
        src/formats/blasto
        src/formats/open
        src/scripts
        src/import
        src/game
        src/session
        src/view
        src/editor
        src/app
        ${_desktop_modules})
    if(EXISTS "${PROJECT_SOURCE_DIR}/${_module}/CMakeLists.txt")
        add_subdirectory(${_module})
    endif()
endforeach()
