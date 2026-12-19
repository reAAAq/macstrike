#//-----------------------------------------------------------------------------
#//	TOGL.VPC
#//
#//	Project Script
#//-----------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.16)
project(libtogl_client)
set(SRCDIR "${CMAKE_SOURCE_DIR}")
set(CMAKE_MODULE_PATH ${SRCDIR}/cmake)
set(OUTBINNAME "libtogl_client") #also the target name
set(OUTBINDIR ${SRCDIR}/../game/bin)

set(TOGL_SRCDIR "${SRCDIR}/togl")
set(TOGL_INCDIR "${SRCDIR}/public/togl")

include(${CMAKE_MODULE_PATH}/detect_platform.cmake)
include(${CMAKE_MODULE_PATH}/source_dll_base.cmake)

include_directories("../")
include_directories("../public/togl")
if( OSXALL AND EXISTS "/opt/homebrew/include/SDL2" )
    include_directories("/opt/homebrew/include/SDL2")
endif()

if(OSXALL)
    add_definitions(-DTOGL_DLL_EXPORT)
else()
    add_definitions(-DTOGL_DLL_EXPORT -DPROTECTED_THINGS_ENABLE -Dstrncpy=use_Q_strncpy_instead -D_snprintf=use_Q_snprintf_instead)
endif()

if(POSIX)
    target_compile_options(${OUTBINNAME} PRIVATE -fpic -fno-semantic-interposition -Wno-narrowing)
endif()

#//-----------------------------------------------------------------------------
#// Sources & Headers
#//-----------------------------------------------------------------------------
if( GL )
    #source
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/dx9asmtogl2.cpp")
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/dxabstract.cpp")
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/glentrypoints.cpp")
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/glmgr.cpp")
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/glmgrbasics.cpp")
    if( OSXALL )
        #source
        target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/glmgrcocoa.mm")
        add_executable(tometal_shader_test EXCLUDE_FROM_ALL
            "${SRCDIR}/tometal/tests/shader_translation.cpp"
            "${SRCDIR}/tometal/dx9asmtomsl.cpp"
        )
        # The translator is standalone. Drop the directory's implicit engine
        # libraries so the test can run directly from the build directory.
        set_property(TARGET tometal_shader_test PROPERTY LINK_LIBRARIES "")
        add_executable(tometal_mailbox_test EXCLUDE_FROM_ALL
            "${SRCDIR}/tometal/tests/frame_mailbox.cpp")
        set_property(TARGET tometal_mailbox_test PROPERTY LINK_LIBRARIES "")
        set(TOMETAL_OBJCXX
            "${SRCDIR}/tometal/metal_context.mm"
            "${SRCDIR}/tometal/metal_display_link.mm"
            "${SRCDIR}/tometal/metal_buffer.mm"
            "${SRCDIR}/tometal/metal_texture.mm"
            "${SRCDIR}/tometal/metal_shader.mm"
            "${SRCDIR}/tometal/metal_pipeline.mm"
            "${SRCDIR}/tometal/metal_query.mm"
            "${SRCDIR}/tometal/metal_ui.mm"
            "${SRCDIR}/tometal/metal_player_contrast.mm"
        )
        target_sources(${OUTBINNAME} PRIVATE ${TOMETAL_OBJCXX} "${SRCDIR}/tometal/dx9asmtomsl.cpp")
        set_source_files_properties(${TOMETAL_OBJCXX} PROPERTIES COMPILE_FLAGS "-fobjc-arc")
        if( OSX32 )
            target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/intelglmallocworkaround.cpp")
            target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/mach_override.c")
        endif()
    endif()
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/cglmtex.cpp")
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/cglmfbo.cpp")
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/cglmprogram.cpp")
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/cglmbuffer.cpp")
    target_sources(${OUTBINNAME} PRIVATE "${TOGL_SRCDIR}/cglmquery.cpp")


endif()


#//-----------------------------------------------------------------------------
#// Link
#//-----------------------------------------------------------------------------

target_link_libraries(${OUTBINNAME} tier2_client libvstdlib_client mathlib_client )
if( OSXALL )
    target_link_libraries(${OUTBINNAME} appframework_client SDL2 "-framework Metal" "-framework QuartzCore" "-framework Foundation" "-framework OpenGL" "-framework Cocoa" "-framework Carbon" "-framework IOKit")
endif()
