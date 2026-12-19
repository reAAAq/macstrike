//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_context.h - Native Apple Metal D3D9 Execution Context & State Tracker
//
//===================================================================================
#ifndef TOMETAL_CONTEXT_H
#define TOMETAL_CONTEXT_H

#include <stdint.h>
#include <stddef.h>
#include <atomic>
#include <memory>
#include <vector>
#include <unordered_map>

#include "metal_buffer.h"

#ifdef __OBJC__
@protocol MTLDevice;
@protocol MTLCommandQueue;
@protocol MTLCommandBuffer;
@protocol MTLRenderCommandEncoder;
@protocol MTLRenderPipelineState;
@protocol MTLDepthStencilState;
@protocol MTLSamplerState;
@protocol MTLTexture;
@protocol MTLBinaryArchive;
@class CAMetalLayer;
typedef id<MTLDevice>					MetalDeviceHandle;
typedef id<MTLCommandQueue>				MetalQueueHandle;
typedef id<MTLCommandBuffer>			MetalCmdBufHandle;
typedef id<MTLRenderCommandEncoder>		MetalRenderEncHandle;
typedef id<MTLRenderPipelineState>		MetalPSOHandle;
typedef id<MTLDepthStencilState>		MetalDSSHandle;
typedef id<MTLSamplerState>				MetalSamplerHandle;
typedef id<MTLTexture>					MetalTextureObjHandle;
typedef id<MTLBinaryArchive>			MetalBinaryArchiveHandle;
typedef CAMetalLayer *					MetalLayerHandle;
#else
typedef void *MetalDeviceHandle;
typedef void *MetalQueueHandle;
typedef void *MetalCmdBufHandle;
typedef void *MetalRenderEncHandle;
typedef void *MetalPSOHandle;
typedef void *MetalDSSHandle;
typedef void *MetalSamplerHandle;
typedef void *MetalTextureObjHandle;
typedef void *MetalBinaryArchiveHandle;
typedef void *MetalLayerHandle;
#endif

class CMetalTexture;
class CMetalShader;
class CMetalQuery;
class CMetalDrawablePrefetch;
class CMetalDisplayPresenter;
struct MetalPresentStats;
struct IDirect3DVertexDeclaration9;

struct MetalPresentConfig
{
	uint32_t	backBufferWidth;
	uint32_t	backBufferHeight;
	uint32_t	backBufferFormat;
	uint32_t	autoDepthStencilFormat;
	uint32_t	multiSampleCount;
	bool		bWindowed;
	bool		bVsync;
	bool		bEnableAutoDepthStencil;
	void		*pMetalLayer;
};

struct MetalSurfaceAttachment
{
	CMetalTexture	*pTex;
	uint32_t		face;
	uint32_t		mip;

	bool operator==( const MetalSurfaceAttachment &o ) const
	{
		return pTex == o.pTex && face == o.face && mip == o.mip;
	}
	bool operator!=( const MetalSurfaceAttachment &o ) const
	{
		return !( *this == o );
	}
};

struct MetalStreamBinding
{
	CMetalBuffer	*pBuffer;
	uint32_t		offsetBytes;
	uint32_t		strideBytes;
};

struct MetalSamplerDescState
{
	uint32_t	addressU;
	uint32_t	addressV;
	uint32_t	addressW;
	uint32_t	borderColor;
	uint32_t	magFilter;
	uint32_t	minFilter;
	uint32_t	mipFilter;
	float		mipMapLodBias;
	uint32_t	maxMipLevel;
	uint32_t	maxAnisotropy;
	uint32_t	srgbTexture;
	uint32_t	shadowFilter;
};

// Extra VS uniforms bound at [[buffer(17)]]
struct alignas(16) MetalVSExtraUniforms
{
	int32_t		vi[16][4];
	int32_t		vb[16];
	float		clipPlanes[2][4];
	float		posFixup[4];	// (2*halfPixelX, -2*halfPixelY, clipPlaneMaskAsFloat, 0)
	uint32_t	clipPlaneMask;
	uint32_t	pad[3];
};

// Extra PS uniforms bound at [[buffer(1)]]
struct alignas(16) MetalPSExtraUniforms
{
	int32_t		pi[16][4];
	int32_t		pb[16];
	int32_t		alphaTestEnable;
	int32_t		alphaTestFunc;	// D3DCMP_* (1..8)
	float		alphaTestRef;
	int32_t		srgbOutput;		// 1 if shader must linear->sRGB encode on non-sRGB RT (unused when RT is sRGB view)
};

struct MetalViewportState
{
	uint32_t	x;
	uint32_t	y;
	uint32_t	width;
	uint32_t	height;
	float		minZ;
	float		maxZ;
};

struct MetalScissorState
{
	int32_t		left;
	int32_t		top;
	int32_t		right;
	int32_t		bottom;
};

struct MetalPendingClear
{
	bool		bClearColor;
	bool		bClearDepth;
	bool		bClearStencil;
	uint32_t	colorARGB;
	float		depth;
	uint32_t	stencil;
};

class CMetalContext
{
public:
	static constexpr uint32_t kMaxStreams = 5;
	static constexpr uint32_t kDummyStreamIndex = 5;
	static constexpr uint32_t kVSFloatBufferIndex = 16;
	static constexpr uint32_t kVSExtraBufferIndex = 17;
	static constexpr uint32_t kPSFloatBufferIndex = 0;
	static constexpr uint32_t kPSExtraBufferIndex = 1;
	static constexpr uint32_t kMaxSamplers = 16;
	static constexpr uint32_t kMaxRenderTargets = 4;
	static constexpr uint32_t kMaxVSFloatConsts = 256;
	static constexpr uint32_t kMaxPSFloatConsts = 256;
	static constexpr uint32_t kFramesInFlight = 3;

	CMetalContext();
	~CMetalContext();

	bool Init( const MetalPresentConfig &cfg );
	void Shutdown();
	bool Reset( const MetalPresentConfig &cfg );

	MetalDeviceHandle GetMTLDevice() const { return m_device; }
	MetalQueueHandle GetMTLQueue() const { return m_commandQueue; }
	CMetalRingBuffer &GetRingBuffer() { return m_ringBuffer; }

	uint64_t GetCurrentFrameId() const { return m_nCurrentFrameId; }
	uint64_t GetCompletedFrameId() const { return m_nCompletedFrameId.load( std::memory_order_acquire ); }

	// Buffer pool management
	MetalBufferHandle AcquireBuffer( uint32_t sizeBytes );
	void RetireBuffer( MetalBufferHandle buf, uint32_t sizeBytes );
	void ReclaimRetiredBuffers();

	// Command buffer & TBDR render pass lifecycle
	MetalCmdBufHandle EnsureCommandBuffer();
	void EndRenderPass();
	void FlushCommandBuffer( bool bWaitUntilCompleted );

	// Frame lifecycle
	void BeginScene();
	void EndScene();
	void Present( CMetalTexture *pBackBufferTex );

	// Render Target & Depth-Stencil binding
	void SetColorTarget( uint32_t index, CMetalTexture *pTex, uint32_t face, uint32_t mip );
	void SetDepthTarget( CMetalTexture *pTex, uint32_t face, uint32_t mip );
	void ScrubTextureReferences( CMetalTexture *pTex );

	// Viewport, Scissor, Clip Planes
	void SetViewport( const MetalViewportState &vp );
	void GetViewport( MetalViewportState &vpOut ) const { vpOut = m_viewport; }
	void SetScissorRect( int32_t left, int32_t top, int32_t right, int32_t bottom );
	void SetClipPlane( uint32_t index, const float *pPlane4 );

	// Clear & Blit
	void Clear( uint32_t rectCount, const int32_t *pRectsXYXY, bool bColor, uint32_t colorARGB, bool bDepth, float z, bool bStencil, uint32_t stencil );
	void StretchRect(
		CMetalTexture *pSrcTex, uint32_t srcFace, uint32_t srcMip, const int32_t *pSrcRectLTRB,
		CMetalTexture *pDstTex, uint32_t dstFace, uint32_t dstMip, const int32_t *pDstRectLTRB,
		bool bLinearFilter );

	// Render States & Sampler States
	void SetRenderState( uint32_t d3dState, uint32_t value );
	void SetSamplerState( uint32_t stage, uint32_t d3dSampType, uint32_t value );
	void SetSamplerStates( uint32_t stage, uint32_t addrU, uint32_t addrV, uint32_t addrW, uint32_t minF, uint32_t magF, uint32_t mipF );
	void SetTexture( uint32_t stage, CMetalTexture *pTex );

	// Shaders & Constants
	void SetVertexShader( CMetalShader *pVS );
	void SetPixelShader( CMetalShader *pPS );
	void ScrubShaderReference( CMetalShader *pShader );

	void SetVertexShaderConstantF( uint32_t startReg, const float *pData, uint32_t vec4Count );
	void SetVertexShaderConstantB( uint32_t startReg, const int32_t *pData, uint32_t boolCount );
	void SetVertexShaderConstantI( uint32_t startReg, const int32_t *pData, uint32_t vec4iCount );
	void SetMaxUsedVertexShaderConstantsHint( uint32_t nMaxReg ) { m_nVSHighWaterHint = nMaxReg; }

	void SetPixelShaderConstantF( uint32_t startReg, const float *pData, uint32_t vec4Count );
	void SetPixelShaderConstantB( uint32_t startReg, const int32_t *pData, uint32_t boolCount );
	void SetPixelShaderConstantI( uint32_t startReg, const int32_t *pData, uint32_t vec4iCount );

	// Geometry bindings & Draw calls
	void SetVertexDeclaration( IDirect3DVertexDeclaration9 *pDecl );
	void ScrubVertexDeclaration( IDirect3DVertexDeclaration9 *pDecl );
	void SetStreamSource( uint32_t streamIndex, CMetalBuffer *pBuf, uint32_t offsetBytes, uint32_t strideBytes );
	void ScrubBufferReference( CMetalBuffer *pBuf );
	void SetIndices( CMetalBuffer *pIndexBuf, bool bIndex32 = false );

	void DrawPrimitive( uint32_t d3dPrimType, uint32_t startVertex, uint32_t primCount );
	void DrawIndexedPrimitive( uint32_t d3dPrimType, int32_t baseVertexIndex, uint32_t minVertexIndex, uint32_t numVertices, uint32_t startIndex, uint32_t primCount );
	void DrawIndexedPrimitiveUP( uint32_t d3dPrimType, uint32_t minVertexIndex, uint32_t numVertices, uint32_t primCount, const void *pIndexData, bool bIndex32, const void *pVertexData, uint32_t vertexStride );

	// Occlusion & Event Queries (M4)
	uint32_t AllocateOcclusionSlot( uint64_t **ppResultPtrOut );
	void BeginOcclusionQuery( uint32_t slotOffsetBytes );
	void EndOcclusionQuery();

	// RocketUI 2D HUD / Menu direct Metal hooks (M5)
	void BeginUIFrame( int viewportWidth, int viewportHeight );
	void EndUIFrame();
	uintptr_t CreateUITexture( const uint8_t *pRGBA8, uint32_t width, uint32_t height );
	void ReleaseUITexture( uintptr_t hTexture );
	void EnableUIScissor( bool bEnable );
	void SetUIScissor( int x, int y, int width, int height );
	void SetUITransform( const float *pColumnMajor4x4 );
	void EncodeUIGeometry( const void *vertices, int vertexCount, const int *indices,
		int indexCount, MetalTextureObjHandle texture, float x, float y );
	void RenderUIGeometry(
		const void *pRmlVertices, int numVertices,
		const int *pIndices, int numIndices,
		uintptr_t hTexture,
		float translateX, float translateY );

	double GetLastPresentMs() const { return m_flLastPresentMs; }

private:
	void ConfigurePresentation();
	std::unique_ptr<CMetalDrawablePrefetch> m_drawablePrefetch;
	std::unique_ptr<CMetalDisplayPresenter> m_displayPresenter;
	std::shared_ptr<MetalPresentStats> m_presentStats;

	void InitDefaultD3DStates();
	bool EnsureRenderEncoder();
	void ShutdownPipelines();
	bool EnsureBlitResources();
	MetalPSOHandle GetUIPipeline();
	void BlitTextureWithQuad(
		MetalTextureObjHandle srcTex, uint32_t srcW, uint32_t srcH, const int32_t *pSrcRectLTRB,
		MetalTextureObjHandle dstTex, uint32_t dstW, uint32_t dstH, uint32_t dstSlice, uint32_t dstMip, const int32_t *pDstRectLTRB,
		bool bLinearFilter, bool bFlipY = false );

public:
	struct RetiredBufferEntry
	{
		uint64_t			frameId;
		uint32_t			sizeBytes;
		MetalBufferHandle	buffer;
	};

	MetalDeviceHandle				m_device;
	MetalQueueHandle				m_commandQueue;
	MetalLayerHandle				m_metalLayer;
	MetalPresentConfig				m_presentCfg;

	void							*m_frameSemaphore; // dispatch_semaphore_t
	uint64_t						m_nCurrentFrameId;
	std::atomic<uint64_t>			m_nCompletedFrameId;
	uint32_t						m_nFrameSlot;

	CMetalRingBuffer				m_ringBuffer;
	MetalBufferHandle				m_dummyVertexBuffer;
	MetalBufferHandle				m_occlusionBuffer;
	uint64_t						*m_pOcclusionResults;
	uint32_t						m_nNextOcclusionSlot;

	std::vector<RetiredBufferEntry>	m_inFlightRetiredBuffers;
	std::unordered_multimap<uint32_t, MetalBufferHandle> m_freeBufferPool;
	size_t							m_nPooledBufferBytes;

	MetalCmdBufHandle				m_currentCmdBuf;
	MetalRenderEncHandle			m_currentRenderEnc;
	bool							m_bPassHasDraws;
	bool							m_bOcclusionCountingActive;
	uint32_t						m_nActiveOcclusionOffset;

	// Bound RT / DS targets
	MetalSurfaceAttachment			m_colorTargets[kMaxRenderTargets];
	MetalSurfaceAttachment			m_depthTarget;
	MetalSurfaceAttachment			m_encodedColorTargets[kMaxRenderTargets];
	MetalSurfaceAttachment			m_encodedDepthTarget;
	bool							m_bEncodedSRGBWrite;
	bool							m_bTargetsDirty;
	MetalPendingClear				m_pendingClear;

	// Viewport & Scissor
	MetalViewportState				m_viewport;
	MetalScissorState				m_scissor;
	bool							m_bViewportDirty;
	bool							m_bScissorDirty;

	// D3D9 Render States
	bool							m_bZEnable;
	bool							m_bZWriteEnable;
	uint32_t						m_nZFunc;
	uint8_t							m_colorWriteMask[kMaxRenderTargets];
	uint32_t						m_nCullMode;
	uint32_t						m_nFillMode;
	bool							m_bAlphaBlendEnable;
	uint32_t						m_nBlendOp;
	uint32_t						m_nSrcBlend;
	uint32_t						m_nDstBlend;
	bool							m_bSeparateAlphaBlendEnable;
	uint32_t						m_nBlendOpAlpha;
	uint32_t						m_nSrcBlendAlpha;
	uint32_t						m_nDstBlendAlpha;
	bool							m_bSRGBWriteEnable;
	bool							m_bAlphaTestEnable;
	uint32_t						m_nAlphaRef;
	uint32_t						m_nAlphaFunc;
	bool							m_bStencilEnable;
	uint32_t						m_nStencilFail;
	uint32_t						m_nStencilZFail;
	uint32_t						m_nStencilPass;
	uint32_t						m_nStencilFunc;
	uint32_t						m_nStencilRef;
	uint32_t						m_nStencilMask;
	uint32_t						m_nStencilWriteMask;
	bool							m_bTwoSidedStencil;
	uint32_t						m_nCCWStencilFail;
	uint32_t						m_nCCWStencilZFail;
	uint32_t						m_nCCWStencilPass;
	uint32_t						m_nCCWStencilFunc;
	bool							m_bScissorTestEnable;
	float							m_flDepthBias;
	float							m_flSlopeScaleDepthBias;
	bool							m_bAlphaToCoverage;
	uint32_t						m_nClipPlaneEnableMask;
	bool							m_bRasterStateDirty;
	bool							m_bDepthStencilDirty;
	bool							m_bPSOStateDirty;
	bool							m_bUberShaders = true;
	bool							m_bIntelGPU = false;

	// Samplers & Textures
	MetalSamplerDescState			m_samplers[kMaxSamplers];
	CMetalTexture					*m_boundTextures[kMaxSamplers];
	uint16_t						m_nDirtySamplerMask;
	uint16_t						m_nDirtyTextureMask;
	MetalTextureObjHandle			m_fallbackBlackTex2D;
	MetalTextureObjHandle			m_fallbackBlackTexCube;
	MetalTextureObjHandle			m_fallbackBlackTex3D;
	MetalTextureObjHandle			m_fallbackDepthTex2D;

	// Shaders & Constants
	CMetalShader					*m_pCurVS;
	CMetalShader					*m_pCurPS;
	float							m_vsConstantsF[kMaxVSFloatConsts][4];
	float							m_psConstantsF[kMaxPSFloatConsts][4];
	MetalVSExtraUniforms			m_vsExtra;
	MetalPSExtraUniforms			m_psExtra;
	uint32_t						m_nVSHighWaterHint;
	bool							m_bVSFloatDirty;
	bool							m_bVSExtraDirty;
	bool							m_bPSFloatDirty;
	bool							m_bPSExtraDirty;

	// Streams & Index Buffer
	IDirect3DVertexDeclaration9		*m_pCurVertexDecl;
	MetalStreamBinding				m_streams[kMaxStreams];
	CMetalBuffer					*m_pCurIndexBuffer;
	bool							m_bCurIndex32;
	bool							m_bVertexBuffersDirty;

	// State caches (populated in M4)
	std::unordered_map<uint64_t, MetalPSOHandle>		m_psoCache;
	std::unordered_map<uint64_t, MetalDSSHandle>		m_dssCache;
	std::unordered_map<uint64_t, MetalSamplerHandle>	m_samplerCache;
	MetalBinaryArchiveHandle							m_binaryArchive;
	MetalBinaryArchiveHandle							m_writeArchive;
	uint32_t											m_nNewPSOsSinceSave;

	// Internal Blit / Clear / RocketUI pipelines
	MetalPSOHandle					m_blitNearestPSO;
	MetalPSOHandle					m_blitLinearPSO;
	MetalSamplerHandle				m_blitNearestSampler;
	MetalSamplerHandle				m_blitLinearSampler;

	std::unordered_map<uint64_t, MetalPSOHandle> m_uiPipelines;
	std::unordered_map<uintptr_t, MetalTextureObjHandle> m_uiTextures;
	uintptr_t                       m_nextUITexture = 1;
	MetalTextureObjHandle           m_uiWhiteTexture;
	MetalTextureObjHandle           m_playerMask = nullptr;
	MetalSurfaceAttachment          m_playerMaskDepth{};
	MetalTextureObjHandle           m_contrastSource = nullptr;
	MetalPSOHandle                  m_contrastPSO = nullptr;
	uint32_t                        m_contrastFormat = 0, m_contrastSamples = 0;
	MetalDSSHandle					m_disabledDSS;
	int								m_nUIViewportW;
	int								m_nUIViewportH;
	bool							m_bUIScissorEnable;
	MetalScissorState				m_uiScissor;
	float							m_uiTransform[16];

	// Optional -metal_stats diagnostics. The GPU completion callback runs off-thread.
	bool m_collectStats = false;
	uint32_t m_statsFrames = 0;
	uint32_t m_syncFlushes = 0;
	double m_drawableWaitMs = 0, m_frameSlotWaitMs = 0, m_flushWaitMs = 0;
	std::atomic<uint64_t> m_gpuMicros{0};
	double							m_flLastPresentMs;
};

extern CMetalContext *g_pMetalContext;

#endif // TOMETAL_CONTEXT_H
