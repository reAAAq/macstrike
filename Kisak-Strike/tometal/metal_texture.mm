//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_texture.mm - D3D9 2D / Cube / 3D Textures, Zero-Copy sRGB Views, & RT Blits
//
//===================================================================================
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <string.h>
#include <algorithm>

#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "togl/rendermechanism.h"
#include "tometal/tometal.h"

#include "metal_texture.h"

//-----------------------------------------------------------------------------
// Unwrap hook used by CMetalContext::Present and SetColorTarget
//-----------------------------------------------------------------------------
MetalTextureObjHandle ToMetal_UnwrapBackBufferTexture( CMetalTexture *pTex, uint32_t *pWidthOut, uint32_t *pHeightOut )
{
	if ( !pTex )
	{
		if ( pWidthOut ) *pWidthOut = 0;
		if ( pHeightOut ) *pHeightOut = 0;
		return nil;
	}
	if ( pWidthOut ) *pWidthOut = pTex->GetWidth( 0 );
	if ( pHeightOut ) *pHeightOut = pTex->GetHeight( 0 );
	if ( pTex->IsNullFormat() )
		return nil;
	return pTex->GetResolvedMTLTexture( false );
}

//-----------------------------------------------------------------------------
// D3DFORMAT -> MTLPixelFormat Mapping Table
//-----------------------------------------------------------------------------
struct MetalFormatMapping
{
	MTLPixelFormat	linearFmt;
	MTLPixelFormat	srgbFmt;
	uint32_t		blockSize;
	uint32_t		d3dBytesPerBlock;
	uint32_t		mtlBytesPerBlock;
	bool			bIsNull;
};

static MetalFormatMapping MapD3DFormatToMetal( uint32_t d3dFmt )
{
	switch ( d3dFmt )
	{
		case D3DFMT_DXT1:
			return { MTLPixelFormatBC1_RGBA, MTLPixelFormatBC1_RGBA_sRGB, 4, 8, 8, false };
		case D3DFMT_DXT3:
			return { MTLPixelFormatBC2_RGBA, MTLPixelFormatBC2_RGBA_sRGB, 4, 16, 16, false };
		case D3DFMT_DXT5:
			return { MTLPixelFormatBC3_RGBA, MTLPixelFormatBC3_RGBA_sRGB, 4, 16, 16, false };

		case D3DFMT_A8R8G8B8:
		case D3DFMT_X8R8G8B8:
			return { MTLPixelFormatBGRA8Unorm, MTLPixelFormatBGRA8Unorm_sRGB, 1, 4, 4, false };

		case D3DFMT_Q8W8V8U8:
		case D3DFMT_X8L8V8U8:
			return { MTLPixelFormatBGRA8Unorm, MTLPixelFormatInvalid, 1, 4, 4, false };

		case D3DFMT_R8G8B8:
			// Expanded 24-bit BGR -> 32-bit BGRA8 on upload
			return { MTLPixelFormatBGRA8Unorm, MTLPixelFormatBGRA8Unorm_sRGB, 1, 3, 4, false };

		case D3DFMT_L8:
			// Expanded 8-bit Luminance -> (L, L, L, 255) BGRA8 on upload
			return { MTLPixelFormatBGRA8Unorm, MTLPixelFormatBGRA8Unorm_sRGB, 1, 1, 4, false };

		case D3DFMT_A8L8:
			// Expanded 16-bit Luminance+Alpha -> (L, L, L, A) BGRA8 on upload
			return { MTLPixelFormatBGRA8Unorm, MTLPixelFormatBGRA8Unorm_sRGB, 1, 2, 4, false };

		case D3DFMT_A8:
			return { MTLPixelFormatA8Unorm, MTLPixelFormatInvalid, 1, 1, 1, false };

		case D3DFMT_R5G6B5:
			return { MTLPixelFormatBGRA8Unorm, MTLPixelFormatBGRA8Unorm_sRGB, 1, 2, 4, false };

		case D3DFMT_X1R5G5B5:
		case D3DFMT_A1R5G5B5:
		case D3DFMT_A4R4G4B4:
			return { MTLPixelFormatBGRA8Unorm, MTLPixelFormatInvalid, 1, 2, 4, false };

		case D3DFMT_V8U8:
			return { MTLPixelFormatRG8Snorm, MTLPixelFormatInvalid, 1, 2, 2, false };

		case D3DFMT_A16B16G16R16F:
			return { MTLPixelFormatRGBA16Float, MTLPixelFormatInvalid, 1, 8, 8, false };

		case D3DFMT_A16B16G16R16:
			return { MTLPixelFormatRGBA16Unorm, MTLPixelFormatInvalid, 1, 8, 8, false };

		case D3DFMT_A32B32G32R32F:
			return { MTLPixelFormatRGBA32Float, MTLPixelFormatInvalid, 1, 16, 16, false };

		case D3DFMT_R32F:
			return { MTLPixelFormatR32Float, MTLPixelFormatInvalid, 1, 4, 4, false };

		case D3DFMT_A2B10G10R10:
			return { MTLPixelFormatRGB10A2Unorm, MTLPixelFormatInvalid, 1, 4, 4, false };

		case D3DFMT_A2R10G10B10:
			return { MTLPixelFormatBGR10A2Unorm, MTLPixelFormatInvalid, 1, 4, 4, false };

		case D3DFMT_D16:
		case D3DFMT_ATI_D16:
			return { MTLPixelFormatDepth16Unorm, MTLPixelFormatInvalid, 1, 2, 2, false };

		case D3DFMT_D24X8:
			return { MTLPixelFormatDepth32Float, MTLPixelFormatInvalid, 1, 4, 4, false };

		case D3DFMT_D24S8:
		case D3DFMT_ATI_D24S8:
		case D3DFMT_NV_INTZ:
			return { MTLPixelFormatDepth32Float_Stencil8, MTLPixelFormatInvalid, 1, 4, 8, false };

		case D3DFMT_NV_NULL:
			return { MTLPixelFormatInvalid, MTLPixelFormatInvalid, 1, 4, 0, true };

		default:
			Warning( "[ToMetal] Unhandled D3DFORMAT 0x%08x, falling back to BGRA8Unorm\n", d3dFmt );
			return { MTLPixelFormatBGRA8Unorm, MTLPixelFormatBGRA8Unorm_sRGB, 1, 4, 4, false };
	}
}

//-----------------------------------------------------------------------------
// CMetalTexture Implementation
//-----------------------------------------------------------------------------
CMetalTexture::CMetalTexture( CMetalContext *pCtx, const MetalTexCreateDesc &desc )
	: m_pCtx( pCtx )
	, m_target( desc.target )
	, m_width( std::max( 1u, desc.width ) )
	, m_height( std::max( 1u, desc.height ) )
	, m_depth( ( desc.target == kMetalTex3D ) ? std::max( 1u, desc.depth ) : 1u )
	, m_mipCount( 1 )
	, m_faceCount( ( desc.target == kMetalTexCube ) ? 6u : 1u )
	, m_d3dFormat( desc.d3dFormat )
	, m_sampleCount( ( desc.multiSampleCount > 1 ) ? desc.multiSampleCount : 1u )
	, m_flags( desc.flags )
	, m_bIsNullFormat( false )
	, m_bPrivateStorage( false )
	, m_blockSize( 1 )
	, m_d3dBytesPerBlock( 4 )
	, m_mtlBytesPerBlock( 4 )
	, m_mtlFormatLinear( 0 )
	, m_mtlFormatSRGB( 0 )
	, m_mtlTexLinear( nil )
	, m_mtlTexSRGB( nil )
	, m_msaaTexLinear( nil )
	, m_msaaTexSRGB( nil )
	, m_debugLabel( desc.debugLabel ? desc.debugLabel : "" )
{
	MetalFormatMapping map = MapD3DFormatToMetal( m_d3dFormat );
	m_bIsNullFormat = map.bIsNull;
	m_blockSize = map.blockSize;
	m_d3dBytesPerBlock = map.d3dBytesPerBlock;
	m_mtlBytesPerBlock = map.mtlBytesPerBlock;
	m_mtlFormatLinear = (uint32_t)map.linearFmt;
	m_mtlFormatSRGB = (uint32_t)map.srgbFmt;

	// Clamp MSAA sample count to Apple Silicon supported counts (1, 2, 4).
	if ( m_sampleCount > 1 && m_pCtx && m_pCtx->GetMTLDevice() )
	{
		id<MTLDevice> dev = m_pCtx->GetMTLDevice();
		if ( ![dev supportsTextureSampleCount:m_sampleCount] )
		{
			m_sampleCount = [dev supportsTextureSampleCount:4] ? 4u : 1u;
		}
	}

	// Compute mip count (0 = full chain down to 1x1x1).
	uint32_t maxPossibleMips = 1;
	{
		uint32_t maxDim = std::max( m_width, std::max( m_height, m_depth ) );
		while ( maxDim > 1 )
		{
			maxDim >>= 1;
			++maxPossibleMips;
		}
	}
	if ( ( m_flags & kMetalTexFlagAutoMipmap ) || desc.levels == 0 )
	{
		m_mipCount = maxPossibleMips;
	}
	else
	{
		m_mipCount = std::min( std::max( 1u, desc.levels ), maxPossibleMips );
	}
	if ( m_sampleCount > 1 || m_bIsNullFormat || ( m_flags & kMetalTexFlagDepth ) )
	{
		// Keep single-level for MSAA / NULL; depth textures in CS:GO are always 1 mip.
		if ( m_sampleCount > 1 || m_bIsNullFormat )
			m_mipCount = 1;
	}

	// Build per-slice dimensions & D3D9 pitches.
	m_slices.resize( m_mipCount * m_faceCount );
	for ( uint32_t mip = 0; mip < m_mipCount; ++mip )
	{
		uint32_t w = std::max( 1u, m_width >> mip );
		uint32_t h = std::max( 1u, m_height >> mip );
		uint32_t d = std::max( 1u, m_depth >> mip );

		uint32_t blocksX = ( m_blockSize > 1 ) ? std::max( 1u, ( w + m_blockSize - 1 ) / m_blockSize ) : w;
		uint32_t blocksY = ( m_blockSize > 1 ) ? std::max( 1u, ( h + m_blockSize - 1 ) / m_blockSize ) : h;
		uint32_t rowPitch = blocksX * m_d3dBytesPerBlock;
		uint32_t slicePitch = rowPitch * blocksY;

		for ( uint32_t face = 0; face < m_faceCount; ++face )
		{
			SliceState &s = m_slices[CalcSliceIndex( face, mip )];
			s.width = w;
			s.height = h;
			s.depth = d;
			s.d3dRowPitch = rowPitch;
			s.d3dSlicePitch = slicePitch;
			s.bLocked = false;
			s.bReadOnlyLock = false;
			s.stagingState = StagingState::Initial;
			s.lockedBox = { 0, 0, 0, (int32_t)w, (int32_t)h, (int32_t)d };
		}
	}

	if ( m_bIsNullFormat || !m_pCtx || !m_pCtx->GetMTLDevice() )
		return;

	@autoreleasepool
	{
		id<MTLDevice> dev = m_pCtx->GetMTLDevice();

		// Use Private storage for RenderTargets & Depth/Stencil so Apple Silicon GPU enables
		// hardware lossless tile/framebuffer compression; Shared UMA for CPU-uploaded textures!
		const bool bRenderOrDepth = ( m_flags & ( kMetalTexFlagRenderTarget | kMetalTexFlagDepth ) ) != 0;
		m_bPrivateStorage = bRenderOrDepth;

		MTLTextureDescriptor *td = [[MTLTextureDescriptor alloc] init];
		switch ( m_target )
		{
			case kMetalTex2D:   td.textureType = MTLTextureType2D; break;
			case kMetalTexCube: td.textureType = MTLTextureTypeCube; break;
			case kMetalTex3D:   td.textureType = MTLTextureType3D; break;
		}
		td.pixelFormat = map.linearFmt;
		td.width = m_width;
		td.height = m_height;
		td.depth = m_depth;
		td.mipmapLevelCount = m_mipCount;
		td.storageMode = m_bPrivateStorage ? MTLStorageModePrivate : MTLStorageModeShared;

		MTLTextureUsage usage = MTLTextureUsageShaderRead;
		if ( bRenderOrDepth )
		{
			usage |= MTLTextureUsageRenderTarget;
		}
		if ( map.srgbFmt != MTLPixelFormatInvalid )
		{
			usage |= MTLTextureUsagePixelFormatView;
		}
		td.usage = usage;

		m_mtlTexLinear = [dev newTextureWithDescriptor:td];
		if ( !m_mtlTexLinear )
		{
			Warning( "[ToMetal] newTextureWithDescriptor failed (fmt=%u, %ux%ux%u, mips=%u)\n",
				(uint32_t)map.linearFmt, m_width, m_height, m_depth, m_mipCount );
			return;
		}

		if ( !m_debugLabel.empty() )
		{
			m_mtlTexLinear.label = [NSString stringWithUTF8String:m_debugLabel.c_str()];
		}

		if ( map.srgbFmt != MTLPixelFormatInvalid )
		{
			m_mtlTexSRGB = [m_mtlTexLinear newTextureViewWithPixelFormat:map.srgbFmt];
		}

		// If MSAA > 1 was requested on a RenderTarget / DepthStencil surface, allocate the
		// multisampled companion texture as well so m_mtlTexLinear serves as its resolve target.
		if ( m_sampleCount > 1 && bRenderOrDepth && m_target == kMetalTex2D )
		{
			MTLTextureDescriptor *msDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:map.linearFmt
																							  width:m_width
																							 height:m_height
																						  mipmapped:NO];
			msDesc.textureType = MTLTextureType2DMultisample;
			msDesc.sampleCount = m_sampleCount;
			msDesc.storageMode = MTLStorageModePrivate;
			msDesc.usage = MTLTextureUsageRenderTarget | ( map.srgbFmt != MTLPixelFormatInvalid ? MTLTextureUsagePixelFormatView : 0 );
			m_msaaTexLinear = [dev newTextureWithDescriptor:msDesc];
			if ( m_msaaTexLinear && map.srgbFmt != MTLPixelFormatInvalid )
			{
				m_msaaTexSRGB = [m_msaaTexLinear newTextureViewWithPixelFormat:map.srgbFmt];
			}
		}
	}
}

CMetalTexture::~CMetalTexture()
{
	if ( m_pCtx )
	{
		m_pCtx->ScrubTextureReferences( this );
	}
	m_msaaTexSRGB = nil;
	m_msaaTexLinear = nil;
	m_mtlTexSRGB = nil;
	m_mtlTexLinear = nil;
}

uint32_t CMetalTexture::GetWidth( uint32_t mip ) const
{
	return std::max( 1u, m_width >> std::min( mip, m_mipCount - 1 ) );
}

uint32_t CMetalTexture::GetHeight( uint32_t mip ) const
{
	return std::max( 1u, m_height >> std::min( mip, m_mipCount - 1 ) );
}

uint32_t CMetalTexture::GetDepth( uint32_t mip ) const
{
	return std::max( 1u, m_depth >> std::min( mip, m_mipCount - 1 ) );
}

MetalTextureObjHandle CMetalTexture::GetResolvedMTLTexture( bool bWantSRGB )
{
	return GetMTLTexture( bWantSRGB );
}

bool CMetalTexture::ReadbackSliceFromGPU( uint32_t face, uint32_t mip )
{
	if ( !m_mtlTexLinear || m_bIsNullFormat || IsDepth() )
		return false;

	uint32_t idx = CalcSliceIndex( face, mip );
	if ( idx >= m_slices.size() )
		return false;

	SliceState &slice = m_slices[idx];
	const uint32_t totalD3DBytes = slice.d3dSlicePitch * slice.depth;
	if ( slice.staging.size() < totalD3DBytes )
	{
		slice.staging.resize( totalD3DBytes, 0 );
	}

	@autoreleasepool
	{
		const uint32_t blocksX = ( m_blockSize > 1 ) ? std::max( 1u, ( slice.width + m_blockSize - 1 ) / m_blockSize ) : slice.width;
		const uint32_t blocksY = ( m_blockSize > 1 ) ? std::max( 1u, ( slice.height + m_blockSize - 1 ) / m_blockSize ) : slice.height;
		const uint32_t mtlRowBytes = blocksX * m_mtlBytesPerBlock;
		const uint32_t mtlImgBytes = mtlRowBytes * blocksY;
		const uint32_t mtlTotalBytes = mtlImgBytes * slice.depth;

		if ( m_bPrivateStorage )
		{
			m_pCtx->EndRenderPass();
			id<MTLCommandBuffer> cmd = m_pCtx->EnsureCommandBuffer();
			id<MTLBuffer> readBuf = [m_pCtx->GetMTLDevice() newBufferWithLength:mtlTotalBytes options:MTLResourceStorageModeShared];
			if ( !cmd || !readBuf )
				return false;

			id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
			[blit copyFromTexture:m_mtlTexLinear
					  sourceSlice:( m_target == kMetalTexCube ? face : 0 )
					  sourceLevel:mip
					 sourceOrigin:MTLOriginMake( 0, 0, 0 )
					   sourceSize:MTLSizeMake( slice.width, slice.height, slice.depth )
						 toBuffer:readBuf
				destinationOffset:0
		   destinationBytesPerRow:mtlRowBytes
		 destinationBytesPerImage:mtlImgBytes];
			[blit endEncoding];

			m_pCtx->FlushCommandBuffer( true );

			if ( m_d3dBytesPerBlock == m_mtlBytesPerBlock )
			{
				memcpy( slice.staging.data(), [readBuf contents], totalD3DBytes );
			}
			else if ( m_d3dFormat == D3DFMT_R8G8B8 )
			{
				const uint8_t *src = static_cast<const uint8_t *>( [readBuf contents] );
				uint8_t *dst = slice.staging.data();
				const size_t numPixels = (size_t)slice.width * slice.height * slice.depth;
				for ( size_t p = 0; p < numPixels; ++p )
				{
					dst[p * 3 + 0] = src[p * 4 + 0];
					dst[p * 3 + 1] = src[p * 4 + 1];
					dst[p * 3 + 2] = src[p * 4 + 2];
				}
			}
		}
		else
		{
			m_pCtx->FlushCommandBuffer( true );
			if ( m_d3dBytesPerBlock == m_mtlBytesPerBlock )
			{
				[m_mtlTexLinear getBytes:slice.staging.data()
							 bytesPerRow:mtlRowBytes
						   bytesPerImage:mtlImgBytes
							  fromRegion:MTLRegionMake3D( 0, 0, 0, slice.width, slice.height, slice.depth )
							 mipmapLevel:mip
								   slice:( m_target == kMetalTexCube ? face : 0 )];
			}
		}
	}

	return true;
}

bool CMetalTexture::LockSlice(
	uint32_t face, uint32_t mip,
	const MetalTexBox *pBox,
	bool bReadOnly, bool bDiscard,
	void **ppBitsOut, int32_t *pRowPitchOut, int32_t *pSlicePitchOut )
{
	if ( face >= m_faceCount || mip >= m_mipCount )
		return false;

	SliceState &slice = m_slices[CalcSliceIndex( face, mip )];
	const uint32_t totalD3DBytes = slice.d3dSlicePitch * slice.depth;
	if ( slice.staging.size() < totalD3DBytes )
	{
		slice.staging.resize( totalD3DBytes, 0 );
	}

	if ( bReadOnly && !bDiscard )
	{
		ReadbackSliceFromGPU( face, mip );
	}
	else if ( !bDiscard && slice.stagingState == StagingState::Released &&
			  !m_bPrivateStorage && m_blockSize == 1 && m_d3dBytesPerBlock == m_mtlBytesPerBlock )
	{
		// A non-discard lock can cover a whole lightmap page while the caller
		// changes only a few luxels. Restore the original bytes once, then
		// retain the CPU copy. Only native layouts support direct readback.
		if ( !ReadbackSliceFromGPU( face, mip ) )
			return false;
		slice.stagingState = StagingState::Incremental;
	}

	MetalTexBox box = { 0, 0, 0, (int32_t)slice.width, (int32_t)slice.height, (int32_t)slice.depth };
	if ( pBox )
	{
		box.left   = std::max( 0, std::min( pBox->left,   (int32_t)slice.width ) );
		box.top    = std::max( 0, std::min( pBox->top,    (int32_t)slice.height ) );
		box.front  = std::max( 0, std::min( pBox->front,  (int32_t)slice.depth ) );
		box.right  = std::max( box.left, std::min( pBox->right,  (int32_t)slice.width ) );
		box.bottom = std::max( box.top,  std::min( pBox->bottom, (int32_t)slice.height ) );
		box.back   = std::max( box.front, std::min( pBox->back > 0 ? pBox->back : 1, (int32_t)slice.depth ) );
	}

	uint32_t byteOffset = 0;
	if ( m_blockSize > 1 )
	{
		uint32_t bx = (uint32_t)box.left / m_blockSize;
		uint32_t by = (uint32_t)box.top / m_blockSize;
		byteOffset = (uint32_t)box.front * slice.d3dSlicePitch + by * slice.d3dRowPitch + bx * m_d3dBytesPerBlock;
	}
	else
	{
		byteOffset = (uint32_t)box.front * slice.d3dSlicePitch + (uint32_t)box.top * slice.d3dRowPitch + (uint32_t)box.left * m_d3dBytesPerBlock;
	}

	slice.bLocked = true;
	slice.bReadOnlyLock = bReadOnly;
	slice.lockedBox = box;

	if ( ppBitsOut )
		*ppBitsOut = slice.staging.data() + byteOffset;
	if ( pRowPitchOut )
		*pRowPitchOut = (int32_t)slice.d3dRowPitch;
	if ( pSlicePitchOut )
		*pSlicePitchOut = (int32_t)slice.d3dSlicePitch;

	return true;
}

void CMetalTexture::UploadSliceToGPU( uint32_t face, uint32_t mip, const SliceState &slice )
{
	if ( !m_mtlTexLinear || m_bIsNullFormat || IsDepth() )
		return;

	@autoreleasepool
	{
		const uint32_t blocksX = ( m_blockSize > 1 ) ? std::max( 1u, ( slice.width + m_blockSize - 1 ) / m_blockSize ) : slice.width;
		const uint32_t blocksY = ( m_blockSize > 1 ) ? std::max( 1u, ( slice.height + m_blockSize - 1 ) / m_blockSize ) : slice.height;
		const uint32_t mtlRowBytes = blocksX * m_mtlBytesPerBlock;
		const uint32_t mtlImgBytes = mtlRowBytes * blocksY;
		const uint32_t mtlTotalBytes = mtlImgBytes * slice.depth;

		const uint8_t *pUploadPtr = slice.staging.data();
		std::vector<uint8_t> converted;

		const size_t numPixels = (size_t)slice.width * slice.height * slice.depth;

		// Expand / normalize D3D9 CPU texel layouts that don't map 1:1 to Metal GPU storage
		switch ( m_d3dFormat )
		{
			case D3DFMT_X8R8G8B8:
			case D3DFMT_X8L8V8U8:
			{
				converted.resize( mtlTotalBytes );
				const uint8_t *src = slice.staging.data();
				uint8_t *dst = converted.data();
				for ( size_t i = 0; i < numPixels; ++i )
				{
					dst[i * 4 + 0] = src[i * 4 + 0];
					dst[i * 4 + 1] = src[i * 4 + 1];
					dst[i * 4 + 2] = src[i * 4 + 2];
					dst[i * 4 + 3] = 0xFF;
				}
				pUploadPtr = converted.data();
				break;
			}
			case D3DFMT_R8G8B8:
			{
				converted.resize( mtlTotalBytes );
				const uint8_t *src = slice.staging.data();
				uint8_t *dst = converted.data();
				for ( size_t i = 0; i < numPixels; ++i )
				{
					dst[i * 4 + 0] = src[i * 3 + 0];
					dst[i * 4 + 1] = src[i * 3 + 1];
					dst[i * 4 + 2] = src[i * 3 + 2];
					dst[i * 4 + 3] = 0xFF;
				}
				pUploadPtr = converted.data();
				break;
			}
			case D3DFMT_L8:
			{
				converted.resize( mtlTotalBytes );
				const uint8_t *src = slice.staging.data();
				uint8_t *dst = converted.data();
				for ( size_t i = 0; i < numPixels; ++i )
				{
					uint8_t L = src[i];
					dst[i * 4 + 0] = L;
					dst[i * 4 + 1] = L;
					dst[i * 4 + 2] = L;
					dst[i * 4 + 3] = 0xFF;
				}
				pUploadPtr = converted.data();
				break;
			}
			case D3DFMT_A8L8:
			{
				converted.resize( mtlTotalBytes );
				const uint8_t *src = slice.staging.data();
				uint8_t *dst = converted.data();
				for ( size_t i = 0; i < numPixels; ++i )
				{
					uint8_t L = src[i * 2 + 0];
					uint8_t A = src[i * 2 + 1];
					dst[i * 4 + 0] = L;
					dst[i * 4 + 1] = L;
					dst[i * 4 + 2] = L;
					dst[i * 4 + 3] = A;
				}
				pUploadPtr = converted.data();
				break;
			}
			case D3DFMT_R5G6B5:
			{
				converted.resize( mtlTotalBytes );
				const uint16_t *src = reinterpret_cast<const uint16_t *>( slice.staging.data() );
				uint8_t *dst = converted.data();
				for ( size_t i = 0; i < numPixels; ++i )
				{
					uint16_t c = src[i];
					uint8_t b = (uint8_t)( ( ( c >> 0 ) & 0x1F ) * 255 / 31 );
					uint8_t g = (uint8_t)( ( ( c >> 5 ) & 0x3F ) * 255 / 63 );
					uint8_t r = (uint8_t)( ( ( c >> 11 ) & 0x1F ) * 255 / 31 );
					dst[i * 4 + 0] = b;
					dst[i * 4 + 1] = g;
					dst[i * 4 + 2] = r;
					dst[i * 4 + 3] = 0xFF;
				}
				pUploadPtr = converted.data();
				break;
			}
			case D3DFMT_X1R5G5B5:
			case D3DFMT_A1R5G5B5:
			{
				converted.resize( mtlTotalBytes );
				const uint16_t *src = reinterpret_cast<const uint16_t *>( slice.staging.data() );
				uint8_t *dst = converted.data();
				const bool bHasAlpha = ( m_d3dFormat == D3DFMT_A1R5G5B5 );
				for ( size_t i = 0; i < numPixels; ++i )
				{
					uint16_t c = src[i];
					uint8_t b = (uint8_t)( ( ( c >> 0 ) & 0x1F ) * 255 / 31 );
					uint8_t g = (uint8_t)( ( ( c >> 5 ) & 0x1F ) * 255 / 31 );
					uint8_t r = (uint8_t)( ( ( c >> 10 ) & 0x1F ) * 255 / 31 );
					uint8_t a = ( !bHasAlpha || ( c & 0x8000 ) ) ? 0xFF : 0x00;
					dst[i * 4 + 0] = b;
					dst[i * 4 + 1] = g;
					dst[i * 4 + 2] = r;
					dst[i * 4 + 3] = a;
				}
				pUploadPtr = converted.data();
				break;
			}
			case D3DFMT_A4R4G4B4:
			{
				converted.resize( mtlTotalBytes );
				const uint16_t *src = reinterpret_cast<const uint16_t *>( slice.staging.data() );
				uint8_t *dst = converted.data();
				for ( size_t i = 0; i < numPixels; ++i )
				{
					uint16_t c = src[i];
					uint8_t b = (uint8_t)( ( ( c >> 0 ) & 0x0F ) * 17 );
					uint8_t g = (uint8_t)( ( ( c >> 4 ) & 0x0F ) * 17 );
					uint8_t r = (uint8_t)( ( ( c >> 8 ) & 0x0F ) * 17 );
					uint8_t a = (uint8_t)( ( ( c >> 12 ) & 0x0F ) * 17 );
					dst[i * 4 + 0] = b;
					dst[i * 4 + 1] = g;
					dst[i * 4 + 2] = r;
					dst[i * 4 + 3] = a;
				}
				pUploadPtr = converted.data();
				break;
			}
			default:
				break;
		}

		const NSUInteger mtlSlice = ( m_target == kMetalTexCube ) ? face : 0;

		// Order rewrites of a previously uploaded page after any draws that
		// still sample its old contents. replaceRegion would race those draws.
		if ( m_bPrivateStorage || slice.stagingState == StagingState::Incremental )
		{
			// Stage through the per-frame ring and blit on the render queue.
			MetalRingAllocation ring = m_pCtx->GetRingBuffer().Allocate( mtlTotalBytes, 256 );
			if ( ring.buffer && ring.cpuPtr )
			{
				memcpy( ring.cpuPtr, pUploadPtr, mtlTotalBytes );
				m_pCtx->EndRenderPass();
				id<MTLCommandBuffer> cmd = m_pCtx->EnsureCommandBuffer();
				id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
				[blit copyFromBuffer:ring.buffer
						sourceOffset:ring.offset
				   sourceBytesPerRow:mtlRowBytes
				 sourceBytesPerImage:mtlImgBytes
						  sourceSize:MTLSizeMake( slice.width, slice.height, slice.depth )
						   toTexture:m_mtlTexLinear
					destinationSlice:mtlSlice
					destinationLevel:mip
				   destinationOrigin:MTLOriginMake( 0, 0, 0 )];
				if ( ( m_flags & kMetalTexFlagAutoMipmap ) && mip == 0 && m_mipCount > 1 && m_blockSize == 1 )
				{
					[blit generateMipmapsForTexture:m_mtlTexLinear];
				}
				[blit endEncoding];
			}
		}
		else
		{
			// Shared UMA texture: direct replaceRegion!
			// Note: If dynamic texture was already sampled earlier in an unsubmitted/in-flight frame
			// (e.g. VGUI procedural font atlas appending glyphs), replaceRegion on the newly added
			// rect or full slice updates UMA directly. For partial non-compressed sub-rect updates
			// without format conversion, upload ONLY the locked box so in-flight glyphs never flicker!
			const bool bNoConversion = converted.empty();
			const bool bPartial2D = bNoConversion && ( m_blockSize == 1 ) && ( m_target != kMetalTex3D ) &&
				( slice.lockedBox.left > 0 || slice.lockedBox.top > 0 ||
				  slice.lockedBox.right < (int32_t)slice.width || slice.lockedBox.bottom < (int32_t)slice.height );

			if ( bPartial2D && slice.lockedBox.right > slice.lockedBox.left && slice.lockedBox.bottom > slice.lockedBox.top )
			{
				const uint32_t subX = (uint32_t)slice.lockedBox.left;
				const uint32_t subY = (uint32_t)slice.lockedBox.top;
				const uint32_t subW = (uint32_t)( slice.lockedBox.right - slice.lockedBox.left );
				const uint32_t subH = (uint32_t)( slice.lockedBox.bottom - slice.lockedBox.top );
				const uint8_t *pSubPtr = pUploadPtr + subY * mtlRowBytes + subX * m_mtlBytesPerBlock;
				[m_mtlTexLinear replaceRegion:MTLRegionMake2D( subX, subY, subW, subH )
								  mipmapLevel:mip
										slice:mtlSlice
									withBytes:pSubPtr
								  bytesPerRow:mtlRowBytes
								bytesPerImage:0];
			}
			else
			{
				[m_mtlTexLinear replaceRegion:MTLRegionMake3D( 0, 0, 0, slice.width, slice.height, slice.depth )
								  mipmapLevel:mip
										slice:mtlSlice
									withBytes:pUploadPtr
								  bytesPerRow:mtlRowBytes
								bytesPerImage:( m_target == kMetalTex3D ? mtlImgBytes : 0 )];
			}

			if ( ( m_flags & kMetalTexFlagAutoMipmap ) && mip == 0 && m_mipCount > 1 && m_blockSize == 1 )
			{
				m_pCtx->EndRenderPass();
				id<MTLCommandBuffer> cmd = m_pCtx->EnsureCommandBuffer();
				id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
				[blit generateMipmapsForTexture:m_mtlTexLinear];
				[blit endEncoding];
			}
		}
	}
}

bool CMetalTexture::UnlockSlice( uint32_t face, uint32_t mip )
{
	if ( face >= m_faceCount || mip >= m_mipCount )
		return false;

	SliceState &slice = m_slices[CalcSliceIndex( face, mip )];
	if ( !slice.bLocked )
		return true;

	const bool bReadOnly = slice.bReadOnlyLock;
	slice.bLocked = false;
	slice.bReadOnlyLock = false;

	if ( !bReadOnly )
	{
		UploadSliceToGPU( face, mip, slice );

		// Release staging for one-shot uploads without losing incremental edits.
		if ( slice.stagingState != StagingState::Incremental && !( m_flags & kMetalTexFlagDynamic ) && !IsRenderTarget() )
		{
			std::vector<uint8_t>().swap( slice.staging );
			slice.stagingState = StagingState::Released;
		}
	}

	return true;
}

//-----------------------------------------------------------------------------
// StretchRect (GPU-to-GPU RenderTarget / Texture / Depth Blit & Scaling)
//-----------------------------------------------------------------------------
void CMetalContext::StretchRect(
	CMetalTexture *pSrcTex, uint32_t srcFace, uint32_t srcMip, const int32_t *pSrcRectLTRB,
	CMetalTexture *pDstTex, uint32_t dstFace, uint32_t dstMip, const int32_t *pDstRectLTRB,
	bool bLinearFilter )
{
	if ( !pSrcTex || !pDstTex || pSrcTex->IsNullFormat() || pDstTex->IsNullFormat() )
		return;

	@autoreleasepool
	{
		id<MTLTexture> srcMTL = pSrcTex->GetResolvedMTLTexture( false );
		id<MTLTexture> dstMTL = pDstTex->GetMTLTexture( false );
		if ( !srcMTL || !dstMTL )
			return;

		const uint32_t srcW = pSrcTex->GetWidth( srcMip );
		const uint32_t srcH = pSrcTex->GetHeight( srcMip );
		const uint32_t dstW = pDstTex->GetWidth( dstMip );
		const uint32_t dstH = pDstTex->GetHeight( dstMip );

		const int32_t sRect[4] = {
			pSrcRectLTRB ? std::max( 0, pSrcRectLTRB[0] ) : 0,
			pSrcRectLTRB ? std::max( 0, pSrcRectLTRB[1] ) : 0,
			pSrcRectLTRB ? std::min( (int32_t)srcW, pSrcRectLTRB[2] ) : (int32_t)srcW,
			pSrcRectLTRB ? std::min( (int32_t)srcH, pSrcRectLTRB[3] ) : (int32_t)srcH
		};
		const int32_t dRect[4] = {
			pDstRectLTRB ? std::max( 0, pDstRectLTRB[0] ) : 0,
			pDstRectLTRB ? std::max( 0, pDstRectLTRB[1] ) : 0,
			pDstRectLTRB ? std::min( (int32_t)dstW, pDstRectLTRB[2] ) : (int32_t)dstW,
			pDstRectLTRB ? std::min( (int32_t)dstH, pDstRectLTRB[3] ) : (int32_t)dstH
		};

		const int32_t copyW = sRect[2] - sRect[0];
		const int32_t copyH = sRect[3] - sRect[1];
		const int32_t dstCopyW = dRect[2] - dRect[0];
		const int32_t dstCopyH = dRect[3] - dRect[1];
		if ( copyW <= 0 || copyH <= 0 || dstCopyW <= 0 || dstCopyH <= 0 )
			return;

		const NSUInteger sSlice = ( pSrcTex->GetTarget() == kMetalTexCube ) ? srcFace : 0;
		const NSUInteger dSlice = ( pDstTex->GetTarget() == kMetalTexCube ) ? dstFace : 0;

		// Fast path: 1:1 unscaled identical pixelFormat copy (including Depth/Stencil!) via MTLBlitCommandEncoder.
		if ( copyW == dstCopyW && copyH == dstCopyH && srcMTL.pixelFormat == dstMTL.pixelFormat && srcMTL.sampleCount == dstMTL.sampleCount )
		{
			EndRenderPass();
			id<MTLCommandBuffer> cmd = EnsureCommandBuffer();
			if ( !cmd )
				return;
			id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
			[blit copyFromTexture:srcMTL
					  sourceSlice:sSlice
					  sourceLevel:srcMip
					 sourceOrigin:MTLOriginMake( (NSUInteger)sRect[0], (NSUInteger)sRect[1], 0 )
					   sourceSize:MTLSizeMake( (NSUInteger)copyW, (NSUInteger)copyH, 1 )
						toTexture:dstMTL
				 destinationSlice:dSlice
				 destinationLevel:dstMip
				destinationOrigin:MTLOriginMake( (NSUInteger)dRect[0], (NSUInteger)dRect[1], 0 )];
			[blit endEncoding];
			return;
		}

		// Scaled or format-converting color blit via render pass quad.
		if ( !pSrcTex->IsDepth() && !pDstTex->IsDepth() )
		{
			id<MTLTexture> srcView = srcMTL;
			if ( srcMip > 0 || sSlice > 0 || pSrcTex->GetTarget() == kMetalTexCube )
			{
				srcView = [srcMTL newTextureViewWithPixelFormat:srcMTL.pixelFormat
													textureType:MTLTextureType2D
														 levels:NSMakeRange( srcMip, 1 )
														 slices:NSMakeRange( sSlice, 1 )];
			}
			BlitTextureWithQuad( srcView, srcW, srcH, sRect, dstMTL, dstW, dstH, (uint32_t)dSlice, dstMip, dRect, bLinearFilter, false );
		}
	}
}
