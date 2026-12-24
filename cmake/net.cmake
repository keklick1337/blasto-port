# SPDX-License-Identifier: GPL-3.0-or-later
#
# The transport of a network game: libdatachannel (MPL-2.0, WebRTC data channels without media) over Mbed TLS
# (Apache-2.0). Their sources are not in the repository: with -DSH_NET=ON they are taken from SH_NET_DEPS
# (libdatachannel v0.25.0 with its submodules plog, usrsctp and libjuice; mbedtls v3.6.8 with framework). Without them
# src/net is only the message format and the simulated bad network, and transport_available() is false.
option(SH_NET "Build the network transport" OFF)
set(SH_NET_DEPS "${PROJECT_SOURCE_DIR}/third_party/deps/src" CACHE PATH "Folder of libdatachannel/ and mbedtls/")
set(SH_HAVE_DATACHANNEL OFF)
set(_sh_ldc_src "${SH_NET_DEPS}/libdatachannel")
set(_sh_mbedtls_src "${SH_NET_DEPS}/mbedtls")
if(SH_NET)
    if(EXISTS "${_sh_ldc_src}/CMakeLists.txt" AND EXISTS "${_sh_mbedtls_src}/CMakeLists.txt")
        # Mbed TLS: the library only, static, no programs and no tests.
        set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
        set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
        set(USE_STATIC_MBEDTLS_LIBRARY ON CACHE BOOL "" FORCE)
        set(USE_SHARED_MBEDTLS_LIBRARY OFF CACHE BOOL "" FORCE)
        set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)
        set(GEN_FILES OFF CACHE BOOL "" FORCE)
        add_subdirectory("${_sh_mbedtls_src}" "${CMAKE_BINARY_DIR}/third_party/mbedtls" EXCLUDE_FROM_ALL)
        # One configuration for the library and everything that reads its headers (the structures depend on it).
        target_compile_definitions(mbedcrypto PUBLIC
            "MBEDTLS_USER_CONFIG_FILE=\"${PROJECT_SOURCE_DIR}/cmake/mbedtls_user_config.h\"")
        if(NOT TARGET MbedTLS::MbedTLS)
            add_library(MbedTLS::MbedTLS INTERFACE IMPORTED)
            set_target_properties(MbedTLS::MbedTLS PROPERTIES INTERFACE_LINK_LIBRARIES "mbedtls;mbedx509;mbedcrypto")
        endif()
        # libdatachannel: the static library with its own libjuice and usrsctp, no media (no SRTP), no examples.
        set(USE_MBEDTLS ON CACHE BOOL "" FORCE)
        set(NO_MEDIA ON CACHE BOOL "" FORCE)
        set(NO_EXAMPLES ON CACHE BOOL "" FORCE)
        set(NO_TESTS ON CACHE BOOL "" FORCE)
        set(USE_NICE OFF CACHE BOOL "" FORCE)
        set(PREFER_SYSTEM_LIB OFF CACHE BOOL "" FORCE)
        set(_sh_shared_before "${BUILD_SHARED_LIBS}")
        set(BUILD_SHARED_LIBS OFF)
        add_subdirectory("${_sh_ldc_src}" "${CMAKE_BINARY_DIR}/third_party/libdatachannel" EXCLUDE_FROM_ALL)
        set(BUILD_SHARED_LIBS "${_sh_shared_before}")
        foreach(_sh_dep IN ITEMS datachannel-static juice-static usrsctp mbedtls mbedx509 mbedcrypto)
            if(TARGET ${_sh_dep} AND NOT MSVC)
                target_compile_options(${_sh_dep} PRIVATE -w)
            endif()
        endforeach()
        if(MINGW AND TARGET usrsctp)
            target_compile_options(usrsctp PRIVATE -include "${PROJECT_SOURCE_DIR}/cmake/usrsctp_mingw.h")
        endif()
        set(SH_HAVE_DATACHANNEL ON)
        message(STATUS "Network transport: libdatachannel and Mbed TLS from ${SH_NET_DEPS}")
    else()
        message(FATAL_ERROR "SH_NET=ON, but ${SH_NET_DEPS} has no libdatachannel or mbedtls")
    endif()
endif()
