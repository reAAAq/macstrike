cmake_minimum_required(VERSION 3.16)
project(vaudio_miles_client)
set(SRCDIR "${CMAKE_SOURCE_DIR}")
set(CMAKE_MODULE_PATH ${SRCDIR}/cmake)

set(OUTBINNAME "vaudio_miles_client")
set(OUTBINDIR ${SRCDIR}/../game/bin)

include(${CMAKE_MODULE_PATH}/detect_platform.cmake)
include(${CMAKE_MODULE_PATH}/source_dll_base.cmake)

include_directories(
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${SRCDIR}/public"
    "${SRCDIR}/public/tier0"
    "${SRCDIR}/public/tier1"
    "${SRCDIR}/thirdparty/minimp3"
)

target_sources(${OUTBINNAME} PRIVATE
    "mp3codecs.cpp"
)

target_link_libraries(${OUTBINNAME} tier1_client interfaces_client libtier0_client libvstdlib_client)
