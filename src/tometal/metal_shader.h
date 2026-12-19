//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_shader.h - Compiled Metal Shader Wrapper & Varying-Linkage Patch Cache
//
//===================================================================================
#ifndef TOMETAL_SHADER_H
#define TOMETAL_SHADER_H

#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>
#include <unordered_map>

#include "metal_context.h"
#include "dx9asmtomsl.h"

#ifdef __OBJC__
@protocol MTLLibrary;
@protocol MTLFunction;
typedef id<MTLLibrary>	MetalLibraryHandle;
typedef id<MTLFunction>	MetalFunctionHandle;
#else
typedef void *MetalLibraryHandle;
typedef void *MetalFunctionHandle;
#endif

class CMetalShader
{
public:
	CMetalShader(
		CMetalContext *pCtx,
		const uint32_t *pBytecode,
		bool bExpectVertexShader,
		int32_t shadowDepthSamplerMask,
		uint32_t centroidMask,
		bool bDoUserClipPlanes,
		const char *pDebugLabel );
	~CMetalShader();

	bool IsValid() const { return m_mtlFunction != nullptr && m_transResult.bSuccess; }
	bool IsVertexShader() const { return m_transResult.bIsVertexShader; }

	uint64_t GetShaderHash() const { return m_nShaderHash; }
	const DX9ToMSLResult &GetReflection() const { return m_transResult; }
	const std::string &GetDebugLabel() const { return m_debugLabel; }
	MetalFunctionHandle GetMTLFunction() const { return m_mtlFunction; }
	MetalFunctionHandle GetPixelFunction( int alphaMode );

	// Returns a VS function guaranteed to declare all varyings requested by a paired PS.
	// Fast-path returns m_mtlFunction directly when masks are already satisfied.
	MetalFunctionHandle GetOrCreateMatchedVSFunction(
		uint32_t requiredTexCoordMask,
		uint32_t requiredColorMask );

private:
	uint64_t HashKey(
		const uint32_t *pBytecode, size_t dwordCount,
		bool bIsVS, int32_t shadowMask, uint32_t centroidMask, bool bClipPlanes ) const;

private:
	CMetalContext		*m_pCtx;
	DX9ToMSLResult		m_transResult;
	uint64_t			m_nShaderHash;
	std::string			m_debugLabel;
	std::string			m_baseMSLSource;

	MetalLibraryHandle	m_mtlLibrary;
	MetalFunctionHandle	m_mtlFunction;

	// Key: ((uint64_t)extraColorMask << 32) | extraTexCoordMask
	std::unordered_map<uint64_t, MetalFunctionHandle> m_patchedVSFuncs;
	MetalFunctionHandle m_pixelVariants[9] = {};
};

// Clear process-wide Metal shader library cache on context shutdown
void ToMetal_ClearShaderLibraryCache();

#endif // TOMETAL_SHADER_H
