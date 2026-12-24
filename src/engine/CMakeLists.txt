# The general services of the engine (docs/ENGINE.md). One target per folder.

# Regenerated on every build so the running program names the commit it is built from. The file changes only when the
# commit does.
add_custom_target(gen_build_info ALL
    COMMAND ${CMAKE_COMMAND}
        -DOUT_FILE=${CMAKE_BINARY_DIR}/sh_build_info.h
        -DVER_FILE=${CMAKE_BINARY_DIR}/sh_version.h
        -DENGINE_VERSION=${PROJECT_VERSION}
        -DENGINE_PRERELEASE=${SH_ENGINE_PRERELEASE}
        -DGIT_DIR=${PROJECT_SOURCE_DIR}
        -P ${PROJECT_SOURCE_DIR}/cmake/gen_build_info.cmake
    BYPRODUCTS ${CMAKE_BINARY_DIR}/sh_build_info.h ${CMAKE_BINARY_DIR}/sh_version.h
    COMMENT "Generating sh_build_info.h")

foreach(_module IN ITEMS log crash version utf8 platform desktop vfs mods hooks console config loop script devtools)
    add_subdirectory(${_module})
endforeach()
