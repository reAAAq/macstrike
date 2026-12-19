//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// dx9asmtomsl.h - DirectX 9 SM2.0 / SM3.0 Bytecode -> Metal Shading Language (MSL 2.4)
//
//===================================================================================
#ifndef TOMETAL_DX9ASMTOMSL_H
#define TOMETAL_DX9ASMTOMSL_H

#include <stdint.h>
#include <stddef.h>
#include <string>

enum EMetalSamplerType : uint32_t
{
	kMetalSamplerUnused = 0,
	kMetalSampler2D     = 1,
	kMetalSamplerCube   = 2,
	kMetalSampler3D     = 3,
};

struct DX9ToMSLOptions
{
	bool		bDoUserClipPlanes;
	int32_t		shadowDepthSamplerMask;
	uint32_t	centroidMask;
	const char	*debugLabel;

	DX9ToMSLOptions()
		: bDoUserClipPlanes( false )
		, shadowDepthSamplerMask( 0 )
		, centroidMask( 0 )
		, debugLabel( nullptr )
	{
	}
};

struct DX9ToMSLResult
{
	bool				bSuccess;
	bool				bIsVertexShader;
	uint32_t			majorVersion;
	uint32_t			minorVersion;
	std::string			mslSource;
	std::string			entryPointName;
	std::string			errorMessage;

	// Reflection metadata for zero-overhead Metal PSO & binding
	uint8_t				vtxAttribMap[16];	// (usage << 4) | usageIndex, or 0xBB if unused
	uint32_t			maxVertexAttribs;
	uint32_t			highWaterFloat;		// max float4 c# register index used + 1
	uint32_t			samplerMask;		// bit N = sampler N used
	uint32_t			samplerTypes[16];	// EMetalSamplerType
	uint32_t			shadowSamplerMask;	// bit N = depth2d<float> sample_compare
	uint32_t			colorOutputMask;	// bit 0..3 = oC0..oC3
	bool				bWritesDepth;		// oDepth written
	uint32_t			varyingTexCoordMask;// VS output or PS input texcoord bitmask
	uint32_t			varyingColorMask;	// VS output or PS input color bitmask (bits 0..1)
	bool				bUsesClipPlanes;
	bool				bUsesAlphaTest;

	DX9ToMSLResult();
};

// Translates a raw D3D9 SM2.0/SM3.0 DWORD token stream into compilable MSL 2.4 source.
// Returns true on success. Completely standalone (no OpenGL or Source engine dependencies).
bool TranslateDX9BytecodeToMSL(
	const uint32_t *pFunction,
	const DX9ToMSLOptions &options,
	DX9ToMSLResult &outResult );

#endif // TOMETAL_DX9ASMTOMSL_H
