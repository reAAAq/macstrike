//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_shader.mm - Compiled Metal Shader Wrapper & Varying-Linkage Patch Cache
//
//===================================================================================
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <string.h>
#include <sstream>
#include <mutex>

#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "togl/rendermechanism.h"

#include "metal_shader.h"

namespace
{
	struct CachedLibEntry
	{
		__strong id<MTLLibrary>  library;
		__strong id<MTLFunction> function;
		DX9ToMSLResult           reflection;
	};

	static std::mutex g_shaderCacheMutex;
	static std::unordered_map<uint64_t, CachedLibEntry> g_globalShaderLibCache;

	static uint64_t FNV1aUpdate( uint64_t h, const void *data, size_t len )
	{
		const uint8_t *p = (const uint8_t *)data;
		for ( size_t i = 0; i < len; ++i )
		{
			h ^= p[i];
			h *= 1099511628211ULL;
		}
		return h;
	}

	static size_t MeasureDX9BytecodeDwords( const uint32_t *pBytecode )
	{
		if ( !pBytecode )
			return 0;
		const uint32_t *cur = pBytecode;
		const uint32_t *endGuard = pBytecode + 65536;
		uint32_t ver = *cur++;
		if ( ( ver & 0xFFFF0000u ) != 0xFFFF0000u && ( ver & 0xFFFF0000u ) != 0xFFFE0000u )
			return 0;
		uint32_t major = ( ver >> 8 ) & 0xFFu;
		while ( cur < endGuard )
		{
			uint32_t tok = *cur++;
			uint32_t op = tok & 0xFFFFu;
			if ( op == 0xFFFFu )
				return (size_t)( cur - pBytecode );
			if ( op == 0xFFFEu )
			{
				uint32_t nSkip = ( tok >> 16 ) & 0x7FFFu;
				cur += nSkip;
			}
			else if ( major >= 2 )
			{
				uint32_t nLen = ( tok >> 24 ) & 0x0Fu;
				cur += nLen;
			}
		}
		return (size_t)( cur - pBytecode );
	}

	static id<MTLLibrary> CompileMSL( id<MTLDevice> dev, const std::string &src, const char *label, std::string &errOut )
	{
		@autoreleasepool
		{
			NSString *nsSrc = [NSString stringWithUTF8String:src.c_str()];
			if ( !nsSrc )
			{
				errOut = "Invalid UTF-8 MSL source";
				return nil;
			}
			MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
			if ( @available( macOS 11.0, * ) )
			{
				opts.languageVersion = MTLLanguageVersion2_4;
			}
			if ( @available( macOS 12.0, * ) )
			{
				opts.fastMathEnabled = YES;
			}
			NSError *error = nil;
			id<MTLLibrary> lib = [dev newLibraryWithSource:nsSrc options:opts error:&error];
			if ( !lib )
			{
				errOut = error ? [[error localizedDescription] UTF8String] : "Unknown MSL compile error";
				Warning( "[ToMetal] MSL compile failed for '%s': %s\n", label ? label : "?", errOut.c_str() );
				return nil;
			}
			if ( label && label[0] )
			{
				lib.label = [NSString stringWithUTF8String:label];
			}
			return lib;
		}
	}
} // anonymous namespace

// -1 keeps the D3D9 alpha comparison dynamic. Values 1..8
// specialize one comparison while leaving its reference value dynamic.
static id<MTLFunction> MakePixelFunction( id<MTLLibrary> library, int mode )
{
	MTLFunctionConstantValues *values = [[MTLFunctionConstantValues alloc] init];
	[values setConstantValue:&mode type:MTLDataTypeInt atIndex:0];
	NSError *err = nil;
	id<MTLFunction> fn = [library newFunctionWithName:@"ps_main" constantValues:values error:&err];
	if ( !fn )
		Warning( "[ToMetal] Pixel shader variant %d failed: %s\n", mode, err.localizedDescription.UTF8String );
	return fn;
}

MetalFunctionHandle CMetalShader::GetPixelFunction( int alphaMode )
{
	if ( !m_transResult.bUsesAlphaTest || alphaMode < 1 || alphaMode > 8 )
		return m_mtlFunction;
	auto &fn = m_pixelVariants[alphaMode];
	if ( !fn )
	{
		fn = MakePixelFunction( m_mtlLibrary, alphaMode );
		if ( !fn )
			fn = m_mtlFunction;
	}
	return fn;
}

void ToMetal_ClearShaderLibraryCache()
{
	std::lock_guard<std::mutex> lock( g_shaderCacheMutex );
	g_globalShaderLibCache.clear();
}

uint64_t CMetalShader::HashKey(
	const uint32_t *pBytecode, size_t dwordCount,
	bool bIsVS, int32_t shadowMask, uint32_t centroidMask, bool bClipPlanes ) const
{
	uint64_t h = 14695981039346656037ULL;
	h = FNV1aUpdate( h, pBytecode, dwordCount * sizeof( uint32_t ) );
	uint32_t meta[4] = {
		bIsVS ? 1u : 0u,
		(uint32_t)shadowMask,
		centroidMask,
		bClipPlanes ? 1u : 0u,
	};
	h = FNV1aUpdate( h, meta, sizeof( meta ) );
	return h;
}

CMetalShader::CMetalShader(
	CMetalContext *pCtx,
	const uint32_t *pBytecode,
	bool bExpectVertexShader,
	int32_t shadowDepthSamplerMask,
	uint32_t centroidMask,
	bool bDoUserClipPlanes,
	const char *pDebugLabel )
	: m_pCtx( pCtx )
	, m_nShaderHash( 0 )
	, m_debugLabel( pDebugLabel ? pDebugLabel : "" )
	, m_mtlLibrary( nil )
	, m_mtlFunction( nil )
{
	if ( !pCtx || !pCtx->GetMTLDevice() || !pBytecode )
		return;

	size_t dwords = MeasureDX9BytecodeDwords( pBytecode );
	if ( dwords == 0 )
	{
		Warning( "[ToMetal] Invalid D3D9 bytecode header for '%s'\n", m_debugLabel.c_str() );
		return;
	}

	m_nShaderHash = HashKey( pBytecode, dwords, bExpectVertexShader, shadowDepthSamplerMask, centroidMask, bDoUserClipPlanes );

	// Fast lookup in global cache
	{
		std::lock_guard<std::mutex> lock( g_shaderCacheMutex );
		auto it = g_globalShaderLibCache.find( m_nShaderHash );
		if ( it != g_globalShaderLibCache.end() )
		{
			m_mtlLibrary = it->second.library;
			m_mtlFunction = it->second.function;
			m_transResult = it->second.reflection;
			m_baseMSLSource = m_transResult.mslSource;
			return;
		}
	}

	DX9ToMSLOptions opts;
	opts.bDoUserClipPlanes = bDoUserClipPlanes;
	opts.shadowDepthSamplerMask = shadowDepthSamplerMask;
	opts.centroidMask = centroidMask;
	opts.debugLabel = m_debugLabel.empty() ? nullptr : m_debugLabel.c_str();

	if ( !TranslateDX9BytecodeToMSL( pBytecode, opts, m_transResult ) )
	{
		Warning( "[ToMetal] dx9asmtomsl failed for '%s': %s\n",
			m_debugLabel.c_str(), m_transResult.errorMessage.c_str() );
		return;
	}

	if ( m_transResult.bIsVertexShader != bExpectVertexShader )
	{
		Warning( "[ToMetal] Shader stage mismatch for '%s'\n", m_debugLabel.c_str() );
		m_transResult.bSuccess = false;
		return;
	}

	m_baseMSLSource = m_transResult.mslSource;

	std::string compileErr;
	id<MTLLibrary> lib = CompileMSL( pCtx->GetMTLDevice(), m_baseMSLSource, m_debugLabel.c_str(), compileErr );
	if ( !lib )
	{
		m_transResult.bSuccess = false;
		m_transResult.errorMessage = compileErr;
		return;
	}

	NSString *entryName = [NSString stringWithUTF8String:m_transResult.entryPointName.c_str()];
	id<MTLFunction> fn = m_transResult.bUsesAlphaTest ? MakePixelFunction( lib, -1 ) : [lib newFunctionWithName:entryName];
	if ( !fn )
	{
		Warning( "[ToMetal] Entry point '%s' missing in '%s'\n",
			m_transResult.entryPointName.c_str(), m_debugLabel.c_str() );
		m_transResult.bSuccess = false;
		return;
	}

	m_mtlLibrary = lib;
	m_mtlFunction = fn;

	// Store in global cache
	{
		std::lock_guard<std::mutex> lock( g_shaderCacheMutex );
		CachedLibEntry entry;
		entry.library = lib;
		entry.function = fn;
		entry.reflection = m_transResult;
		g_globalShaderLibCache.emplace( m_nShaderHash, std::move( entry ) );
	}
}

CMetalShader::~CMetalShader()
{
	if ( m_pCtx )
	{
		m_pCtx->ScrubShaderReference( this );
	}
	m_patchedVSFuncs.clear();
	m_mtlFunction = nil;
	m_mtlLibrary = nil;
}

MetalFunctionHandle CMetalShader::GetOrCreateMatchedVSFunction(
	uint32_t requiredTexCoordMask,
	uint32_t requiredColorMask )
{
	if ( !m_transResult.bIsVertexShader || !m_mtlFunction )
		return m_mtlFunction;

	uint32_t extraTC = requiredTexCoordMask & ~m_transResult.varyingTexCoordMask;
	uint32_t extraCol = ( requiredColorMask & 0x3u ) & ~m_transResult.varyingColorMask;
	if ( extraTC == 0 && extraCol == 0 )
		return m_mtlFunction;

	uint64_t key = ( (uint64_t)extraCol << 32 ) | (uint64_t)extraTC;
	auto it = m_patchedVSFuncs.find( key );
	if ( it != m_patchedVSFuncs.end() )
		return it->second;

	// Patch VSOut struct to declare zero-initialized missing varyings (`VSOut out = {};` zeroes them!)
	std::string patched = m_baseMSLSource;
	const std::string marker = "struct VSOut {\n";
	size_t pos = patched.find( marker );
	if ( pos == std::string::npos )
	{
		m_patchedVSFuncs[key] = m_mtlFunction;
		return m_mtlFunction;
	}

	std::ostringstream insert;
	for ( uint32_t i = 0; i < 2; ++i )
	{
		if ( extraCol & ( 1u << i ) )
		{
			insert << "    float4 oD" << i << " [[user(color" << i << ")]];\n";
		}
	}
	for ( uint32_t i = 0; i < 16; ++i )
	{
		if ( extraTC & ( 1u << i ) )
		{
			insert << "    float4 oT" << i << " [[user(texcoord" << i << ")]];\n";
		}
	}
	patched.insert( pos + marker.size(), insert.str() );

	std::string err;
	std::string label = m_debugLabel + "_patched";
	id<MTLLibrary> lib = CompileMSL( m_pCtx->GetMTLDevice(), patched, label.c_str(), err );
	id<MTLFunction> fn = lib ? [lib newFunctionWithName:@"vs_main"] : nil;
	if ( !fn )
	{
		fn = m_mtlFunction;
	}
	m_patchedVSFuncs[key] = fn;
	return fn;
}
