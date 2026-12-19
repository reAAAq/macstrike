cmake_minimum_required(VERSION 3.16)
project(vaudio_celt_client LANGUAGES C CXX)
set(SRCDIR "${CMAKE_SOURCE_DIR}")
set(CMAKE_MODULE_PATH "${SRCDIR}/cmake")

# Source voice frames use the pre-Opus custom CELT API. Do not substitute
# Opus packets, which have a different bitstream even at the same bitrate.
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(xiph_celt
    URL https://downloads.xiph.org/releases/celt/celt-0.11.3.tar.gz
    URL_HASH SHA256=7e64815d4a8a009d0280ecd235ebd917da3abdcfd8f7d0812218c085f9480836)
FetchContent_MakeAvailable(xiph_celt)
set(libcelt "${xiph_celt_SOURCE_DIR}/libcelt")
# Source list from Xiph's libcelt/Makefile.am. The command-line tools
# need libogg, but the bare frame codec has no container dependency.
set(celt_sources bands.c celt.c cwrs.c entcode.c entdec.c entenc.c
    header.c kiss_fft.c laplace.c mathops.c mdct.c modes.c pitch.c
    plc.c quant_bands.c rate.c vq.c)
list(TRANSFORM celt_sources PREPEND "${libcelt}/")
add_library(macstrike_celt STATIC ${celt_sources})
set_target_properties(macstrike_celt PROPERTIES POSITION_INDEPENDENT_CODE ON
    C_VISIBILITY_PRESET hidden C_STANDARD 99)
target_compile_definitions(macstrike_celt PRIVATE CELT_BUILD CUSTOM_MODES
    FLOATING_POINT VAR_ARRAYS HAVE_LRINT HAVE_LRINTF HAVE_STDINT_H HAVE_INTTYPES_H)
target_include_directories(macstrike_celt PUBLIC "${libcelt}")

set(OUTBINNAME "vaudio_celt_client")
set(OUTBINDIR "${SRCDIR}/../game/bin")
include(${CMAKE_MODULE_PATH}/detect_platform.cmake)
include(${CMAKE_MODULE_PATH}/source_dll_base.cmake)
target_include_directories(${OUTBINNAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../frame_encoder"
    "${SRCDIR}/engine" "${SRCDIR}/engine/audio/public"
    "${SRCDIR}/public" "${SRCDIR}/public/tier0" "${SRCDIR}/public/tier1")
target_sources(${OUTBINNAME} PRIVATE
    voiceencoder_celt.cpp ../frame_encoder/voice_codec_frame.cpp)
target_link_libraries(${OUTBINNAME} PRIVATE macstrike_celt
    tier1_client interfaces_client libtier0_client libvstdlib_client)

if(UNIX)
    add_executable(voice_codec_test EXCLUDE_FROM_ALL voice_codec_test.cpp)
    target_include_directories(voice_codec_test PRIVATE
        "${SRCDIR}/engine/audio/public" "${SRCDIR}/public"
        "${SRCDIR}/public/tier0" "${SRCDIR}/public/tier1")
    target_link_libraries(voice_codec_test PRIVATE macstrike_celt ${CMAKE_DL_LIBS})
    add_dependencies(voice_codec_test vaudio_celt_client)
    add_test(NAME voice_celt COMMAND voice_codec_test $<TARGET_FILE:vaudio_celt_client>)
    if(APPLE)
        set_tests_properties(voice_celt PROPERTIES ENVIRONMENT
            "DYLD_LIBRARY_PATH=$<TARGET_FILE_DIR:vaudio_celt_client>")
    endif()
endif()
