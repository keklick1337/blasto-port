# The oracle: a developer's test program that runs the original executables. Never linked into the game.
# Builds as part of the project or alone: cmake -S tools/oracle -B .tmp/build-oracle -G Ninja
cmake_minimum_required(VERSION 3.20)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(blasto-oracle CXX)
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Release)
    endif()
endif()

add_library(oracle_core OBJECT
    src/cpu.cpp src/disc.cpp src/fields.cpp src/gpu.cpp src/gte.cpp src/hle.cpp src/machine.cpp src/png.cpp src/spu.cpp src/trace.cpp)
target_compile_features(oracle_core PUBLIC cxx_std_20)
# Only for the list of field names, src/game/state/fields.def.
target_include_directories(oracle_core PUBLIC src PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../src)
set_target_properties(oracle_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC)
    target_compile_options(oracle_core PRIVATE -Wall -Wextra -O2)
endif()

add_library(oracle STATIC $<TARGET_OBJECTS:oracle_core>)
target_compile_features(oracle PUBLIC cxx_std_20)
target_include_directories(oracle PUBLIC src)

add_executable(blasto-oracle src/main.cpp)
target_link_libraries(blasto-oracle PRIVATE oracle)

# C interface for oracle.py.
add_library(blasto_oracle SHARED src/capi.cpp)
target_link_libraries(blasto_oracle PRIVATE oracle)
