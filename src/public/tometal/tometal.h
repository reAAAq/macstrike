//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// tometal.h - Public C++ interface for the Native DirectX 9 -> Apple Metal backend
//
//===================================================================================
#ifndef TOMETAL_H
#define TOMETAL_H

#include <stdint.h>
#include <stddef.h>
#include "tier0/platform.h"

#ifdef TOGL_DLL_EXPORT
	#define TOMETAL_INTERFACE DLL_EXPORT
#else
	#define TOMETAL_INTERFACE DLL_IMPORT
#endif

class CMetalContext;
class CMetalBuffer;
class CMetalTexture;
class CMetalShader;
class CMetalQuery;

// Returns true unless "-gl" is explicitly specified on the command line.
TOMETAL_INTERFACE bool ToMetal_IsEnabled();

// Returns true when an active CMetalContext device is currently alive.
TOMETAL_INTERFACE bool ToMetal_IsActive();
// -1 selects the device default. Changes are consumed at a frame boundary.
TOMETAL_INTERFACE void ToMetal_SetUberShaders( int mode );
TOMETAL_INTERFACE void ToMetal_GetUberShaderStats( bool &enabled, unsigned &shared, unsigned &specialized );

// Render-thread hooks, in order before and after popping the shared-depth mask.
TOMETAL_INTERFACE void ToMetal_CapturePlayerMask();
struct MetalPlayerRegion { int left, top, right, bottom; };
TOMETAL_INTERFACE void ToMetal_ApplyPlayerContrast( MetalPlayerRegion region );

// Queries Apple Silicon MTLDevice info without creating any OpenGL context.
TOMETAL_INTERFACE void ToMetal_FillAdapterInfo(
	char *pDriverOut, size_t driverLen,
	char *pDescOut, size_t descLen,
	uint64_t *pVideoMemoryBytesOut );

//-----------------------------------------------------------------------------
// RocketUI 2D HUD / Menu direct Metal render hooks (used when ToMetal_IsActive)
//-----------------------------------------------------------------------------
class ICallQueue;
// Evaluate RmlUi synchronously and queue only geometry for the render worker.
TOMETAL_INTERFACE void ToMetal_QueueUI( ICallQueue *queue, void (*render)() );
TOMETAL_INTERFACE void ToMetal_BeginUIFrame( int viewportWidth, int viewportHeight );
TOMETAL_INTERFACE void ToMetal_EndUIFrame();
TOMETAL_INTERFACE uintptr_t ToMetal_CreateUITexture( const uint8_t *pRGBA8, uint32_t width, uint32_t height );
TOMETAL_INTERFACE void ToMetal_ReleaseUITexture( uintptr_t hTexture );
TOMETAL_INTERFACE void ToMetal_EnableUIScissor( bool bEnable );
TOMETAL_INTERFACE void ToMetal_SetUIScissor( int x, int y, int width, int height );
TOMETAL_INTERFACE void ToMetal_SetUITransform( const float *pColumnMajor4x4 ); // NULL = identity
TOMETAL_INTERFACE void ToMetal_RenderUIGeometry(
	const void *pRmlVertices, int numVertices,
	const int *pIndices, int numIndices,
	uintptr_t hTexture,
	float translateX, float translateY );

#endif // TOMETAL_H
