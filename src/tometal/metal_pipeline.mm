//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_pipeline.mm - PSO / BinaryArchive Cache, TBDR Render Passes, & Draw Engine
//
//===================================================================================
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <string.h>
#include <errno.h>
#include <stdio.h>
#include <math.h>
#include <algorithm>
#include <vector>
#include <atomic>

#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "togl/rendermechanism.h"

#include "metal_context.h"
#include "metal_texture.h"
#include "metal_shader.h"
#include "metal_buffer.h"

//-----------------------------------------------------------------------------
// Internal MSL Clear Quad Shader (used for partial-rect or mid-pass clears)
//-----------------------------------------------------------------------------
static NSString *const kToMetalClearMSL = @R"MSL(
#include <metal_stdlib>
using namespace metal;

struct ClearUniforms
{
	float4 ndcRect; // (x0, y0, x1 - x0, y1 - y0)
	float4 color;
	float  depth;
	float  pad[3];
};

struct ClearVSOut
{
	float4 pos [[position]];
};

vertex ClearVSOut tometal_clear_vs(
	uint vid [[vertex_id]],
	constant ClearUniforms &u [[buffer(0)]] )
{
	float2 corner = float2( (vid == 1 || vid == 3) ? 1.0 : 0.0, (vid >= 2) ? 1.0 : 0.0 );
	ClearVSOut out;
	float2 ndc = u.ndcRect.xy + corner * u.ndcRect.zw;
	out.pos = float4( ndc.x, ndc.y, u.depth, 1.0 );
	return out;
}

fragment float4 tometal_clear_ps(
	ClearVSOut in [[stage_in]],
	constant ClearUniforms &u [[buffer(0)]] )
{
	return u.color;
}
)MSL";

namespace
{
	static inline uint64_t HashMix( uint64_t h, const void *data, size_t len )
	{
		const uint8_t *p = (const uint8_t *)data;
		for ( size_t i = 0; i < len; ++i )
		{
			h ^= p[i];
			h *= 1099511628211ULL;
		}
		return h;
	}

	static MTLBlendFactor ToMTLBlendFactor( uint32_t d3d )
	{
		switch ( d3d )
		{
			case D3DBLEND_ZERO:            return MTLBlendFactorZero;
			case D3DBLEND_ONE:             return MTLBlendFactorOne;
			case D3DBLEND_SRCCOLOR:        return MTLBlendFactorSourceColor;
			case D3DBLEND_INVSRCCOLOR:     return MTLBlendFactorOneMinusSourceColor;
			case D3DBLEND_SRCALPHA:        return MTLBlendFactorSourceAlpha;
			case D3DBLEND_INVSRCALPHA:     return MTLBlendFactorOneMinusSourceAlpha;
			case D3DBLEND_DESTALPHA:       return MTLBlendFactorDestinationAlpha;
			case D3DBLEND_INVDESTALPHA:    return MTLBlendFactorOneMinusDestinationAlpha;
			case D3DBLEND_DESTCOLOR:       return MTLBlendFactorDestinationColor;
			case D3DBLEND_INVDESTCOLOR:    return MTLBlendFactorOneMinusDestinationColor;
			case D3DBLEND_SRCALPHASAT:     return MTLBlendFactorSourceAlphaSaturated;
			case D3DBLEND_BLENDFACTOR:     return MTLBlendFactorBlendColor;
			default:                       return MTLBlendFactorOne;
		}
	}

	static MTLBlendOperation ToMTLBlendOp( uint32_t d3d )
	{
		switch ( d3d )
		{
			case D3DBLENDOP_ADD:         return MTLBlendOperationAdd;
			case D3DBLENDOP_SUBTRACT:    return MTLBlendOperationSubtract;
			case D3DBLENDOP_REVSUBTRACT: return MTLBlendOperationReverseSubtract;
			case D3DBLENDOP_MIN:         return MTLBlendOperationMin;
			case D3DBLENDOP_MAX:         return MTLBlendOperationMax;
			default:                     return MTLBlendOperationAdd;
		}
	}

	static MTLCompareFunction ToMTLCompareFunc( uint32_t d3d )
	{
		switch ( d3d )
		{
			case D3DCMP_NEVER:        return MTLCompareFunctionNever;
			case D3DCMP_LESS:         return MTLCompareFunctionLess;
			case D3DCMP_EQUAL:        return MTLCompareFunctionEqual;
			case D3DCMP_LESSEQUAL:    return MTLCompareFunctionLessEqual;
			case D3DCMP_GREATER:      return MTLCompareFunctionGreater;
			case D3DCMP_NOTEQUAL:     return MTLCompareFunctionNotEqual;
			case D3DCMP_GREATEREQUAL: return MTLCompareFunctionGreaterEqual;
			case D3DCMP_ALWAYS:       return MTLCompareFunctionAlways;
			default:                  return MTLCompareFunctionAlways;
		}
	}

	static MTLStencilOperation ToMTLStencilOp( uint32_t d3d )
	{
		switch ( d3d )
		{
			case D3DSTENCILOP_KEEP:    return MTLStencilOperationKeep;
			case D3DSTENCILOP_ZERO:    return MTLStencilOperationZero;
			case D3DSTENCILOP_REPLACE: return MTLStencilOperationReplace;
			case D3DSTENCILOP_INCRSAT: return MTLStencilOperationIncrementClamp;
			case D3DSTENCILOP_DECRSAT: return MTLStencilOperationDecrementClamp;
			case D3DSTENCILOP_INVERT:  return MTLStencilOperationInvert;
			case D3DSTENCILOP_INCR:    return MTLStencilOperationIncrementWrap;
			case D3DSTENCILOP_DECR:    return MTLStencilOperationDecrementWrap;
			default:                   return MTLStencilOperationKeep;
		}
	}

	static MTLSamplerAddressMode ToMTLAddressMode( uint32_t d3d )
	{
		switch ( d3d )
		{
			case D3DTADDRESS_WRAP:       return MTLSamplerAddressModeRepeat;
			case D3DTADDRESS_CLAMP:      return MTLSamplerAddressModeClampToEdge;
			case D3DTADDRESS_BORDER:     return MTLSamplerAddressModeClampToBorderColor;
			default:                     return MTLSamplerAddressModeRepeat;
		}
	}

	static MTLVertexFormat ToMTLVertexFormat( uint8_t d3dType, uint32_t &byteSizeOut )
	{
		switch ( d3dType )
		{
			case D3DDECLTYPE_FLOAT1:    byteSizeOut = 4;  return MTLVertexFormatFloat;
			case D3DDECLTYPE_FLOAT2:    byteSizeOut = 8;  return MTLVertexFormatFloat2;
			case D3DDECLTYPE_FLOAT3:    byteSizeOut = 12; return MTLVertexFormatFloat3;
			case D3DDECLTYPE_FLOAT4:    byteSizeOut = 16; return MTLVertexFormatFloat4;
			// imesh.h already swaps R/B and bone indices for DX_TO_GL_ABSTRACTION.
			case D3DDECLTYPE_D3DCOLOR:  byteSizeOut = 4;  return MTLVertexFormatUChar4Normalized;
			case D3DDECLTYPE_UBYTE4:    byteSizeOut = 4;  return MTLVertexFormatUChar4;
			case D3DDECLTYPE_SHORT2:    byteSizeOut = 4;  return MTLVertexFormatShort2;
			case D3DDECLTYPE_SHORT4:    byteSizeOut = 8;  return MTLVertexFormatShort4;
			case D3DDECLTYPE_UBYTE4N:   byteSizeOut = 4;  return MTLVertexFormatUChar4Normalized;
			case D3DDECLTYPE_SHORT2N:   byteSizeOut = 4;  return MTLVertexFormatShort2Normalized;
			case D3DDECLTYPE_SHORT4N:   byteSizeOut = 8;  return MTLVertexFormatShort4Normalized;
			case D3DDECLTYPE_USHORT2N:  byteSizeOut = 4;  return MTLVertexFormatUShort2Normalized;
			case D3DDECLTYPE_USHORT4N:  byteSizeOut = 8;  return MTLVertexFormatUShort4Normalized;
			case D3DDECLTYPE_UDEC3:     byteSizeOut = 4;  return MTLVertexFormatUInt1010102Normalized;
			case D3DDECLTYPE_DEC3N:     byteSizeOut = 4;  return MTLVertexFormatInt1010102Normalized;
			case D3DDECLTYPE_FLOAT16_2: byteSizeOut = 4;  return MTLVertexFormatHalf2;
			case D3DDECLTYPE_FLOAT16_4: byteSizeOut = 8;  return MTLVertexFormatHalf4;
			default:                    byteSizeOut = 16; return MTLVertexFormatFloat4;
		}
	}

	static bool ToMTLPrimitiveType( uint32_t d3dPrim, uint32_t primCount, MTLPrimitiveType &outType, uint32_t &outVertCount )
	{
		switch ( d3dPrim )
		{
			case D3DPT_POINTLIST:     outType = MTLPrimitiveTypePoint;         outVertCount = primCount; return primCount > 0;
			case D3DPT_LINELIST:      outType = MTLPrimitiveTypeLine;          outVertCount = primCount * 2; return primCount > 0;
			case D3DPT_TRIANGLELIST:  outType = MTLPrimitiveTypeTriangle;      outVertCount = primCount * 3; return primCount > 0;
			case D3DPT_TRIANGLESTRIP: outType = MTLPrimitiveTypeTriangleStrip; outVertCount = primCount + 2; return primCount > 0;
			default:                  return false;
		}
	}

	static void UnpackARGB( uint32_t argb, double &r, double &g, double &b, double &a )
	{
		a = (double)( ( argb >> 24 ) & 0xFF ) / 255.0;
		r = (double)( ( argb >> 16 ) & 0xFF ) / 255.0;
		g = (double)( ( argb >>  8 ) & 0xFF ) / 255.0;
		b = (double)( ( argb >>  0 ) & 0xFF ) / 255.0;
	}

	static NSString *GetBinaryArchivePath()
	{
		return @"csgo/shader_cache_metal.bin";
	}

	static void InitBinaryArchives( CMetalContext *ctx )
	{
		if ( @available( macOS 11.0, * ) )
		{
			// Re-serializing a file-backed archive after adding PSOs can leave
			// the macOS archiver with missing fragment stages. Keep it read-only.
			MTLBinaryArchiveDescriptor *desc = [[MTLBinaryArchiveDescriptor alloc] init];
			ctx->m_writeArchive = [ctx->m_device newBinaryArchiveWithDescriptor:desc error:nullptr];
			NSString *path = GetBinaryArchivePath();
			if ( [[NSFileManager defaultManager] fileExistsAtPath:path] )
			{
				desc.url = [NSURL fileURLWithPath:path];
				ctx->m_binaryArchive = [ctx->m_device newBinaryArchiveWithDescriptor:desc error:nullptr];
			}
		}
	}

	static void SaveBinaryArchive( id<MTLBinaryArchive> arch )
	{
		if ( @available( macOS 11.0, * ) )
		{
			NSString *path = GetBinaryArchivePath();
			NSString *tmp = [path stringByAppendingPathExtension:NSUUID.UUID.UUIDString];
			NSURL *url = [NSURL fileURLWithPath:tmp];
			NSError *err = nil;
			if ( ![arch serializeToURL:url error:&err] )
				Warning( "[ToMetal] Could not save pipeline archive: %s\n", err.localizedDescription.UTF8String );
			else if ( rename( tmp.fileSystemRepresentation, path.fileSystemRepresentation ) == 0 )
				return;
			else
				Warning( "[ToMetal] Could not replace pipeline archive: %s\n", strerror( errno ) );
			[[NSFileManager defaultManager] removeItemAtURL:url error:nullptr];
		}
	}

	// Internal clear quad library/pipeline helper (lazy per-device cache)
	static id<MTLFunction> g_clearVS = nil;
	static id<MTLFunction> g_clearPS = nil;
	static std::unordered_map<uint64_t, __strong id<MTLRenderPipelineState>> g_clearPSOCache;

	static id<MTLRenderPipelineState> GetClearPSO( CMetalContext *pCtx, bool bWriteColor, uint32_t colorFmt, uint32_t depthFmt, uint32_t sampleCount )
	{
		uint64_t key = 14695981039346656037ULL;
		uint32_t parts[4] = { bWriteColor ? 1u : 0u, colorFmt, depthFmt, sampleCount };
		key = HashMix( key, parts, sizeof( parts ) );
		auto it = g_clearPSOCache.find( key );
		if ( it != g_clearPSOCache.end() )
			return it->second;

		id<MTLDevice> dev = pCtx->GetMTLDevice();
		if ( !g_clearVS || !g_clearPS )
		{
			NSError *err = nil;
			id<MTLLibrary> lib = [dev newLibraryWithSource:kToMetalClearMSL options:nil error:&err];
			if ( !lib )
				return nil;
			g_clearVS = [lib newFunctionWithName:@"tometal_clear_vs"];
			g_clearPS = [lib newFunctionWithName:@"tometal_clear_ps"];
		}
		MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
		desc.vertexFunction = g_clearVS;
		desc.fragmentFunction = bWriteColor ? g_clearPS : nil;
		desc.rasterSampleCount = std::max( sampleCount, 1u );
		if ( colorFmt != 0 )
		{
			desc.colorAttachments[0].pixelFormat = (MTLPixelFormat)colorFmt;
			desc.colorAttachments[0].writeMask = bWriteColor ? MTLColorWriteMaskAll : MTLColorWriteMaskNone;
		}
		if ( depthFmt != 0 )
		{
			desc.depthAttachmentPixelFormat = (MTLPixelFormat)depthFmt;
			if ( depthFmt == MTLPixelFormatDepth32Float_Stencil8 || depthFmt == MTLPixelFormatX32_Stencil8 )
			{
				desc.stencilAttachmentPixelFormat = (MTLPixelFormat)depthFmt;
			}
		}
		NSError *err = nil;
		id<MTLRenderPipelineState> pso = [dev newRenderPipelineStateWithDescriptor:desc error:&err];
		if ( pso )
		{
			g_clearPSOCache[key] = pso;
		}
		return pso;
	}
} // anonymous namespace

void CMetalContext::ShutdownPipelines()
{
	if ( m_nNewPSOsSinceSave )
		SaveBinaryArchive( m_writeArchive );
	m_writeArchive = nil;
	m_nNewPSOsSinceSave = 0;
	m_binaryArchive = nil;
	m_psoCache.clear();
	g_clearPSOCache.clear();
	g_clearVS = nil;
	g_clearPS = nil;
}

//-----------------------------------------------------------------------------
// Helper: Current active RT dimensions & sample count
//-----------------------------------------------------------------------------
static void GetActiveRTMetrics(
	const CMetalContext *ctx,
	uint32_t &outW, uint32_t &outH, uint32_t &outSamples )
{
	outW = 0; outH = 0; outSamples = 1;
	for ( uint32_t i = 0; i < CMetalContext::kMaxRenderTargets; ++i )
	{
		CMetalTexture *rt = ctx->m_colorTargets[i].pTex;
		if ( rt && !rt->IsNullFormat() && rt->IsValid() )
		{
			outW = rt->GetWidth( ctx->m_colorTargets[i].mip );
			outH = rt->GetHeight( ctx->m_colorTargets[i].mip );
			outSamples = std::max( rt->GetSampleCount(), 1u );
			return;
		}
	}
	CMetalTexture *ds = ctx->m_depthTarget.pTex;
	if ( ds && !ds->IsNullFormat() && ds->IsValid() )
	{
		outW = ds->GetWidth( ctx->m_depthTarget.mip );
		outH = ds->GetHeight( ctx->m_depthTarget.mip );
		outSamples = std::max( ds->GetSampleCount(), 1u );
	}
}

//-----------------------------------------------------------------------------
// CMetalContext::EnsureRenderEncoder (TBDR load-action clear coalescing & MSAA)
//-----------------------------------------------------------------------------
bool CMetalContext::EnsureRenderEncoder()
{
	bool bNeedNewEncoder = ( m_currentRenderEnc == nil ) || m_bTargetsDirty;
	if ( !bNeedNewEncoder )
		return true;

	if ( m_currentRenderEnc )
	{
		EndRenderPass();
	}

	uint32_t rtW = 0, rtH = 0, sampleCount = 1;
	GetActiveRTMetrics( this, rtW, rtH, sampleCount );
	if ( rtW == 0 || rtH == 0 )
		return false;

	MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
	bool bAnyAttachment = false;
	bool bHaveColor0 = false;

	for ( uint32_t i = 0; i < kMaxRenderTargets; ++i )
	{
		CMetalTexture *rt = m_colorTargets[i].pTex;
		if ( !rt || rt->IsNullFormat() || !rt->IsValid() )
		{
			m_encodedColorTargets[i] = { nullptr, 0, 0 };
			continue;
		}

		const bool bWantSRGB = m_bSRGBWriteEnable && rt->HasSRGBView();
		const uint32_t mip = std::min( m_colorTargets[i].mip, rt->GetMipCount() - 1 );
		const uint32_t face = std::min( m_colorTargets[i].face, rt->GetFaceCount() - 1 );

		MTLRenderPassColorAttachmentDescriptor *att = rpd.colorAttachments[i];
		if ( rt->IsMultisampled() )
		{
			att.texture = rt->GetMSAAMTLTexture( bWantSRGB );
			att.resolveTexture = rt->GetMTLTexture( bWantSRGB );
			att.resolveLevel = mip;
			att.resolveSlice = face;
			att.storeAction = MTLStoreActionStoreAndMultisampleResolve;
		}
		else
		{
			att.texture = rt->GetMTLTexture( bWantSRGB );
			att.level = mip;
			att.slice = face;
			att.storeAction = MTLStoreActionStore;
		}

		if ( m_pendingClear.bClearColor )
		{
			double r, g, b, a;
			UnpackARGB( m_pendingClear.colorARGB, r, g, b, a );
			att.loadAction = MTLLoadActionClear;
			att.clearColor = MTLClearColorMake( r, g, b, a );
		}
		else
		{
			att.loadAction = MTLLoadActionLoad;
		}

		m_encodedColorTargets[i] = m_colorTargets[i];
		bAnyAttachment = true;
		if ( i == 0 ) bHaveColor0 = true;
	}

	// Depth-Stencil attachment
	CMetalTexture *ds = m_depthTarget.pTex;
	if ( ds && !ds->IsNullFormat() && ds->IsValid() && ds->IsDepth() )
	{
		uint32_t dsSamples = std::max( ds->GetSampleCount(), 1u );
		// Only attach if dimensions & sample count are compatible with active color targets
		uint32_t dsMip = std::min( m_depthTarget.mip, ds->GetMipCount() - 1 );
		uint32_t dsFace = std::min( m_depthTarget.face, ds->GetFaceCount() - 1 );
		uint32_t dsW = ds->GetWidth( dsMip );
		uint32_t dsH = ds->GetHeight( dsMip );
		if ( ( !bHaveColor0 || ( dsW >= rtW && dsH >= rtH && dsSamples == sampleCount ) ) )
		{
			id<MTLTexture> dsTex = ds->IsMultisampled() ? ds->GetMSAAMTLTexture( false ) : ds->GetMTLTexture( false );
			rpd.depthAttachment.texture = dsTex;
			rpd.depthAttachment.level = ds->IsMultisampled() ? 0 : dsMip;
			rpd.depthAttachment.slice = ds->IsMultisampled() ? 0 : dsFace;
			rpd.depthAttachment.loadAction = m_pendingClear.bClearDepth ? MTLLoadActionClear : MTLLoadActionLoad;
			rpd.depthAttachment.clearDepth = m_pendingClear.depth;
			rpd.depthAttachment.storeAction = MTLStoreActionStore;

			if ( ds->IsStencil() )
			{
				rpd.stencilAttachment.texture = dsTex;
				rpd.stencilAttachment.level = ds->IsMultisampled() ? 0 : dsMip;
				rpd.stencilAttachment.slice = ds->IsMultisampled() ? 0 : dsFace;
				rpd.stencilAttachment.loadAction = m_pendingClear.bClearStencil ? MTLLoadActionClear : MTLLoadActionLoad;
				rpd.stencilAttachment.clearStencil = m_pendingClear.stencil;
				rpd.stencilAttachment.storeAction = MTLStoreActionStore;
			}
			m_encodedDepthTarget = m_depthTarget;
			bAnyAttachment = true;
		}
		else
		{
			m_encodedDepthTarget = { nullptr, 0, 0 };
		}
	}
	else
	{
		m_encodedDepthTarget = { nullptr, 0, 0 };
	}

	if ( !bAnyAttachment )
		return false;

	if ( !bHaveColor0 && rpd.depthAttachment.texture )
	{
		rpd.renderTargetWidth = rtW;
		rpd.renderTargetHeight = rtH;
	}

	if ( m_occlusionBuffer )
	{
		rpd.visibilityResultBuffer = m_occlusionBuffer;
	}

	id<MTLCommandBuffer> cmdBuf = EnsureCommandBuffer();
	if ( !cmdBuf )
		return false;

	m_currentRenderEnc = [cmdBuf renderCommandEncoderWithDescriptor:rpd];
	if ( !m_currentRenderEnc )
		return false;

	m_pendingClear.bClearColor = false;
	m_pendingClear.bClearDepth = false;
	m_pendingClear.bClearStencil = false;
	m_bEncodedSRGBWrite = m_bSRGBWriteEnable;
	m_bTargetsDirty = false;
	m_bPassHasDraws = false;

	// Mark dynamic states dirty on new encoder
	m_bViewportDirty = true;
	m_bScissorDirty = true;
	m_bRasterStateDirty = true;
	m_bDepthStencilDirty = true;
	m_bPSOStateDirty = true;
	m_bVertexBuffersDirty = true;
	m_bVSFloatDirty = m_bVSExtraDirty = true;
	m_bPSFloatDirty = m_bPSExtraDirty = true;
	m_nDirtySamplerMask = 0xFFFF;
	m_nDirtyTextureMask = 0xFFFF;

	if ( m_bOcclusionCountingActive && m_occlusionBuffer )
	{
		[m_currentRenderEnc setVisibilityResultMode:MTLVisibilityResultModeCounting offset:m_nActiveOcclusionOffset];
	}

	return true;
}

//-----------------------------------------------------------------------------
// CMetalContext::Clear (TBDR load-action fast path + partial/mid-pass quad)
//-----------------------------------------------------------------------------
void CMetalContext::Clear(
	uint32_t rectCount, const int32_t *pRectsXYXY,
	bool bColor, uint32_t colorARGB,
	bool bDepth, float z,
	bool bStencil, uint32_t stencil )
{
	if ( !bColor && !bDepth && !bStencil )
		return;

	uint32_t rtW = 0, rtH = 0, sampleCount = 1;
	GetActiveRTMetrics( this, rtW, rtH, sampleCount );
	if ( rtW == 0 || rtH == 0 )
		return;

	bool bFullTarget = ( rectCount == 0 || !pRectsXYXY );
	if ( !bFullTarget && rectCount == 1 )
	{
		if ( pRectsXYXY[0] <= 0 && pRectsXYXY[1] <= 0 &&
			 pRectsXYXY[2] >= (int32_t)rtW && pRectsXYXY[3] >= (int32_t)rtH )
		{
			bFullTarget = true;
		}
	}

	// Fast path: full-screen clear before any draws in the pass -> free TBDR load-action!
	if ( bFullTarget && ( !m_currentRenderEnc || !m_bPassHasDraws ) )
	{
		if ( m_currentRenderEnc && !m_bPassHasDraws )
		{
			EndRenderPass();
		}
		if ( bColor )   { m_pendingClear.bClearColor = true; m_pendingClear.colorARGB = colorARGB; }
		if ( bDepth )   { m_pendingClear.bClearDepth = true; m_pendingClear.depth = z; }
		if ( bStencil ) { m_pendingClear.bClearStencil = true; m_pendingClear.stencil = stencil; }
		// Encode before a target switch or Present can redirect or drop the clear.
		m_bTargetsDirty = true;
		EnsureRenderEncoder();
		return;
	}

	// Partial-rect or mid-pass clear: emit a lightweight clear quad inside the active encoder
	if ( !EnsureRenderEncoder() )
		return;

	uint32_t colorFmt = 0;
	if ( m_encodedColorTargets[0].pTex && !m_encodedColorTargets[0].pTex->IsNullFormat() )
	{
		bool bSRGB = m_bEncodedSRGBWrite && m_encodedColorTargets[0].pTex->HasSRGBView();
		colorFmt = m_encodedColorTargets[0].pTex->GetMTLPixelFormat( bSRGB );
	}
	uint32_t depthFmt = 0;
	if ( m_encodedDepthTarget.pTex && !m_encodedDepthTarget.pTex->IsNullFormat() )
	{
		depthFmt = m_encodedDepthTarget.pTex->GetMTLPixelFormat( false );
	}

	id<MTLRenderPipelineState> clearPSO = GetClearPSO( this, bColor && colorFmt != 0, colorFmt, depthFmt, sampleCount );
	if ( !clearPSO )
		return;

	// Build depth-stencil state for clear quad
	MTLDepthStencilDescriptor *dsd = [[MTLDepthStencilDescriptor alloc] init];
	dsd.depthCompareFunction = MTLCompareFunctionAlways;
	dsd.depthWriteEnabled = ( bDepth && depthFmt != 0 ) ? YES : NO;
	if ( bStencil && ( depthFmt == MTLPixelFormatDepth32Float_Stencil8 ) )
	{
		MTLStencilDescriptor *st = [[MTLStencilDescriptor alloc] init];
		st.stencilCompareFunction = MTLCompareFunctionAlways;
		st.stencilFailureOperation = MTLStencilOperationReplace;
		st.depthFailureOperation = MTLStencilOperationReplace;
		st.depthStencilPassOperation = MTLStencilOperationReplace;
		st.readMask = 0xFF;
		st.writeMask = 0xFF;
		dsd.frontFaceStencil = st;
		dsd.backFaceStencil = st;
	}
	id<MTLDepthStencilState> clearDSS = [m_device newDepthStencilStateWithDescriptor:dsd];

	[m_currentRenderEnc setRenderPipelineState:clearPSO];
	[m_currentRenderEnc setDepthStencilState:clearDSS];
	if ( bStencil )
		[m_currentRenderEnc setStencilReferenceValue:stencil & 0xFF];
	[m_currentRenderEnc setCullMode:MTLCullModeNone];
	MTLViewport vp = { 0.0, 0.0, (double)rtW, (double)rtH, 0.0, 1.0 };
	[m_currentRenderEnc setViewport:vp];
	MTLScissorRect sc = { 0, 0, rtW, rtH };
	[m_currentRenderEnc setScissorRect:sc];

	double r, g, b, a;
	UnpackARGB( colorARGB, r, g, b, a );

	struct ClearUniforms { float ndcRect[4]; float color[4]; float depth; float pad[3]; } cu;
	cu.color[0] = (float)r; cu.color[1] = (float)g; cu.color[2] = (float)b; cu.color[3] = (float)a;
	cu.depth = z;
	cu.pad[0] = cu.pad[1] = cu.pad[2] = 0.0f;

	uint32_t count = bFullTarget ? 1u : rectCount;
	for ( uint32_t i = 0; i < count; ++i )
	{
		if ( bFullTarget )
		{
			cu.ndcRect[0] = -1.0f; cu.ndcRect[1] = -1.0f; cu.ndcRect[2] = 2.0f; cu.ndcRect[3] = 2.0f;
		}
		else
		{
			float x0 = (float)pRectsXYXY[i * 4 + 0] / (float)rtW * 2.0f - 1.0f;
			float x1 = (float)pRectsXYXY[i * 4 + 2] / (float)rtW * 2.0f - 1.0f;
			float y0 = 1.0f - (float)pRectsXYXY[i * 4 + 3] / (float)rtH * 2.0f;
			float y1 = 1.0f - (float)pRectsXYXY[i * 4 + 1] / (float)rtH * 2.0f;
			cu.ndcRect[0] = x0; cu.ndcRect[1] = y0; cu.ndcRect[2] = x1 - x0; cu.ndcRect[3] = y1 - y0;
		}
		[m_currentRenderEnc setVertexBytes:&cu length:sizeof( cu ) atIndex:0];
		if ( bColor && colorFmt != 0 )
			[m_currentRenderEnc setFragmentBytes:&cu length:sizeof( cu ) atIndex:0];
		[m_currentRenderEnc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
	}

	m_bPassHasDraws = true;
	m_bPSFloatDirty = true; // The clear fragment shader overwrites buffer(0).
	m_bViewportDirty = true;
	m_bScissorDirty = true;
	m_bRasterStateDirty = true;
	m_bDepthStencilDirty = true;
	m_bPSOStateDirty = true;
}

//-----------------------------------------------------------------------------
// Pipeline / DepthStencil / Sampler Cached Lookups
//-----------------------------------------------------------------------------
static id<MTLDepthStencilState> GetOrCreateDSS( CMetalContext *ctx )
{
	const bool bHasDepth = ( ctx->m_encodedDepthTarget.pTex != nullptr && ctx->m_encodedDepthTarget.pTex->IsDepth() );
	const bool bHasStencil = bHasDepth && ctx->m_encodedDepthTarget.pTex->IsStencil();

	struct DSSKey
	{
		uint32_t zEnable:1;
		uint32_t zWrite:1;
		uint32_t zFunc:4;
		uint32_t stencilEnable:1;
		uint32_t twoSided:1;
		uint32_t sFail:4;
		uint32_t sZFail:4;
		uint32_t sPass:4;
		uint32_t sFunc:4;
		uint32_t ccwFail:4;
		uint32_t ccwZFail:4;
		uint32_t ccwPass:4;
		uint32_t ccwFunc:4;
		uint32_t hasDepth:1;
		uint32_t hasStencil:1;
		uint32_t sMask;
		uint32_t sWriteMask;
	} key;
	memset( &key, 0, sizeof( key ) );
	key.zEnable = ( ctx->m_bZEnable && bHasDepth ) ? 1 : 0;
	key.zWrite = ( ctx->m_bZWriteEnable && bHasDepth ) ? 1 : 0;
	key.zFunc = ctx->m_nZFunc & 0x0F;
	key.stencilEnable = ( ctx->m_bStencilEnable && bHasStencil ) ? 1 : 0;
	key.twoSided = ctx->m_bTwoSidedStencil ? 1 : 0;
	key.sFail = ctx->m_nStencilFail & 0x0F;
	key.sZFail = ctx->m_nStencilZFail & 0x0F;
	key.sPass = ctx->m_nStencilPass & 0x0F;
	key.sFunc = ctx->m_nStencilFunc & 0x0F;
	key.ccwFail = ctx->m_nCCWStencilFail & 0x0F;
	key.ccwZFail = ctx->m_nCCWStencilZFail & 0x0F;
	key.ccwPass = ctx->m_nCCWStencilPass & 0x0F;
	key.ccwFunc = ctx->m_nCCWStencilFunc & 0x0F;
	key.hasDepth = bHasDepth ? 1 : 0;
	key.hasStencil = bHasStencil ? 1 : 0;
	key.sMask = ctx->m_nStencilMask;
	key.sWriteMask = ctx->m_nStencilWriteMask;

	uint64_t h = HashMix( 14695981039346656037ULL, &key, sizeof( key ) );
	auto it = ctx->m_dssCache.find( h );
	if ( it != ctx->m_dssCache.end() )
		return it->second;

	MTLDepthStencilDescriptor *desc = [[MTLDepthStencilDescriptor alloc] init];
	desc.depthCompareFunction = key.zEnable ? ToMTLCompareFunc( ctx->m_nZFunc ) : MTLCompareFunctionAlways;
	desc.depthWriteEnabled = key.zWrite ? YES : NO;

	if ( key.stencilEnable )
	{
		MTLStencilDescriptor *front = [[MTLStencilDescriptor alloc] init];
		front.stencilFailureOperation = ToMTLStencilOp( ctx->m_nStencilFail );
		front.depthFailureOperation = ToMTLStencilOp( ctx->m_nStencilZFail );
		front.depthStencilPassOperation = ToMTLStencilOp( ctx->m_nStencilPass );
		front.stencilCompareFunction = ToMTLCompareFunc( ctx->m_nStencilFunc );
		front.readMask = ctx->m_nStencilMask;
		front.writeMask = ctx->m_nStencilWriteMask;
		desc.frontFaceStencil = front;

		if ( ctx->m_bTwoSidedStencil )
		{
			MTLStencilDescriptor *back = [[MTLStencilDescriptor alloc] init];
			back.stencilFailureOperation = ToMTLStencilOp( ctx->m_nCCWStencilFail );
			back.depthFailureOperation = ToMTLStencilOp( ctx->m_nCCWStencilZFail );
			back.depthStencilPassOperation = ToMTLStencilOp( ctx->m_nCCWStencilPass );
			back.stencilCompareFunction = ToMTLCompareFunc( ctx->m_nCCWStencilFunc );
			back.readMask = ctx->m_nStencilMask;
			back.writeMask = ctx->m_nStencilWriteMask;
			desc.backFaceStencil = back;
		}
		else
		{
			desc.backFaceStencil = front;
		}
	}

	id<MTLDepthStencilState> dss = [ctx->m_device newDepthStencilStateWithDescriptor:desc];
	if ( dss )
	{
		ctx->m_dssCache[h] = dss;
	}
	return dss;
}

static id<MTLSamplerState> GetOrCreateSampler( CMetalContext *ctx, uint32_t stage, bool bIsShadowCompare )
{
	const MetalSamplerDescState &s = ctx->m_samplers[stage];
	struct SamplerKey
	{
		uint32_t addrU, addrV, addrW;
		uint32_t minF, magF, mipF;
		uint32_t maxAniso;
		uint32_t maxMip;
		uint32_t isShadow;
	} key = {
		bIsShadowCompare ? (uint32_t)D3DTADDRESS_CLAMP : s.addressU,
		bIsShadowCompare ? (uint32_t)D3DTADDRESS_CLAMP : s.addressV,
		bIsShadowCompare ? (uint32_t)D3DTADDRESS_CLAMP : s.addressW,
		bIsShadowCompare ? (uint32_t)D3DTEXF_LINEAR : s.minFilter,
		bIsShadowCompare ? (uint32_t)D3DTEXF_LINEAR : s.magFilter,
		bIsShadowCompare ? (uint32_t)D3DTEXF_NONE : s.mipFilter,
		bIsShadowCompare ? 1u : std::min( std::max( s.maxAnisotropy, 1u ), 16u ),
		s.maxMipLevel,
		bIsShadowCompare ? 1u : 0u
	};

	uint64_t h = HashMix( 14695981039346656037ULL, &key, sizeof( key ) );
	auto it = ctx->m_samplerCache.find( h );
	if ( it != ctx->m_samplerCache.end() )
		return it->second;

	MTLSamplerDescriptor *desc = [[MTLSamplerDescriptor alloc] init];
	desc.sAddressMode = ToMTLAddressMode( key.addrU );
	desc.tAddressMode = ToMTLAddressMode( key.addrV );
	desc.rAddressMode = ToMTLAddressMode( key.addrW );
	desc.minFilter = ( key.minF == D3DTEXF_POINT ) ? MTLSamplerMinMagFilterNearest : MTLSamplerMinMagFilterLinear;
	desc.magFilter = ( key.magF == D3DTEXF_POINT ) ? MTLSamplerMinMagFilterNearest : MTLSamplerMinMagFilterLinear;
	if ( key.mipF == D3DTEXF_NONE )
		desc.mipFilter = MTLSamplerMipFilterNotMipmapped;
	else if ( key.mipF == D3DTEXF_POINT )
		desc.mipFilter = MTLSamplerMipFilterNearest;
	else
		desc.mipFilter = MTLSamplerMipFilterLinear;

	if ( key.minF == D3DTEXF_ANISOTROPIC || key.magF == D3DTEXF_ANISOTROPIC )
	{
		desc.minFilter = MTLSamplerMinMagFilterLinear;
		desc.magFilter = MTLSamplerMinMagFilterLinear;
		desc.maxAnisotropy = key.maxAniso;
	}
	else
	{
		desc.maxAnisotropy = 1;
	}

	if ( bIsShadowCompare )
	{
		desc.compareFunction = MTLCompareFunctionLessEqual;
	}
	desc.lodMinClamp = (float)key.maxMip;
	desc.lodMaxClamp = FLT_MAX;

	id<MTLSamplerState> smp = [ctx->m_device newSamplerStateWithDescriptor:desc];
	if ( smp )
	{
		ctx->m_samplerCache[h] = smp;
	}
	return smp;
}

extern std::atomic<unsigned> g_metalSharedPipelines;
extern std::atomic<unsigned> g_metalSpecializedPipelines;

static id<MTLRenderPipelineState> GetOrCreatePSO(
	CMetalContext *ctx,
	CMetalShader *pVS,
	CMetalShader *pPS,
	IDirect3DVertexDeclaration9 *pDecl,
	uint32_t sampleCount,
	bool bUseUPStream0Stride,
	uint32_t upStride )
{
	if ( !pVS || !pVS->IsValid() )
		return nil;

	const DX9ToMSLResult &vsRefl = pVS->GetReflection();
	const DX9ToMSLResult *psRefl = ( pPS && pPS->IsValid() ) ? &pPS->GetReflection() : nullptr;

	// Build PSO hash key
	uint64_t h = 14695981039346656037ULL;
	uint64_t vsHash = pVS->GetShaderHash();
	uint64_t psHash = pPS ? pPS->GetShaderHash() : 0;
	uint64_t declHash = pDecl ? pDecl->m_nMetalDeclHash : 0;
	h = HashMix( h, &vsHash, sizeof( vsHash ) );
	h = HashMix( h, &psHash, sizeof( psHash ) );
	// The shared function handles all eight comparisons using one PSO.
	// Only a specialized pipeline depends on alpha-test state.
	const bool alpha = psRefl && psRefl->bUsesAlphaTest;
	// Do not compile an opaque variant with discard removed: enabling
	// early fragment tests can change edge samples on Apple GPUs.
	const int alphaMode = alpha && !ctx->m_bUberShaders && ctx->m_bAlphaTestEnable
		? int( ctx->m_nAlphaFunc ) : -1;
	h = HashMix( h, &alphaMode, sizeof( alphaMode ) );
	h = HashMix( h, &declHash, sizeof( declHash ) );

	uint32_t strides[CMetalContext::kMaxStreams];
	for ( uint32_t i = 0; i < CMetalContext::kMaxStreams; ++i )
	{
		strides[i] = ( i == 0 && bUseUPStream0Stride ) ? upStride : ctx->m_streams[i].strideBytes;
	}
	h = HashMix( h, strides, sizeof( strides ) );

	uint32_t colorFmts[CMetalContext::kMaxRenderTargets] = { 0, 0, 0, 0 };
	for ( uint32_t i = 0; i < CMetalContext::kMaxRenderTargets; ++i )
	{
		CMetalTexture *rt = ctx->m_encodedColorTargets[i].pTex;
		if ( rt && !rt->IsNullFormat() && rt->IsValid() )
		{
			bool bSRGB = ctx->m_bEncodedSRGBWrite && rt->HasSRGBView();
			colorFmts[i] = rt->GetMTLPixelFormat( bSRGB );
		}
	}
	uint32_t depthFmt = 0;
	if ( ctx->m_encodedDepthTarget.pTex && !ctx->m_encodedDepthTarget.pTex->IsNullFormat() && ctx->m_encodedDepthTarget.pTex->IsValid() )
	{
		depthFmt = ctx->m_encodedDepthTarget.pTex->GetMTLPixelFormat( false );
	}
	h = HashMix( h, colorFmts, sizeof( colorFmts ) );
	h = HashMix( h, &depthFmt, sizeof( depthFmt ) );

	struct BlendKey
	{
		uint32_t enable:1;
		uint32_t sepAlpha:1;
		uint32_t a2c:1;
		uint32_t op:4;
		uint32_t src:5;
		uint32_t dst:5;
		uint32_t opA:4;
		uint32_t srcA:5;
		uint32_t dstA:5;
		uint32_t samples;
		uint8_t  writeMask[4];
	} bk;
	memset( &bk, 0, sizeof( bk ) );
	bk.enable = ctx->m_bAlphaBlendEnable ? 1 : 0;
	bk.sepAlpha = ctx->m_bSeparateAlphaBlendEnable ? 1 : 0;
	bk.a2c = ( ctx->m_bAlphaToCoverage && sampleCount > 1 ) ? 1 : 0;
	bk.op = ctx->m_nBlendOp & 0x0F;
	bk.src = ctx->m_nSrcBlend & 0x1F;
	bk.dst = ctx->m_nDstBlend & 0x1F;
	bk.opA = ctx->m_nBlendOpAlpha & 0x0F;
	bk.srcA = ctx->m_nSrcBlendAlpha & 0x1F;
	bk.dstA = ctx->m_nDstBlendAlpha & 0x1F;
	bk.samples = sampleCount;
	for ( int i = 0; i < 4; ++i ) bk.writeMask[i] = ctx->m_colorWriteMask[i];
	h = HashMix( h, &bk, sizeof( bk ) );

	auto it = ctx->m_psoCache.find( h );
	if ( it != ctx->m_psoCache.end() )
		return it->second;

	// Build descriptor
	MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
	uint32_t reqTC = psRefl ? psRefl->varyingTexCoordMask : 0;
	uint32_t reqCol = psRefl ? psRefl->varyingColorMask : 0;
	desc.vertexFunction = pVS->GetOrCreateMatchedVSFunction( reqTC, reqCol );
	desc.fragmentFunction = pPS ? pPS->GetPixelFunction( alphaMode ) : nil;
	desc.rasterSampleCount = std::max( sampleCount, 1u );
	desc.alphaToCoverageEnabled = bk.a2c ? YES : NO;

	// Build MTLVertexDescriptor matching VS attributes to D3DVERTEXELEMENT9
	MTLVertexDescriptor *vd = [MTLVertexDescriptor vertexDescriptor];
	uint32_t usedBufferMask = 0;
	bool bUsedDummyStream = false;

	for ( uint32_t attr = 0; attr < 16; ++attr )
	{
		uint8_t packedUsage = vsRefl.vtxAttribMap[attr];
		if ( packedUsage == 0xBB )
			continue;

		uint8_t wantUsage = ( packedUsage >> 4 ) & 0x0F;
		uint8_t wantIdx = packedUsage & 0x0F;

		const D3DVERTEXELEMENT9 *found = nullptr;
		if ( pDecl )
		{
			for ( uint32_t e = 0; e < pDecl->m_elemCount; ++e )
			{
				const D3DVERTEXELEMENT9 &el = pDecl->m_elements[e].m_dxdecl;
				if ( el.Usage == wantUsage && el.UsageIndex == wantIdx )
				{
					found = &el;
					break;
				}
			}
		}

		if ( found && found->Stream < CMetalContext::kMaxStreams && strides[found->Stream] > 0 )
		{
			uint32_t elemBytes = 0;
			vd.attributes[attr].format = ToMTLVertexFormat( found->Type, elemBytes );
			vd.attributes[attr].offset = found->Offset;
			vd.attributes[attr].bufferIndex = found->Stream;
			usedBufferMask |= ( 1u << found->Stream );
		}
		else
		{
			// Bind missing attribute to zero-filled constant dummy buffer
			vd.attributes[attr].format = MTLVertexFormatFloat4;
			vd.attributes[attr].offset = 0;
			vd.attributes[attr].bufferIndex = CMetalContext::kDummyStreamIndex;
			bUsedDummyStream = true;
		}
	}

	for ( uint32_t s = 0; s < CMetalContext::kMaxStreams; ++s )
	{
		if ( usedBufferMask & ( 1u << s ) )
		{
			vd.layouts[s].stride = strides[s];
			vd.layouts[s].stepFunction = MTLVertexStepFunctionPerVertex;
			vd.layouts[s].stepRate = 1;
		}
	}
	if ( bUsedDummyStream )
	{
		vd.layouts[CMetalContext::kDummyStreamIndex].stride = 16;
		vd.layouts[CMetalContext::kDummyStreamIndex].stepFunction = MTLVertexStepFunctionConstant;
		vd.layouts[CMetalContext::kDummyStreamIndex].stepRate = 0;
	}
	desc.vertexDescriptor = vd;

	// Color attachments
	for ( uint32_t i = 0; i < CMetalContext::kMaxRenderTargets; ++i )
	{
		if ( colorFmts[i] == 0 )
			continue;
		MTLRenderPipelineColorAttachmentDescriptor *att = desc.colorAttachments[i];
		att.pixelFormat = (MTLPixelFormat)colorFmts[i];
		// Metal orders the channel bits in reverse of D3DCOLORWRITEENABLE.
		const uint8_t mask = ctx->m_colorWriteMask[i];
		att.writeMask = (MTLColorWriteMask)(
			( mask & D3DCOLORWRITEENABLE_RED   ? MTLColorWriteMaskRed   : 0 ) |
			( mask & D3DCOLORWRITEENABLE_GREEN ? MTLColorWriteMaskGreen : 0 ) |
			( mask & D3DCOLORWRITEENABLE_BLUE  ? MTLColorWriteMaskBlue  : 0 ) |
			( mask & D3DCOLORWRITEENABLE_ALPHA ? MTLColorWriteMaskAlpha : 0 ) );
		att.blendingEnabled = ctx->m_bAlphaBlendEnable ? YES : NO;
		if ( ctx->m_bAlphaBlendEnable )
		{
			att.rgbBlendOperation = ToMTLBlendOp( ctx->m_nBlendOp );
			att.sourceRGBBlendFactor = ToMTLBlendFactor( ctx->m_nSrcBlend );
			att.destinationRGBBlendFactor = ToMTLBlendFactor( ctx->m_nDstBlend );
			if ( ctx->m_bSeparateAlphaBlendEnable )
			{
				att.alphaBlendOperation = ToMTLBlendOp( ctx->m_nBlendOpAlpha );
				att.sourceAlphaBlendFactor = ToMTLBlendFactor( ctx->m_nSrcBlendAlpha );
				att.destinationAlphaBlendFactor = ToMTLBlendFactor( ctx->m_nDstBlendAlpha );
			}
			else
			{
				att.alphaBlendOperation = att.rgbBlendOperation;
				att.sourceAlphaBlendFactor = att.sourceRGBBlendFactor;
				att.destinationAlphaBlendFactor = att.destinationRGBBlendFactor;
			}
		}
	}

	if ( depthFmt != 0 )
	{
		desc.depthAttachmentPixelFormat = (MTLPixelFormat)depthFmt;
		if ( depthFmt == MTLPixelFormatDepth32Float_Stencil8 || depthFmt == MTLPixelFormatX32_Stencil8 )
		{
			desc.stencilAttachmentPixelFormat = (MTLPixelFormat)depthFmt;
		}
	}

	if ( @available( macOS 11.0, * ) )
	{
		if ( !ctx->m_writeArchive && !ctx->m_binaryArchive )
			InitBinaryArchives( ctx );
		if ( ctx->m_binaryArchive )
		{
			desc.binaryArchives = @[ ctx->m_binaryArchive ];
		}
	}

	NSError *err = nil;
	id<MTLRenderPipelineState> pso = [ctx->m_device newRenderPipelineStateWithDescriptor:desc error:&err];
	if ( !pso )
	{
		Warning( "[ToMetal] PSO creation failed (VS='%s' PS='%s'): %s\n",
			pVS->GetDebugLabel().c_str(),
			pPS ? pPS->GetDebugLabel().c_str() : "null",
			err ? [[err localizedDescription] UTF8String] : "unknown" );
		return nil;
	}

	if ( @available( macOS 11.0, * ) )
	{
		// Depth-only passes have no fragment stage for the macOS GPU archiver.
		if ( ctx->m_writeArchive && desc.fragmentFunction && colorFmts[0] && bk.writeMask[0] &&
		     psRefl && ( psRefl->colorOutputMask & 1 ) )
		{
			NSError *archErr = nil;
			// Serializing a growing archive on the draw thread stalls entire frames.
			// Batch the write until shutdown, including runs with fewer than 64 PSOs.
			desc.binaryArchives = nil;
			if ( [ctx->m_writeArchive addRenderPipelineFunctionsWithDescriptor:desc error:&archErr] )
				++ctx->m_nNewPSOsSinceSave;
		}
	}

	if ( alpha )
	{
		// Compilation failure falls back to the shared function. Count
		// what the pipeline actually uses, not the requested variant.
		auto &counter = desc.fragmentFunction == pPS->GetMTLFunction()
			? g_metalSharedPipelines : g_metalSpecializedPipelines;
		counter.fetch_add( 1, std::memory_order_relaxed );
	}
	ctx->m_psoCache[h] = pso;
	return pso;
}

//-----------------------------------------------------------------------------
// Bind Draw Pipeline, Constants, Streams, Textures & Samplers
//-----------------------------------------------------------------------------
static id<MTLTexture> ResolveFallbackTexture( CMetalContext *ctx, uint32_t samplerType, bool bIsShadow )
{
	if ( bIsShadow ) return ctx->m_fallbackDepthTex2D;
	if ( samplerType == kMetalSamplerCube ) return ctx->m_fallbackBlackTexCube;
	if ( samplerType == kMetalSampler3D ) return ctx->m_fallbackBlackTex3D;
	return ctx->m_fallbackBlackTex2D;
}

static void BindShaderTextures( CMetalContext *ctx, const DX9ToMSLResult &shader, bool vertex )
{
	id<MTLRenderCommandEncoder> enc = ctx->m_currentRenderEnc;
	uint32_t dirty = shader.samplerMask & ( ctx->m_nDirtyTextureMask | ctx->m_nDirtySamplerMask );
	while ( dirty )
	{
		const uint32_t i = __builtin_ctz( dirty );
		dirty &= dirty - 1;
		const bool shadow = ( shader.shadowSamplerMask & ( 1u << i ) ) != 0;
		if ( ctx->m_nDirtyTextureMask & ( 1u << i ) )
		{
			const uint32_t type = shader.samplerTypes[i];
			CMetalTexture *tex = ctx->m_boundTextures[i];
			id<MTLTexture> view = nil;
			if ( tex && tex->IsValid() && !tex->IsNullFormat() )
			{
				const bool matches = ( type == kMetalSamplerCube && tex->GetTarget() == kMetalTexCube ) ||
				                     ( type == kMetalSampler3D && tex->GetTarget() == kMetalTex3D ) ||
				                     ( type == kMetalSampler2D && tex->GetTarget() == kMetalTex2D );
				if ( matches && ( !shadow || tex->IsDepth() ) )
					view = tex->GetMTLTexture( !shadow && ctx->m_samplers[i].srgbTexture && tex->HasSRGBView() );
			}
			if ( !view )
				view = ResolveFallbackTexture( ctx, type, shadow );
			if ( vertex )
				[enc setVertexTexture:view atIndex:i];
			else
				[enc setFragmentTexture:view atIndex:i];
		}
		if ( ctx->m_nDirtySamplerMask & ( 1u << i ) )
		{
			id<MTLSamplerState> state = GetOrCreateSampler( ctx, i, shadow );
			if ( vertex )
				[enc setVertexSamplerState:state atIndex:i];
			else
				[enc setFragmentSamplerState:state atIndex:i];
		}
	}
}

static bool BindStateForDraw(
	CMetalContext *ctx,
	bool bUseUP,
	const void *pUPVertexData,
	uint32_t upVertexCount,
	uint32_t upVertexStride )
{
	if ( !ctx->m_pCurVS || !ctx->m_pCurVS->IsValid() )
		return false;

	uint32_t rtW = 0, rtH = 0, sampleCount = 1;
	GetActiveRTMetrics( ctx, rtW, rtH, sampleCount );

	id<MTLRenderCommandEncoder> enc = ctx->m_currentRenderEnc;
	if ( ctx->m_bPSOStateDirty || bUseUP )
	{
		id<MTLRenderPipelineState> pso = GetOrCreatePSO(
			ctx, ctx->m_pCurVS, ctx->m_pCurPS, ctx->m_pCurVertexDecl,
			sampleCount, bUseUP, upVertexStride );
		if ( !pso )
			return false;
		[enc setRenderPipelineState:pso];
		// A user-pointer draw overrides stream zero's stride for one draw.
		ctx->m_bPSOStateDirty = bUseUP;
	}

	// Depth-stencil state
	if ( ctx->m_bDepthStencilDirty )
	{
		id<MTLDepthStencilState> dss = GetOrCreateDSS( ctx );
		if ( dss )
			[enc setDepthStencilState:dss];
		[enc setStencilReferenceValue:ctx->m_nStencilRef & 0xFF];
		ctx->m_bDepthStencilDirty = false;
	}

	// Rasterizer state (D3D9 CW/CCW front face matches Metal winding directly!)
	if ( ctx->m_bRasterStateDirty )
	{
		if ( ctx->m_nCullMode == D3DCULL_NONE )
		{
			[enc setCullMode:MTLCullModeNone];
		}
		else if ( ctx->m_nCullMode == D3DCULL_CW )
		{
			[enc setFrontFacingWinding:MTLWindingCounterClockwise];
			[enc setCullMode:MTLCullModeBack];
		}
		else // D3DCULL_CCW (D3D9 default: CW front face)
		{
			[enc setFrontFacingWinding:MTLWindingClockwise];
			[enc setCullMode:MTLCullModeBack];
		}
		[enc setTriangleFillMode:( ctx->m_nFillMode == D3DFILL_WIREFRAME ) ? MTLTriangleFillModeLines : MTLTriangleFillModeFill];
		[enc setDepthBias:ctx->m_flDepthBias slopeScale:ctx->m_flSlopeScaleDepthBias clamp:0.0f];
		ctx->m_bRasterStateDirty = false;
	}

	// Viewport
	if ( ctx->m_bViewportDirty )
	{
		MTLViewport vp;
		vp.originX = (double)ctx->m_viewport.x;
		vp.originY = (double)ctx->m_viewport.y;
		vp.width   = (double)( ctx->m_viewport.width ? ctx->m_viewport.width : rtW );
		vp.height  = (double)( ctx->m_viewport.height ? ctx->m_viewport.height : rtH );
		vp.znear   = (double)ctx->m_viewport.minZ;
		vp.zfar    = (double)ctx->m_viewport.maxZ;
		[enc setViewport:vp];
		ctx->m_bViewportDirty = false;
	}

	// Scissor (clamped strictly to active RT bounds)
	if ( ctx->m_bScissorDirty )
	{
		MTLScissorRect sc;
		if ( ctx->m_bScissorTestEnable )
		{
			int32_t x0 = std::max( 0, std::min( ctx->m_scissor.left, (int32_t)rtW ) );
			int32_t y0 = std::max( 0, std::min( ctx->m_scissor.top, (int32_t)rtH ) );
			int32_t x1 = std::max( x0, std::min( ctx->m_scissor.right, (int32_t)rtW ) );
			int32_t y1 = std::max( y0, std::min( ctx->m_scissor.bottom, (int32_t)rtH ) );
			if ( x1 <= x0 || y1 <= y0 )
				return false;
			sc = { (NSUInteger)x0, (NSUInteger)y0, (NSUInteger)( x1 - x0 ), (NSUInteger)( y1 - y0 ) };
		}
		else
		{
			sc = { 0, 0, rtW, rtH };
		}
		[enc setScissorRect:sc];
		ctx->m_bScissorDirty = false;
	}

	// Vertex Streams
	[enc setVertexBuffer:ctx->m_dummyVertexBuffer offset:0 atIndex:CMetalContext::kDummyStreamIndex];
	if ( bUseUP && pUPVertexData && upVertexCount > 0 && upVertexStride > 0 )
	{
		size_t vBytes = (size_t)upVertexCount * upVertexStride;
		MetalRingAllocation vAlloc = ctx->m_ringBuffer.Allocate( vBytes, 16 );
		if ( vAlloc.cpuPtr && vAlloc.buffer )
		{
			memcpy( vAlloc.cpuPtr, pUPVertexData, vBytes );
			[enc setVertexBuffer:vAlloc.buffer offset:vAlloc.offset atIndex:0];
		}
		else
		{
			[enc setVertexBuffer:ctx->m_dummyVertexBuffer offset:0 atIndex:0];
		}
	}
	else
	{
		for ( uint32_t s = 0; s < CMetalContext::kMaxStreams; ++s )
		{
			const MetalStreamBinding &sb = ctx->m_streams[s];
			if ( sb.pBuffer && sb.pBuffer->GetMTLBuffer() )
			{
				sb.pBuffer->MarkUsedInFrame( ctx->GetCurrentFrameId() );
				[enc setVertexBuffer:sb.pBuffer->GetMTLBuffer() offset:sb.offsetBytes atIndex:s];
			}
			else
			{
				[enc setVertexBuffer:ctx->m_dummyVertexBuffer offset:0 atIndex:s];
			}
		}
	}

	const DX9ToMSLResult &vsRefl = ctx->m_pCurVS->GetReflection();
	if ( ctx->m_bVSFloatDirty )
	{
		uint32_t count = std::max( 1u, std::min( vsRefl.highWaterFloat, CMetalContext::kMaxVSFloatConsts ) );
		[enc setVertexBytes:ctx->m_vsConstantsF length:count * 16 atIndex:CMetalContext::kVSFloatBufferIndex];
		ctx->m_bVSFloatDirty = false;
	}
	if ( ctx->m_bVSExtraDirty )
	{
		[enc setVertexBytes:&ctx->m_vsExtra length:sizeof( ctx->m_vsExtra ) atIndex:CMetalContext::kVSExtraBufferIndex];
		ctx->m_bVSExtraDirty = false;
	}
	BindShaderTextures( ctx, vsRefl, true );

	if ( ctx->m_pCurPS && ctx->m_pCurPS->IsValid() )
	{
		const DX9ToMSLResult &psRefl = ctx->m_pCurPS->GetReflection();
		if ( ctx->m_bPSFloatDirty )
		{
			uint32_t count = std::max( 1u, std::min( psRefl.highWaterFloat, CMetalContext::kMaxPSFloatConsts ) );
			[enc setFragmentBytes:ctx->m_psConstantsF length:count * 16 atIndex:CMetalContext::kPSFloatBufferIndex];
			ctx->m_bPSFloatDirty = false;
		}
		if ( ctx->m_bPSExtraDirty )
		{
			[enc setFragmentBytes:&ctx->m_psExtra length:sizeof( ctx->m_psExtra ) atIndex:CMetalContext::kPSExtraBufferIndex];
			ctx->m_bPSExtraDirty = false;
		}
		BindShaderTextures( ctx, psRefl, false );
	}
	ctx->m_nDirtyTextureMask = ctx->m_nDirtySamplerMask = 0;
	return true;
}

//-----------------------------------------------------------------------------
// Draw Entrypoints
//-----------------------------------------------------------------------------
void CMetalContext::DrawPrimitive( uint32_t d3dPrimType, uint32_t startVertex, uint32_t primCount )
{
	MTLPrimitiveType mtlPrim = MTLPrimitiveTypeTriangle;
	uint32_t vertCount = 0;
	if ( !ToMTLPrimitiveType( d3dPrimType, primCount, mtlPrim, vertCount ) )
		return;
	if ( !EnsureRenderEncoder() )
		return;
	if ( !BindStateForDraw( this, false, nullptr, 0, 0 ) )
		return;

	[m_currentRenderEnc drawPrimitives:mtlPrim vertexStart:startVertex vertexCount:vertCount];
	m_bPassHasDraws = true;
}

void CMetalContext::DrawIndexedPrimitive(
	uint32_t d3dPrimType,
	int32_t baseVertexIndex,
	uint32_t minVertexIndex,
	uint32_t numVertices,
	uint32_t startIndex,
	uint32_t primCount )
{
	(void)minVertexIndex;
	(void)numVertices;
	if ( !m_pCurIndexBuffer || !m_pCurIndexBuffer->GetMTLBuffer() )
		return;

	MTLPrimitiveType mtlPrim = MTLPrimitiveTypeTriangle;
	uint32_t idxCount = 0;
	if ( !ToMTLPrimitiveType( d3dPrimType, primCount, mtlPrim, idxCount ) )
		return;
	if ( !EnsureRenderEncoder() )
		return;
	if ( !BindStateForDraw( this, false, nullptr, 0, 0 ) )
		return;

	MTLIndexType idxType = m_bCurIndex32 ? MTLIndexTypeUInt32 : MTLIndexTypeUInt16;
	NSUInteger idxStride = m_bCurIndex32 ? 4 : 2;
	NSUInteger idxOffset = (NSUInteger)startIndex * idxStride;
	m_pCurIndexBuffer->MarkUsedInFrame( m_nCurrentFrameId );

	[m_currentRenderEnc drawIndexedPrimitives:mtlPrim
	                               indexCount:idxCount
	                                indexType:idxType
	                              indexBuffer:m_pCurIndexBuffer->GetMTLBuffer()
	                        indexBufferOffset:idxOffset
	                            instanceCount:1
	                               baseVertex:(NSInteger)baseVertexIndex
	                             baseInstance:0];
	m_bPassHasDraws = true;
}

void CMetalContext::DrawIndexedPrimitiveUP(
	uint32_t d3dPrimType,
	uint32_t minVertexIndex,
	uint32_t numVertices,
	uint32_t primCount,
	const void *pIndexData,
	bool bIndex32,
	const void *pVertexData,
	uint32_t vertexStride )
{
	(void)minVertexIndex;
	if ( !pIndexData || !pVertexData || numVertices == 0 || vertexStride == 0 )
		return;

	MTLPrimitiveType mtlPrim = MTLPrimitiveTypeTriangle;
	uint32_t idxCount = 0;
	if ( !ToMTLPrimitiveType( d3dPrimType, primCount, mtlPrim, idxCount ) )
		return;
	if ( !EnsureRenderEncoder() )
		return;
	if ( !BindStateForDraw( this, true, pVertexData, numVertices, vertexStride ) )
		return;

	size_t idxStride = bIndex32 ? 4 : 2;
	size_t iBytes = (size_t)idxCount * idxStride;
	MetalRingAllocation iAlloc = m_ringBuffer.Allocate( iBytes, 4 );
	if ( !iAlloc.cpuPtr || !iAlloc.buffer )
		return;
	memcpy( iAlloc.cpuPtr, pIndexData, iBytes );

	[m_currentRenderEnc drawIndexedPrimitives:mtlPrim
	                               indexCount:idxCount
	                                indexType:( bIndex32 ? MTLIndexTypeUInt32 : MTLIndexTypeUInt16 )
	                              indexBuffer:iAlloc.buffer
	                        indexBufferOffset:iAlloc.offset];
	m_bPassHasDraws = true;
}
