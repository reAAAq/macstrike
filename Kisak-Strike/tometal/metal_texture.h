//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_texture.h - D3D9 2D / Cube / 3D Textures, Zero-Copy sRGB Views, & RT Surfaces
//
//===================================================================================
#ifndef TOMETAL_TEXTURE_H
#define TOMETAL_TEXTURE_H

#include <stdint.h>
#include <stddef.h>
#include <vector>
#include <string>

#include "metal_context.h"

enum EMetalTexTarget
{
	kMetalTex2D   = 0,
	kMetalTexCube = 1,
	kMetalTex3D   = 2,
};

enum EMetalTexFlags : uint32_t
{
	kMetalTexFlagRenderTarget = ( 1u << 0 ),
	kMetalTexFlagDepth        = ( 1u << 1 ),
	kMetalTexFlagStencil      = ( 1u << 2 ),
	kMetalTexFlagSRGB         = ( 1u << 3 ),
	kMetalTexFlagDynamic      = ( 1u << 4 ),
	kMetalTexFlagAutoMipmap   = ( 1u << 5 ),
};

struct MetalTexCreateDesc
{
	EMetalTexTarget	target;
	uint32_t		width;
	uint32_t		height;
	uint32_t		depth;
	uint32_t		levels;			// 0 = full mip chain
	uint32_t		d3dFormat;
	uint32_t		multiSampleCount;
	uint32_t		flags;
	const char		*debugLabel;
};

struct MetalTexBox
{
	int32_t	left;
	int32_t	top;
	int32_t	front;
	int32_t	right;
	int32_t	bottom;
	int32_t	back;
};

class CMetalTexture
{
public:
	CMetalTexture( CMetalContext *pCtx, const MetalTexCreateDesc &desc );
	~CMetalTexture();

	bool IsValid() const { return m_bIsNullFormat || ( m_mtlTexLinear != nullptr ); }
	bool IsNullFormat() const { return m_bIsNullFormat; }
	bool IsDepth() const { return ( m_flags & kMetalTexFlagDepth ) != 0; }
	bool IsStencil() const { return ( m_flags & kMetalTexFlagStencil ) != 0; }
	bool IsRenderTarget() const { return ( m_flags & kMetalTexFlagRenderTarget ) != 0; }
	bool HasSRGBView() const { return m_mtlTexSRGB != nullptr; }
	bool IsDefaultSRGB() const { return ( m_flags & kMetalTexFlagSRGB ) != 0; }

	EMetalTexTarget GetTarget() const { return m_target; }
	uint32_t GetD3DFormat() const { return m_d3dFormat; }
	uint32_t GetWidth( uint32_t mip = 0 ) const;
	uint32_t GetHeight( uint32_t mip = 0 ) const;
	uint32_t GetDepth( uint32_t mip = 0 ) const;
	uint32_t GetMipCount() const { return m_mipCount; }
	uint32_t GetFaceCount() const { return m_faceCount; }
	uint32_t GetSampleCount() const { return m_sampleCount; }
	uint32_t GetMTLPixelFormat( bool bSRGB ) const { return ( bSRGB && m_mtlFormatSRGB != 0 ) ? m_mtlFormatSRGB : m_mtlFormatLinear; }

	// Zero-copy sRGB / Linear view selector (used both by samplers and D3DRS_SRGBWRITEENABLE RTs!)
	MetalTextureObjHandle GetMTLTexture( bool bWantSRGB ) const
	{
		if ( bWantSRGB && m_mtlTexSRGB )
			return m_mtlTexSRGB;
		return m_mtlTexLinear;
	}

	// MSAA resolve target (if sampleCount > 1); returns single-sampled texture after resolving.
	MetalTextureObjHandle GetResolvedMTLTexture( bool bWantSRGB );

	// MSAA attachment helpers for native Apple Silicon TBDR hardware resolve
	bool IsMultisampled() const { return m_sampleCount > 1 && m_msaaTexLinear != nullptr; }
	MetalTextureObjHandle GetMSAAMTLTexture( bool bWantSRGB ) const
	{
		if ( bWantSRGB && m_msaaTexSRGB )
			return m_msaaTexSRGB;
		return m_msaaTexLinear;
	}

	// CPU Lock / Unlock for 2D, Cube, and 3D slices
	bool LockSlice(
		uint32_t face, uint32_t mip,
		const MetalTexBox *pBox,
		bool bReadOnly, bool bDiscard,
		void **ppBitsOut, int32_t *pRowPitchOut, int32_t *pSlicePitchOut );

	bool UnlockSlice( uint32_t face, uint32_t mip );

private:
	enum class StagingState { Initial, Released, Incremental };

	struct SliceState
	{
		uint32_t				width;
		uint32_t				height;
		uint32_t				depth;
		uint32_t				d3dRowPitch;
		uint32_t				d3dSlicePitch;
		std::vector<uint8_t>	staging;
		bool					bLocked;
		bool					bReadOnlyLock;
		StagingState			stagingState;
		MetalTexBox				lockedBox;
	};

	uint32_t CalcSliceIndex( uint32_t face, uint32_t mip ) const
	{
		return mip * m_faceCount + face;
	}

	bool ReadbackSliceFromGPU( uint32_t face, uint32_t mip );
	void UploadSliceToGPU( uint32_t face, uint32_t mip, const SliceState &slice );

private:
	CMetalContext			*m_pCtx;
	EMetalTexTarget			m_target;
	uint32_t				m_width;
	uint32_t				m_height;
	uint32_t				m_depth;
	uint32_t				m_mipCount;
	uint32_t				m_faceCount;
	uint32_t				m_d3dFormat;
	uint32_t				m_sampleCount;
	uint32_t				m_flags;
	bool					m_bIsNullFormat;
	bool					m_bPrivateStorage;

	uint32_t				m_blockSize;		// 1 or 4 (for BC1/2/3)
	uint32_t				m_d3dBytesPerBlock;	// D3D CPU staging bytes per block/texel
	uint32_t				m_mtlBytesPerBlock;	// Metal GPU upload bytes per block/texel
	uint32_t				m_mtlFormatLinear;
	uint32_t				m_mtlFormatSRGB;

	MetalTextureObjHandle	m_mtlTexLinear;
	MetalTextureObjHandle	m_mtlTexSRGB;
	MetalTextureObjHandle	m_msaaTexLinear;
	MetalTextureObjHandle	m_msaaTexSRGB;

	std::vector<SliceState>	m_slices;
	std::string				m_debugLabel;
};

#endif // TOMETAL_TEXTURE_H
