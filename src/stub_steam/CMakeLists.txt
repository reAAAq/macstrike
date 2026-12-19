cmake_minimum_required(VERSION 3.16)
project(steam_api)

set(SRCDIR "${CMAKE_SOURCE_DIR}")
set(CMAKE_MODULE_PATH ${SRCDIR}/cmake)
include(${CMAKE_MODULE_PATH}/detect_platform.cmake)
include(${CMAKE_MODULE_PATH}/platform_dirs.cmake)

add_library(steam_api SHARED steam_api.cpp)
target_include_directories(steam_api PRIVATE "${SRCDIR}/public" "${SRCDIR}/public/tier0")

if(APPLE)
    set_target_properties(steam_api PROPERTIES
        PREFIX "lib"
        OUTPUT_NAME "steam_api"
        SUFFIX ".dylib"
        LIBRARY_OUTPUT_DIRECTORY "${SRCDIR}/../game/bin${PLATSUBDIR}"
    )
else()
    set_target_properties(steam_api PROPERTIES
        PREFIX "lib"
        OUTPUT_NAME "steam_api"
        SUFFIX ".so"
        LIBRARY_OUTPUT_DIRECTORY "${SRCDIR}/../game/bin${PLATSUBDIR}"
    )
endif()
