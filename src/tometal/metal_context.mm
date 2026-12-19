//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_context.mm - Native Apple Metal D3D9 Execution Context & Swapchain
//
//===================================================================================
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <dispatch/dispatch.h>

#include <string.h>
#include <math.h>
#include <algorithm>
#include <atomic>

#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "tier0/icommandline.h"
#include "tier0/fasttimer.h"
#include "tier1/strtools.h"
#include "togl/rendermechanism.h"
#include "tometal/tometal.h"

#include "metal_context.h"
#include "metal_present_stats.h"
#include "metal_display_link.h"
#include "metal_shader.h"

CMetalContext *g_pMetalContext = nullptr;

//-----------------------------------------------------------------------------
// Global ToMetal public helpers
//-----------------------------------------------------------------------------
static std::atomic<int> s_uberMode{ -1 };
static std::atomic<bool> s_uberActive{ true };
std::atomic<unsigned> g_metalSharedPipelines{ 0 };
std::atomic<unsigned> g_metalSpecializedPipelines{ 0 };

void ToMetal_SetUberShaders( int mode )
{
	s_uberMode.store( mode, std::memory_order_relaxed );
}

void ToMetal_GetUberShaderStats( bool &enabled, unsigned &shared, unsigned &specialized )
{
	enabled = s_uberActive.load( std::memory_order_relaxed );
	shared = g_metalSharedPipelines.load( std::memory_order_relaxed );
	specialized = g_metalSpecializedPipelines.load( std::memory_order_relaxed );
}

static void ApplyUberMode( CMetalContext *ctx )
{
	const int mode = s_uberMode.load( std::memory_order_relaxed );
	const bool enabled = mode < 0 ? !ctx->m_bIntelGPU : mode != 0;
	if ( ctx->m_bUberShaders != enabled )
	{
		ctx->m_bUberShaders = enabled;
		ctx->m_bPSOStateDirty = true;
	}
	s_uberActive.store( enabled, std::memory_order_relaxed );
}

bool ToMetal_IsEnabled()
{
	if ( CommandLine()->FindParm( "-gl" ) )
		return false;
	return true;
}

bool ToMetal_IsActive()
{
	return g_pMetalContext != nullptr;
}

void ToMetal_FillAdapterInfo(
	char *pDriverOut, size_t driverLen,
	char *pDescOut, size_t descLen,
	uint64_t *pVideoMemoryBytesOut )
{
	@autoreleasepool
	{
		id<MTLDevice> dev = g_pMetalContext ? g_pMetalContext->GetMTLDevice() : MTLCreateSystemDefaultDevice();
		const char *pszName = dev ? [[dev name] UTF8String] : "Apple Silicon Metal GPU";
		uint64_t memBytes = dev ? (uint64_t)[dev recommendedMaxWorkingSetSize] : ( 4ULL * 1024ULL * 1024ULL * 1024ULL );
		if ( memBytes == 0 )
		{
			memBytes = 4ULL * 1024ULL * 1024ULL * 1024ULL;
		}
		if ( pDriverOut && driverLen > 0 )
		{
			V_snprintf( pDriverOut, (int)driverLen, "Metal (%s)", pszName );
		}
		if ( pDescOut && descLen > 0 )
		{
			V_snprintf( pDescOut, (int)descLen, "%s (Native Metal) - %lluMB UMA",
				pszName, (unsigned long long)( memBytes >> 20 ) );
		}
		if ( pVideoMemoryBytesOut )
		{
			*pVideoMemoryBytesOut = memBytes;
		}
	}
}

void ToMetal_BeginUIFrame( int viewportWidth, int viewportHeight )
{
	if ( g_pMetalContext )
		g_pMetalContext->BeginUIFrame( viewportWidth, viewportHeight );
}

void ToMetal_EndUIFrame()
{
	if ( g_pMetalContext )
		g_pMetalContext->EndUIFrame();
}

uintptr_t ToMetal_CreateUITexture( const uint8_t *pRGBA8, uint32_t width, uint32_t height )
{
	return g_pMetalContext ? g_pMetalContext->CreateUITexture( pRGBA8, width, height ) : 0;
}

void ToMetal_ReleaseUITexture( uintptr_t hTexture )
{
	if ( g_pMetalContext )
		g_pMetalContext->ReleaseUITexture( hTexture );
}

void ToMetal_EnableUIScissor( bool bEnable )
{
	if ( g_pMetalContext )
		g_pMetalContext->EnableUIScissor( bEnable );
}

void ToMetal_SetUIScissor( int x, int y, int width, int height )
{
	if ( g_pMetalContext )
		g_pMetalContext->SetUIScissor( x, y, width, height );
}

void ToMetal_SetUITransform( const float *pColumnMajor4x4 )
{
	if ( g_pMetalContext )
		g_pMetalContext->SetUITransform( pColumnMajor4x4 );
}

void ToMetal_RenderUIGeometry(
	const void *pRmlVertices, int numVertices,
	const int *pIndices, int numIndices,
	uintptr_t hTexture,
	float translateX, float translateY )
{
	if ( g_pMetalContext )
	{
		g_pMetalContext->RenderUIGeometry( pRmlVertices, numVertices, pIndices, numIndices, hTexture, translateX, translateY );
	}
}

//-----------------------------------------------------------------------------
// Internal Blit Shader Source (used by Present & StretchRect)
//-----------------------------------------------------------------------------
static NSString *const kToMetalBlitMSL = @R"MSL(
#include <metal_stdlib>
using namespace metal;

struct BlitUniforms
{
	float4 uvRect; // (u0, v0, u1 - u0, v1 - v0)
	float4 ndcRect; // (x0, y0, x1 - x0, y1 - y0)
};

struct BlitVSOut
{
	float4 pos [[position]];
	float2 uv;
};

vertex BlitVSOut tometal_blit_vs(
	uint vid [[vertex_id]],
	constant BlitUniforms &u [[buffer(0)]] )
{
	float2 corner = float2( (vid == 1 || vid == 3) ? 1.0 : 0.0, (vid >= 2) ? 1.0 : 0.0 );
	BlitVSOut out;
	float2 ndc = u.ndcRect.xy + corner * u.ndcRect.zw;
	out.pos = float4( ndc.x, ndc.y, 0.0, 1.0 );
	out.uv = u.uvRect.xy + float2( corner.x, 1.0 - corner.y ) * u.uvRect.zw;
	return out;
}

fragment float4 tometal_blit_ps(
	BlitVSOut in [[stage_in]],
	texture2d<float> srcTex [[texture(0)]],
	sampler samp [[sampler(0)]] )
{
	return srcTex.sample( samp, in.uv );
}
)MSL";

// Only the drawable acquisition runs off-thread. A single outstanding request
// bounds the work even if the window is occluded. The group hands ownership of
// the drawable back to the render thread before it is read or replaced.
class CMetalDrawablePrefetch
{
public:
	explicit CMetalDrawablePrefetch( CAMetalLayer *layer ) : m_layer( layer )
	{
		Request();
	}

	~CMetalDrawablePrefetch()
	{
		dispatch_group_wait( m_pending, DISPATCH_TIME_FOREVER );
	}

	id<CAMetalDrawable> TryTake()
	{
		if ( dispatch_group_wait( m_pending, DISPATCH_TIME_NOW ) != 0 )
			return nil;

		id<CAMetalDrawable> drawable = m_ready;
		m_ready = nil;
		Request(); // Also retry a timed-out nextDrawable on the next frame.
		return drawable;
	}

private:
	void Request()
	{
		dispatch_group_async( m_pending, dispatch_get_global_queue( QOS_CLASS_USER_INTERACTIVE, 0 ), ^{
			@autoreleasepool
			{
				m_ready = [m_layer nextDrawable];
			}
		} );
	}

	CAMetalLayer *m_layer;
	dispatch_group_t m_pending = dispatch_group_create();
	id<CAMetalDrawable> m_ready = nil;
};

void CMetalContext::ConfigurePresentation()
{
	if ( m_metalLayer )
		m_metalLayer.framebufferOnly = NO;
	if ( !m_metalLayer || m_presentCfg.bVsync )
		return;

	const bool displayLink = CommandLine()->FindParm( "-metal_display_link" ) != 0;
	if ( displayLink )
	{
		const int hz = std::max( 24, std::min( 480, CommandLine()->ParmValue( "-metal_display_hz", 120 ) ) );
		auto presenter = std::make_unique<CMetalDisplayPresenter>();
		m_metalLayer.framebufferOnly = YES;
		m_metalLayer.displaySyncEnabled = YES;
		if ( presenter->Start( m_metalLayer, hz, m_presentStats, m_blitLinearPSO, m_blitLinearSampler ) )
		{
			m_displayPresenter = std::move( presenter );
			Msg( "[ToMetal] CAMetalDisplayLink enabled, requesting %d Hz\n", hz );
			return;
		}
		m_metalLayer.framebufferOnly = NO;
		m_metalLayer.displaySyncEnabled = NO;
		Warning( "[ToMetal] CAMetalDisplayLink unavailable, using drawable prefetch\n" );
	}
	if ( displayLink || CommandLine()->FindParm( "-metal_async_present" ) )
	{
		m_drawablePrefetch.reset( new CMetalDrawablePrefetch( m_metalLayer ) );
		Msg( "[ToMetal] Async presentation enabled (one prefetched drawable)\n" );
	}
}

//-----------------------------------------------------------------------------
// CMetalContext Implementation
//-----------------------------------------------------------------------------
CMetalContext::CMetalContext()
	: m_device( nil )
	, m_commandQueue( nil )
	, m_metalLayer( nil )
	, m_frameSemaphore( nullptr )
	, m_nCurrentFrameId( 1 )
	, m_nCompletedFrameId( 0 )
	, m_nFrameSlot( 0 )
	, m_dummyVertexBuffer( nil )
	, m_occlusionBuffer( nil )
	, m_pOcclusionResults( nullptr )
	, m_nNextOcclusionSlot( 0 )
	, m_nPooledBufferBytes( 0 )
	, m_currentCmdBuf( nil )
	, m_currentRenderEnc( nil )
	, m_bPassHasDraws( false )
	, m_bOcclusionCountingActive( false )
	, m_nActiveOcclusionOffset( 0 )
	, m_bEncodedSRGBWrite( false )
	, m_bTargetsDirty( true )
	, m_bViewportDirty( true )
	, m_bScissorDirty( true )
	, m_bRasterStateDirty( true )
	, m_bDepthStencilDirty( true )
	, m_bPSOStateDirty( true )
	, m_nDirtySamplerMask( 0xFFFF )
	, m_nDirtyTextureMask( 0xFFFF )
	, m_fallbackBlackTex2D( nil )
	, m_fallbackBlackTexCube( nil )
	, m_fallbackBlackTex3D( nil )
	, m_fallbackDepthTex2D( nil )
	, m_pCurVS( nullptr )
	, m_pCurPS( nullptr )
	, m_nVSHighWaterHint( kMaxVSFloatConsts )
	, m_bVSFloatDirty( true )
	, m_bVSExtraDirty( true )
	, m_bPSFloatDirty( true )
	, m_bPSExtraDirty( true )
	, m_pCurVertexDecl( nullptr )
	, m_pCurIndexBuffer( nullptr )
	, m_bCurIndex32( false )
	, m_bVertexBuffersDirty( true )
	, m_binaryArchive( nil )
	, m_writeArchive( nil )
	, m_nNewPSOsSinceSave( 0 )
	, m_blitNearestPSO( nil )
	, m_blitLinearPSO( nil )
	, m_blitNearestSampler( nil )
	, m_blitLinearSampler( nil )
	, m_disabledDSS( nil )
	, m_nUIViewportW( 0 )
	, m_nUIViewportH( 0 )
	, m_bUIScissorEnable( false )
	, m_flLastPresentMs( 0.0 )
{
	memset( &m_presentCfg, 0, sizeof( m_presentCfg ) );
	memset( m_colorTargets, 0, sizeof( m_colorTargets ) );
	memset( &m_depthTarget, 0, sizeof( m_depthTarget ) );
	memset( m_encodedColorTargets, 0, sizeof( m_encodedColorTargets ) );
	memset( &m_encodedDepthTarget, 0, sizeof( m_encodedDepthTarget ) );
	memset( &m_pendingClear, 0, sizeof( m_pendingClear ) );
	memset( m_boundTextures, 0, sizeof( m_boundTextures ) );
	memset( m_vsConstantsF, 0, sizeof( m_vsConstantsF ) );
	memset( m_psConstantsF, 0, sizeof( m_psConstantsF ) );
	memset( &m_vsExtra, 0, sizeof( m_vsExtra ) );
	memset( &m_psExtra, 0, sizeof( m_psExtra ) );
	memset( m_streams, 0, sizeof( m_streams ) );
	memset( &m_uiScissor, 0, sizeof( m_uiScissor ) );
	memset( m_uiTransform, 0, sizeof( m_uiTransform ) );

	InitDefaultD3DStates();
}

CMetalContext::~CMetalContext()
{
	Shutdown();
}

void CMetalContext::InitDefaultD3DStates()
{
	m_bZEnable = true;
	m_bZWriteEnable = true;
	m_nZFunc = D3DCMP_LESSEQUAL;
	for ( uint32_t i = 0; i < kMaxRenderTargets; ++i )
		m_colorWriteMask[i] = 0x0F;

	m_nCullMode = D3DCULL_CCW;
	m_nFillMode = D3DFILL_SOLID;
	m_bAlphaBlendEnable = false;
	m_nBlendOp = D3DBLENDOP_ADD;
	m_nSrcBlend = D3DBLEND_ONE;
	m_nDstBlend = D3DBLEND_ZERO;
	m_bSeparateAlphaBlendEnable = false;
	m_nBlendOpAlpha = D3DBLENDOP_ADD;
	m_nSrcBlendAlpha = D3DBLEND_ONE;
	m_nDstBlendAlpha = D3DBLEND_ZERO;
	m_bSRGBWriteEnable = false;

	m_bAlphaTestEnable = false;
	m_nAlphaRef = 0;
	m_nAlphaFunc = D3DCMP_GREATEREQUAL;

	m_bStencilEnable = false;
	m_nStencilFail = D3DSTENCILOP_KEEP;
	m_nStencilZFail = D3DSTENCILOP_KEEP;
	m_nStencilPass = D3DSTENCILOP_KEEP;
	m_nStencilFunc = D3DCMP_ALWAYS;
	m_nStencilRef = 0;
	m_nStencilMask = 0xFFFFFFFF;
	m_nStencilWriteMask = 0xFFFFFFFF;
	m_bTwoSidedStencil = false;
	m_nCCWStencilFail = D3DSTENCILOP_KEEP;
	m_nCCWStencilZFail = D3DSTENCILOP_KEEP;
	m_nCCWStencilPass = D3DSTENCILOP_KEEP;
	m_nCCWStencilFunc = D3DCMP_ALWAYS;

	m_bScissorTestEnable = false;
	m_flDepthBias = 0.0f;
	m_flSlopeScaleDepthBias = 0.0f;
	m_bAlphaToCoverage = false;
	m_nClipPlaneEnableMask = 0;

	m_psExtra.alphaTestEnable = 0;
	m_psExtra.alphaTestFunc = D3DCMP_GREATEREQUAL;
	m_psExtra.alphaTestRef = 0.0f;
	m_psExtra.srgbOutput = 0;

	for ( uint32_t i = 0; i < kMaxSamplers; ++i )
	{
		m_samplers[i].addressU = D3DTADDRESS_WRAP;
		m_samplers[i].addressV = D3DTADDRESS_WRAP;
		m_samplers[i].addressW = D3DTADDRESS_WRAP;
		m_samplers[i].borderColor = 0;
		m_samplers[i].magFilter = D3DTEXF_POINT;
		m_samplers[i].minFilter = D3DTEXF_POINT;
		m_samplers[i].mipFilter = D3DTEXF_NONE;
		m_samplers[i].mipMapLodBias = 0.0f;
		m_samplers[i].maxMipLevel = 0;
		m_samplers[i].maxAnisotropy = 1;
		m_samplers[i].srgbTexture = 0;
		m_samplers[i].shadowFilter = 0;
	}
}

bool CMetalContext::Init( const MetalPresentConfig &cfg )
{
	@autoreleasepool
	{
		const bool trace = CommandLine()->FindParm( "-metal_present_trace" ) != 0;
		m_collectStats = trace || CommandLine()->FindParm( "-metal_stats" ) != 0;
		if ( m_collectStats )
		{
			m_presentStats = std::make_shared<MetalPresentStats>();
			m_presentStats->trace = trace;
		}
		m_presentCfg = cfg;
		m_device = MTLCreateSystemDefaultDevice();
		if ( !m_device )
		{
			Warning( "[ToMetal] MTLCreateSystemDefaultDevice() failed!\n" );
			return false;
		}

		m_bIntelGPU = [m_device.name localizedCaseInsensitiveContainsString:@"Intel"];
		ApplyUberMode( this );
		m_commandQueue = [m_device newCommandQueueWithMaxCommandBufferCount:64];
		if ( !m_commandQueue )
		{
			Warning( "[ToMetal] Failed to create MTLCommandQueue!\n" );
			return false;
		}
		m_commandQueue.label = @"KisakStrike_ToMetal_Queue";

		m_metalLayer = (__bridge CAMetalLayer *)cfg.pMetalLayer;
		if ( m_metalLayer )
		{
			m_metalLayer.device = m_device;
			m_metalLayer.pixelFormat = MTLPixelFormatBGRA8Unorm;
			m_metalLayer.framebufferOnly = NO;
			m_metalLayer.drawableSize = CGSizeMake( cfg.backBufferWidth, cfg.backBufferHeight );
			if ( [m_metalLayer respondsToSelector:@selector(setDisplaySyncEnabled:)] )
			{
				m_metalLayer.displaySyncEnabled = cfg.bVsync ? YES : NO;
			}
			if ( [m_metalLayer respondsToSelector:@selector(setMaximumDrawableCount:)] )
			{
				m_metalLayer.maximumDrawableCount = kFramesInFlight;
			}
		}

		dispatch_semaphore_t sem = dispatch_semaphore_create( kFramesInFlight );
		m_frameSemaphore = (__bridge_retained void *)sem;
		// Claim slot 0 for the initial frame before first Present().
		dispatch_semaphore_wait( sem, DISPATCH_TIME_FOREVER );

		if ( !m_ringBuffer.Init( this ) )
		{
			Warning( "[ToMetal] Failed to allocate UMA RingBuffer!\n" );
			return false;
		}
		m_ringBuffer.BeginFrameSlot( 0 );

		// Create 64-byte constant dummy vertex buffer providing default (0, 0, 0, 1) attributes.
		const float dummyVec[16] = {
			0.0f, 0.0f, 0.0f, 1.0f,
			0.0f, 0.0f, 0.0f, 1.0f,
			0.0f, 0.0f, 0.0f, 1.0f,
			0.0f, 0.0f, 0.0f, 1.0f
		};
		m_dummyVertexBuffer = [m_device newBufferWithBytes:dummyVec length:sizeof( dummyVec ) options:MTLResourceStorageModeShared];
		m_dummyVertexBuffer.label = @"ToMetal_DummyVertexStream";

		// Create shared visibilityResultBuffer ring (4096 * 8 = 32 KB) for occlusion queries.
		constexpr uint32_t kOcclusionSlots = 4096;
		m_occlusionBuffer = [m_device newBufferWithLength:( kOcclusionSlots * sizeof( uint64_t ) )
												  options:MTLResourceStorageModeShared];
		m_occlusionBuffer.label = @"ToMetal_VisibilityResults";
		m_pOcclusionResults = static_cast<uint64_t *>( [m_occlusionBuffer contents] );
		memset( m_pOcclusionResults, 0, kOcclusionSlots * sizeof( uint64_t ) );

		// Create 1x1 fallback textures (2D, Cube, 3D, Depth2D) so unbound shader texture slots are always valid in Metal.
		{
			const uint32_t blackPixel = 0xFF000000; // opaque alpha, black RGB
			MTLTextureDescriptor *td2d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:1 height:1 mipmapped:NO];
			td2d.usage = MTLTextureUsageShaderRead;
			m_fallbackBlackTex2D = [m_device newTextureWithDescriptor:td2d];
			[m_fallbackBlackTex2D replaceRegion:MTLRegionMake2D( 0, 0, 1, 1 ) mipmapLevel:0 withBytes:&blackPixel bytesPerRow:4];

			MTLTextureDescriptor *tdCube = [MTLTextureDescriptor textureCubeDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm size:1 mipmapped:NO];
			tdCube.usage = MTLTextureUsageShaderRead;
			m_fallbackBlackTexCube = [m_device newTextureWithDescriptor:tdCube];
			for ( NSUInteger face = 0; face < 6; ++face )
			{
				[m_fallbackBlackTexCube replaceRegion:MTLRegionMake2D( 0, 0, 1, 1 ) mipmapLevel:0 slice:face withBytes:&blackPixel bytesPerRow:4 bytesPerImage:4];
			}

			MTLTextureDescriptor *td3d = [[MTLTextureDescriptor alloc] init];
			td3d.textureType = MTLTextureType3D;
			td3d.pixelFormat = MTLPixelFormatBGRA8Unorm;
			td3d.width = 1;
			td3d.height = 1;
			td3d.depth = 1;
			td3d.usage = MTLTextureUsageShaderRead;
			m_fallbackBlackTex3D = [m_device newTextureWithDescriptor:td3d];
			[m_fallbackBlackTex3D replaceRegion:MTLRegionMake3D( 0, 0, 0, 1, 1, 1 ) mipmapLevel:0 slice:0 withBytes:&blackPixel bytesPerRow:4 bytesPerImage:4];

			MTLTextureDescriptor *tdDepth = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatDepth32Float width:1 height:1 mipmapped:NO];
			tdDepth.storageMode = MTLStorageModePrivate;
			tdDepth.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
			m_fallbackDepthTex2D = [m_device newTextureWithDescriptor:tdDepth];

			// Clear fallback depth texture to 1.0 (unoccluded) once at startup.
			id<MTLCommandBuffer> initCmd = [m_commandQueue commandBuffer];
			MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
			rpd.depthAttachment.texture = m_fallbackDepthTex2D;
			rpd.depthAttachment.loadAction = MTLLoadActionClear;
			rpd.depthAttachment.storeAction = MTLStoreActionStore;
			rpd.depthAttachment.clearDepth = 1.0;
			id<MTLRenderCommandEncoder> enc = [initCmd renderCommandEncoderWithDescriptor:rpd];
			[enc endEncoding];
			[initCmd commit];
		}

		// Initialize viewport & scissor to backbuffer bounds.
		m_viewport = { 0, 0, cfg.backBufferWidth, cfg.backBufferHeight, 0.0f, 1.0f };
		m_scissor = { 0, 0, (int32_t)cfg.backBufferWidth, (int32_t)cfg.backBufferHeight };

		EnsureBlitResources();

		g_pMetalContext = this;
		ConfigurePresentation();
		Msg( "[ToMetal] Initialized native Metal backend on '%s' (%ux%u, vsync=%d, maxWorkingSet=%llu MB)\n",
			[[m_device name] UTF8String],
			cfg.backBufferWidth, cfg.backBufferHeight,
			cfg.bVsync ? 1 : 0,
			(unsigned long long)( [m_device recommendedMaxWorkingSetSize] >> 20 ) );
		return true;
	}
}

void CMetalContext::Shutdown()
{
	@autoreleasepool
	{
		m_displayPresenter.reset();
		m_drawablePrefetch.reset();
		FlushCommandBuffer( true );

		if ( g_pMetalContext == this )
		{
			g_pMetalContext = nullptr;
		}

		m_ringBuffer.Shutdown();

		m_inFlightRetiredBuffers.clear();
		m_freeBufferPool.clear();
		m_nPooledBufferBytes = 0;

		ToMetal_ClearShaderLibraryCache();
		ShutdownPipelines();
		m_dssCache.clear();
		m_samplerCache.clear();

		m_blitNearestPSO = nil;
		m_blitLinearPSO = nil;
		m_blitNearestSampler = nil;
		m_blitLinearSampler = nil;
		m_uiPipelines.clear();
		m_uiTextures.clear();
		m_uiWhiteTexture = nil;
		m_playerMask = nil;
		m_playerMaskDepth = {};
		m_contrastSource = nil;
		m_contrastPSO = nil;
		m_contrastFormat = m_contrastSamples = 0;
		m_disabledDSS = nil;

		m_fallbackBlackTex2D = nil;
		m_fallbackBlackTexCube = nil;
		m_fallbackBlackTex3D = nil;
		m_fallbackDepthTex2D = nil;
		m_dummyVertexBuffer = nil;
		m_occlusionBuffer = nil;
		m_pOcclusionResults = nullptr;

		if ( m_frameSemaphore )
		{
			dispatch_semaphore_t sem = (__bridge_transfer dispatch_semaphore_t)m_frameSemaphore;
			// Drain all in-flight Present() command buffers, then restore semaphore to initial count.
			for ( uint32_t i = 0; i < kFramesInFlight - 1; ++i )
			{
				dispatch_semaphore_wait( sem, DISPATCH_TIME_FOREVER );
			}
			for ( uint32_t i = 0; i < kFramesInFlight; ++i )
			{
				dispatch_semaphore_signal( sem );
			}
			sem = nil;
			m_frameSemaphore = nullptr;
		}

		m_commandQueue = nil;
		m_device = nil;
		m_metalLayer = nil;
	}
}

bool CMetalContext::Reset( const MetalPresentConfig &cfg )
{
	@autoreleasepool
	{
		// Discard any prefetched drawable before resizing or changing layers.
		m_displayPresenter.reset();
		m_drawablePrefetch.reset();
		FlushCommandBuffer( true );
		ReclaimRetiredBuffers();

		m_presentCfg = cfg;
		if ( cfg.pMetalLayer )
		{
			m_metalLayer = (__bridge CAMetalLayer *)cfg.pMetalLayer;
		}
		if ( m_metalLayer )
		{
			m_metalLayer.drawableSize = CGSizeMake( cfg.backBufferWidth, cfg.backBufferHeight );
			if ( [m_metalLayer respondsToSelector:@selector(setDisplaySyncEnabled:)] )
			{
				m_metalLayer.displaySyncEnabled = cfg.bVsync ? YES : NO;
			}
		}

		ConfigurePresentation();
		m_viewport = { 0, 0, cfg.backBufferWidth, cfg.backBufferHeight, 0.0f, 1.0f };
		m_scissor = { 0, 0, (int32_t)cfg.backBufferWidth, (int32_t)cfg.backBufferHeight };
		m_bViewportDirty = true;
		m_bScissorDirty = true;
		m_bTargetsDirty = true;
		return true;
	}
}

//-----------------------------------------------------------------------------
// UMA Buffer Recycle Pool
//-----------------------------------------------------------------------------
MetalBufferHandle CMetalContext::AcquireBuffer( uint32_t sizeBytes )
{
	auto it = m_freeBufferPool.find( sizeBytes );
	if ( it != m_freeBufferPool.end() )
	{
		id<MTLBuffer> buf = it->second;
		m_freeBufferPool.erase( it );
		if ( m_nPooledBufferBytes >= sizeBytes )
			m_nPooledBufferBytes -= sizeBytes;
		else
			m_nPooledBufferBytes = 0;
		return buf;
	}

	if ( !m_device )
		return nil;

	return [m_device newBufferWithLength:sizeBytes options:MTLResourceStorageModeShared];
}

void CMetalContext::RetireBuffer( MetalBufferHandle buf, uint32_t sizeBytes )
{
	if ( !buf )
		return;
	m_inFlightRetiredBuffers.push_back( { m_nCurrentFrameId, sizeBytes, buf } );
}

void CMetalContext::ReclaimRetiredBuffers()
{
	const uint64_t completedId = GetCompletedFrameId();
	constexpr size_t kMaxPoolBytes = 256ULL * 1024ULL * 1024ULL; // Cap free pool at 256 MB

	size_t writeIdx = 0;
	for ( size_t i = 0; i < m_inFlightRetiredBuffers.size(); ++i )
	{
		RetiredBufferEntry &entry = m_inFlightRetiredBuffers[i];
		if ( entry.frameId <= completedId )
		{
			if ( m_nPooledBufferBytes + entry.sizeBytes <= kMaxPoolBytes )
			{
				m_freeBufferPool.emplace( entry.sizeBytes, entry.buffer );
				m_nPooledBufferBytes += entry.sizeBytes;
			}
			entry.buffer = nil;
		}
		else
		{
			if ( writeIdx != i )
				m_inFlightRetiredBuffers[writeIdx] = entry;
			++writeIdx;
		}
	}
	m_inFlightRetiredBuffers.resize( writeIdx );
}

//-----------------------------------------------------------------------------
// Command Buffer & Render Encoder Management
//-----------------------------------------------------------------------------
MetalCmdBufHandle CMetalContext::EnsureCommandBuffer()
{
	if ( !m_currentCmdBuf && m_commandQueue )
	{
		// D3D resources can be released as soon as their draws are encoded.
		m_currentCmdBuf = [m_commandQueue commandBuffer];
	}
	return m_currentCmdBuf;
}

void CMetalContext::EndRenderPass()
{
	if ( m_currentRenderEnc )
	{
		if ( m_bOcclusionCountingActive )
		{
			[m_currentRenderEnc setVisibilityResultMode:MTLVisibilityResultModeDisabled offset:0];
		}
		[m_currentRenderEnc endEncoding];
		m_currentRenderEnc = nil;
	}
	m_bPassHasDraws = false;
}

void CMetalContext::FlushCommandBuffer( bool bWaitUntilCompleted )
{
	EndRenderPass();
	if ( m_currentCmdBuf )
	{
		id<MTLCommandBuffer> cmd = m_currentCmdBuf;
		m_currentCmdBuf = nil;
		[cmd commit];
		if ( bWaitUntilCompleted )
		{
			double start = m_collectStats ? Plat_FloatTime() : 0;
			[cmd waitUntilCompleted];
			if ( m_collectStats )
			{
				++m_syncFlushes;
				m_flushWaitMs += ( Plat_FloatTime() - start ) * 1000;
			}
		}
	}
}

void CMetalContext::BeginScene()
{
	EnsureCommandBuffer();
}

void CMetalContext::EndScene()
{
}

bool CMetalContext::EnsureBlitResources()
{
	if ( m_blitNearestPSO && m_blitLinearPSO )
		return true;
	if ( !m_device )
		return false;

	NSError *err = nil;
	MTLCompileOptions *opts = [[MTLCompileOptions alloc] init];
	id<MTLLibrary> lib = [m_device newLibraryWithSource:kToMetalBlitMSL options:opts error:&err];
	if ( !lib )
	{
		Warning( "[ToMetal] Failed to compile internal blit shader: %s\n",
			err ? [[err localizedDescription] UTF8String] : "unknown" );
		return false;
	}

	id<MTLFunction> vs = [lib newFunctionWithName:@"tometal_blit_vs"];
	id<MTLFunction> ps = [lib newFunctionWithName:@"tometal_blit_ps"];

	MTLRenderPipelineDescriptor *rpd = [[MTLRenderPipelineDescriptor alloc] init];
	rpd.label = @"ToMetal_InternalBlitPSO";
	rpd.vertexFunction = vs;
	rpd.fragmentFunction = ps;
	rpd.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;

	m_blitLinearPSO = [m_device newRenderPipelineStateWithDescriptor:rpd error:&err];
	m_blitNearestPSO = m_blitLinearPSO;

	MTLSamplerDescriptor *sdNear = [[MTLSamplerDescriptor alloc] init];
	sdNear.minFilter = MTLSamplerMinMagFilterNearest;
	sdNear.magFilter = MTLSamplerMinMagFilterNearest;
	sdNear.sAddressMode = MTLSamplerAddressModeClampToEdge;
	sdNear.tAddressMode = MTLSamplerAddressModeClampToEdge;
	m_blitNearestSampler = [m_device newSamplerStateWithDescriptor:sdNear];

	MTLSamplerDescriptor *sdLin = [[MTLSamplerDescriptor alloc] init];
	sdLin.minFilter = MTLSamplerMinMagFilterLinear;
	sdLin.magFilter = MTLSamplerMinMagFilterLinear;
	sdLin.sAddressMode = MTLSamplerAddressModeClampToEdge;
	sdLin.tAddressMode = MTLSamplerAddressModeClampToEdge;
	m_blitLinearSampler = [m_device newSamplerStateWithDescriptor:sdLin];

	MTLDepthStencilDescriptor *dsd = [[MTLDepthStencilDescriptor alloc] init];
	dsd.depthCompareFunction = MTLCompareFunctionAlways;
	dsd.depthWriteEnabled = NO;
	m_disabledDSS = [m_device newDepthStencilStateWithDescriptor:dsd];

	return m_blitLinearPSO != nil;
}

void CMetalContext::BlitTextureWithQuad(
	MetalTextureObjHandle srcTex, uint32_t srcW, uint32_t srcH, const int32_t *pSrcRectLTRB,
	MetalTextureObjHandle dstTex, uint32_t dstW, uint32_t dstH, uint32_t dstSlice, uint32_t dstMip, const int32_t *pDstRectLTRB,
	bool bLinearFilter, bool bFlipY )
{
	if ( !srcTex || !dstTex || !EnsureBlitResources() )
		return;

	EndRenderPass();
	id<MTLCommandBuffer> cmd = EnsureCommandBuffer();
	if ( !cmd )
		return;

	// If destination texture isn't BGRA8Unorm, dynamically compile/cache a matching blit PSO.
	MTLPixelFormat dstFmt = dstTex.pixelFormat;
	id<MTLRenderPipelineState> pso = m_blitLinearPSO;
	if ( dstFmt != MTLPixelFormatBGRA8Unorm )
	{
		uint64_t blitKey = 0xB11700000000ULL | (uint64_t)dstFmt;
		auto it = m_psoCache.find( blitKey );
		if ( it != m_psoCache.end() )
		{
			pso = it->second;
		}
		else
		{
			NSError *err = nil;
			id<MTLLibrary> lib = [m_device newLibraryWithSource:kToMetalBlitMSL options:nil error:&err];
			if ( lib )
			{
				MTLRenderPipelineDescriptor *rpd = [[MTLRenderPipelineDescriptor alloc] init];
				rpd.vertexFunction = [lib newFunctionWithName:@"tometal_blit_vs"];
				rpd.fragmentFunction = [lib newFunctionWithName:@"tometal_blit_ps"];
				rpd.colorAttachments[0].pixelFormat = dstFmt;
				pso = [m_device newRenderPipelineStateWithDescriptor:rpd error:&err];
				if ( pso )
					m_psoCache[blitKey] = pso;
			}
		}
	}
	if ( !pso )
		return;

	const bool bFullDst = !pDstRectLTRB ||
		( pDstRectLTRB[0] == 0 && pDstRectLTRB[1] == 0 &&
		  (uint32_t)pDstRectLTRB[2] == dstW && (uint32_t)pDstRectLTRB[3] == dstH );

	MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
	pass.colorAttachments[0].texture = dstTex;
	pass.colorAttachments[0].slice = dstSlice;
	pass.colorAttachments[0].level = dstMip;
	pass.colorAttachments[0].loadAction = bFullDst ? MTLLoadActionDontCare : MTLLoadActionLoad;
	pass.colorAttachments[0].storeAction = MTLStoreActionStore;

	id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:pass];
	if ( !enc )
		return;

	[enc setRenderPipelineState:pso];
	if ( m_disabledDSS )
		[enc setDepthStencilState:m_disabledDSS];

	float sL = pSrcRectLTRB ? (float)pSrcRectLTRB[0] / (float)srcW : 0.0f;
	float sT = pSrcRectLTRB ? (float)pSrcRectLTRB[1] / (float)srcH : 0.0f;
	float sR = pSrcRectLTRB ? (float)pSrcRectLTRB[2] / (float)srcW : 1.0f;
	float sB = pSrcRectLTRB ? (float)pSrcRectLTRB[3] / (float)srcH : 1.0f;
	if ( bFlipY )
	{
		std::swap( sT, sB );
	}

	float dL = pDstRectLTRB ? ( (float)pDstRectLTRB[0] / (float)dstW ) * 2.0f - 1.0f : -1.0f;
	float dR = pDstRectLTRB ? ( (float)pDstRectLTRB[2] / (float)dstW ) * 2.0f - 1.0f :  1.0f;
	float dT = pDstRectLTRB ? 1.0f - ( (float)pDstRectLTRB[1] / (float)dstH ) * 2.0f :  1.0f;
	float dB = pDstRectLTRB ? 1.0f - ( (float)pDstRectLTRB[3] / (float)dstH ) * 2.0f : -1.0f;

	struct
	{
		float uvRect[4];
		float ndcRect[4];
	} u = {
		{ sL, sT, sR - sL, sB - sT },
		{ dL, dB, dR - dL, dT - dB }
	};

	[enc setViewport:(MTLViewport){ 0.0, 0.0, (double)dstW, (double)dstH, 0.0, 1.0 }];
	[enc setVertexBytes:&u length:sizeof( u ) atIndex:0];
	[enc setFragmentTexture:srcTex atIndex:0];
	[enc setFragmentSamplerState:( bLinearFilter ? m_blitLinearSampler : m_blitNearestSampler ) atIndex:0];
	[enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
	[enc endEncoding];
}

//-----------------------------------------------------------------------------
// Back buffer access implemented in metal_texture.mm
//-----------------------------------------------------------------------------
MetalTextureObjHandle ToMetal_UnwrapBackBufferTexture( CMetalTexture *pTex, uint32_t *pWidthOut, uint32_t *pHeightOut );

void CMetalContext::Present( CMetalTexture *pBackBufferTex )
{
	@autoreleasepool
	{
		CFastTimer tm;
		tm.Start();

		EndRenderPass();

		// Sync VSync mode dynamically if changed
		if ( !m_displayPresenter && m_metalLayer && [m_metalLayer respondsToSelector:@selector(setDisplaySyncEnabled:)] )
		{
			BOOL wantSync = m_presentCfg.bVsync ? YES : NO;
			if ( m_metalLayer.displaySyncEnabled != wantSync )
			{
				m_metalLayer.displaySyncEnabled = wantSync;
			}
		}

		if ( m_collectStats && !m_presentStats->start )
			m_presentStats->start = Plat_FloatTime();

		// In blocking mode, submit the scene before waiting for a drawable.
		// In async mode, keep the scene and optional final blit in one command
		// buffer. Even a frame without a drawable must reach the GPU and signal
		// its frame slot before we reuse the ring buffer.
		id<MTLCommandBuffer> scene = m_currentCmdBuf;
		if ( !m_displayPresenter && !m_drawablePrefetch && scene )
		{
			m_currentCmdBuf = nil;
			[scene addCompletedHandler:^( id<MTLCommandBuffer> _Nonnull completed ) {
				if ( completed.error )
					Warning( "[ToMetal] Scene rendering failed: %s\n", completed.error.localizedDescription.UTF8String );
				if ( m_collectStats && completed.GPUEndTime > completed.GPUStartTime )
					m_gpuMicros.fetch_add( (uint64_t)( ( completed.GPUEndTime - completed.GPUStartTime ) * 1e6 ), std::memory_order_relaxed );
			}];
			[scene commit];
		}
		double start = m_collectStats ? Plat_FloatTime() : 0;
		id<CAMetalDrawable> drawable = nil;
		if ( !m_displayPresenter )
			drawable = m_drawablePrefetch ? m_drawablePrefetch->TryTake() : [m_metalLayer nextDrawable];
		if ( m_collectStats )
			m_drawableWaitMs += ( Plat_FloatTime() - start ) * 1000;
		id<MTLCommandBuffer> cmd = EnsureCommandBuffer();

		// Hand off an immutable snapshot. Never pass the D3D back buffer
		// to the display queue, since the next scene can overwrite it.
		id<MTLTexture> dstTex = ( m_displayPresenter && cmd )
			? m_displayPresenter->AcquireTarget( cmd, m_nCurrentFrameId ) : drawable.texture;
		if ( dstTex && cmd )
		{
			uint32_t srcW = 0, srcH = 0;
			id<MTLTexture> srcTex = ToMetal_UnwrapBackBufferTexture( pBackBufferTex, &srcW, &srcH );
			const uint32_t dstW = (uint32_t)dstTex.width;
			const uint32_t dstH = (uint32_t)dstTex.height;

			if ( srcTex && srcW > 0 && srcH > 0 )
			{
				if ( srcW == dstW && srcH == dstH && srcTex.pixelFormat == dstTex.pixelFormat && srcTex.sampleCount == 1 )
				{
					id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
					[blit copyFromTexture:srcTex
							  sourceSlice:0
							  sourceLevel:0
							 sourceOrigin:MTLOriginMake( 0, 0, 0 )
							   sourceSize:MTLSizeMake( srcW, srcH, 1 )
								toTexture:dstTex
						 destinationSlice:0
						 destinationLevel:0
						destinationOrigin:MTLOriginMake( 0, 0, 0 )];
					[blit endEncoding];
				}
				else
				{
					BlitTextureWithQuad( srcTex, srcW, srcH, nullptr, dstTex, dstW, dstH, 0, 0, nullptr, true, false );
				}
			}
			else
			{
				MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
				rpd.colorAttachments[0].texture = dstTex;
				rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
				rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
				rpd.colorAttachments[0].clearColor = MTLClearColorMake( 0.0, 0.0, 0.0, 1.0 );
				id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rpd];
				[enc endEncoding];
			}

			if ( drawable )
			{
				MetalPresentStats::Track( m_presentStats, drawable, m_nCurrentFrameId );
				[cmd presentDrawable:drawable];
			}
		}

		dispatch_semaphore_t sem = (__bridge dispatch_semaphore_t)m_frameSemaphore;
		if ( cmd )
		{
			const uint64_t finishedFrameId = m_nCurrentFrameId;
			if ( m_collectStats && m_presentStats->trace )
				fprintf( stderr, "[MetalTrace] render %llu %.9f\n",
					(unsigned long long)finishedFrameId, CACurrentMediaTime() );
			[cmd addCompletedHandler:^( id<MTLCommandBuffer> _Nonnull completed ) {
				if ( completed.error )
					Warning( "[ToMetal] GPU submission failed: %s\n", completed.error.localizedDescription.UTF8String );
				if ( m_collectStats && completed.GPUEndTime > completed.GPUStartTime )
					m_gpuMicros.fetch_add( (uint64_t)( ( completed.GPUEndTime - completed.GPUStartTime ) * 1e6 ), std::memory_order_relaxed );
				uint64_t prev = m_nCompletedFrameId.load( std::memory_order_relaxed );
				while ( finishedFrameId > prev &&
						!m_nCompletedFrameId.compare_exchange_weak(
							prev, finishedFrameId,
							std::memory_order_release, std::memory_order_relaxed ) )
				{
				}
				if ( sem )
				{
					dispatch_semaphore_signal( sem );
				}
			}];

			m_currentCmdBuf = nil;
			[cmd commit];
		}
		else if ( sem )
		{
			dispatch_semaphore_signal( sem );
		}

		// Advance frame counter & wait for next triple-buffered frame slot.
		m_nCurrentFrameId++;
		ApplyUberMode( this );
		m_nFrameSlot = ( m_nFrameSlot + 1 ) % kFramesInFlight;
		if ( m_collectStats )
			start = Plat_FloatTime();
		if ( sem )
			dispatch_semaphore_wait( sem, DISPATCH_TIME_FOREVER );
		if ( m_collectStats )
		{
			m_frameSlotWaitMs += ( Plat_FloatTime() - start ) * 1000;
			if ( ++m_statsFrames == 300 )
			{
				auto &stats = *m_presentStats;
				const double now = Plat_FloatTime();
				fprintf( stderr, "[ToMetal] 300 frames, ms/frame: drawable=%.3f slot=%.3f sync=%.3f (%u flushes) gpu_scene_and_present=%.3f"
					" elapsed=%.4f submitted=%u shown=%u replaced=%u\n",
					m_drawableWaitMs / m_statsFrames, m_frameSlotWaitMs / m_statsFrames,
					m_flushWaitMs / m_statsFrames, m_syncFlushes, m_gpuMicros.exchange( 0 ) / ( 1000.0 * m_statsFrames ),
					now - stats.start, stats.submitted.exchange( 0 ), stats.shown.exchange( 0 ), stats.replaced.exchange( 0 ) );
				stats.start = now;
				m_drawableWaitMs = m_frameSlotWaitMs = m_flushWaitMs = 0;
				m_syncFlushes = m_statsFrames = 0;
			}
		}

		ReclaimRetiredBuffers();
		m_ringBuffer.BeginFrameSlot( m_nFrameSlot );

		m_flLastPresentMs = tm.GetDurationInProgress().GetMillisecondsF();
	}
}

//-----------------------------------------------------------------------------
// Render Targets, Viewport, Scissor, Clip Planes
//-----------------------------------------------------------------------------
void CMetalContext::SetColorTarget( uint32_t index, CMetalTexture *pTex, uint32_t face, uint32_t mip )
{
	if ( index >= kMaxRenderTargets )
		return;

	MetalSurfaceAttachment next = { pTex, face, mip };
	if ( m_colorTargets[index] != next )
	{
		m_colorTargets[index] = next;
		m_bTargetsDirty = true;
		m_bPSOStateDirty = true;

		// D3D9 implicitly resets viewport & scissor to RT0 dimensions when RT0 changes!
		if ( index == 0 && pTex )
		{
			uint32_t rtW = 0, rtH = 0;
			ToMetal_UnwrapBackBufferTexture( pTex, &rtW, &rtH );
			if ( rtW > 0 && rtH > 0 )
			{
				uint32_t mipW = std::max( 1u, rtW >> mip );
				uint32_t mipH = std::max( 1u, rtH >> mip );
				m_viewport = { 0, 0, mipW, mipH, 0.0f, 1.0f };
				m_scissor = { 0, 0, (int32_t)mipW, (int32_t)mipH };
				m_bViewportDirty = true;
				m_bScissorDirty = true;
			}
		}
	}
}

void CMetalContext::SetDepthTarget( CMetalTexture *pTex, uint32_t face, uint32_t mip )
{
	MetalSurfaceAttachment next = { pTex, face, mip };
	if ( m_depthTarget != next )
	{
		m_depthTarget = next;
		m_bTargetsDirty = true;
		m_bPSOStateDirty = true;
	}
}

void CMetalContext::ScrubTextureReferences( CMetalTexture *pTex )
{
	if ( !pTex )
		return;

	bool bBoundAsAttachment = false;
	for ( uint32_t i = 0; i < kMaxRenderTargets; ++i )
	{
		if ( m_colorTargets[i].pTex == pTex )
		{
			m_colorTargets[i] = { nullptr, 0, 0 };
			bBoundAsAttachment = true;
		}
		if ( m_encodedColorTargets[i].pTex == pTex )
		{
			bBoundAsAttachment = true;
		}
	}
	if ( m_depthTarget.pTex == pTex )
	{
		m_depthTarget = { nullptr, 0, 0 };
		bBoundAsAttachment = true;
	}
	if ( m_encodedDepthTarget.pTex == pTex )
	{
		bBoundAsAttachment = true;
	}

	if ( bBoundAsAttachment )
	{
		EndRenderPass();
		for ( uint32_t i = 0; i < kMaxRenderTargets; ++i )
		{
			if ( m_encodedColorTargets[i].pTex == pTex )
				m_encodedColorTargets[i] = { nullptr, 0, 0 };
		}
		if ( m_encodedDepthTarget.pTex == pTex )
			m_encodedDepthTarget = { nullptr, 0, 0 };
		m_bTargetsDirty = true;
	}

	for ( uint32_t s = 0; s < kMaxSamplers; ++s )
	{
		if ( m_boundTextures[s] == pTex )
		{
			m_boundTextures[s] = nullptr;
			m_nDirtyTextureMask |= ( 1u << s );
		}
	}
}

void CMetalContext::SetViewport( const MetalViewportState &vp )
{
	m_viewport = vp;
	m_bViewportDirty = true;
	m_bVSExtraDirty = true;
}

void CMetalContext::SetScissorRect( int32_t left, int32_t top, int32_t right, int32_t bottom )
{
	m_scissor = { left, top, right, bottom };
	m_bScissorDirty = true;
}

void CMetalContext::SetClipPlane( uint32_t index, const float *pPlane4 )
{
	if ( index >= 2 || !pPlane4 )
		return;
	memcpy( m_vsExtra.clipPlanes[index], pPlane4, 4 * sizeof( float ) );
	m_bVSExtraDirty = true;
}

//-----------------------------------------------------------------------------
// Render States & Sampler States
//-----------------------------------------------------------------------------
void CMetalContext::SetRenderState( uint32_t d3dState, uint32_t value )
{
	switch ( d3dState )
	{
		case D3DRS_ZENABLE:
			if ( m_bZEnable != ( value != 0 ) )
			{
				m_bZEnable = ( value != 0 );
				m_bDepthStencilDirty = true;
			}
			break;
		case D3DRS_ZWRITEENABLE:
			if ( m_bZWriteEnable != ( value != 0 ) )
			{
				m_bZWriteEnable = ( value != 0 );
				m_bDepthStencilDirty = true;
			}
			break;
		case D3DRS_ZFUNC:
			if ( m_nZFunc != value )
			{
				m_nZFunc = value;
				m_bDepthStencilDirty = true;
			}
			break;
		case D3DRS_COLORWRITEENABLE:
			if ( m_colorWriteMask[0] != (uint8_t)( value & 0x0F ) )
			{
				m_colorWriteMask[0] = (uint8_t)( value & 0x0F );
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_COLORWRITEENABLE1:
			if ( m_colorWriteMask[1] != (uint8_t)( value & 0x0F ) )
			{
				m_colorWriteMask[1] = (uint8_t)( value & 0x0F );
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_COLORWRITEENABLE2:
			if ( m_colorWriteMask[2] != (uint8_t)( value & 0x0F ) )
			{
				m_colorWriteMask[2] = (uint8_t)( value & 0x0F );
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_COLORWRITEENABLE3:
			if ( m_colorWriteMask[3] != (uint8_t)( value & 0x0F ) )
			{
				m_colorWriteMask[3] = (uint8_t)( value & 0x0F );
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_CULLMODE:
			if ( m_nCullMode != value )
			{
				m_nCullMode = value;
				m_bRasterStateDirty = true;
			}
			break;
		case D3DRS_FILLMODE:
			if ( m_nFillMode != value )
			{
				m_nFillMode = value;
				m_bRasterStateDirty = true;
			}
			break;
		case D3DRS_ALPHABLENDENABLE:
			if ( m_bAlphaBlendEnable != ( value != 0 ) )
			{
				m_bAlphaBlendEnable = ( value != 0 );
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_BLENDOP:
			if ( m_nBlendOp != value )
			{
				m_nBlendOp = value;
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_SRCBLEND:
			if ( m_nSrcBlend != value )
			{
				m_nSrcBlend = value;
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_DESTBLEND:
			if ( m_nDstBlend != value )
			{
				m_nDstBlend = value;
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_SEPARATEALPHABLENDENABLE:
			if ( m_bSeparateAlphaBlendEnable != ( value != 0 ) )
			{
				m_bSeparateAlphaBlendEnable = ( value != 0 );
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_BLENDOPALPHA:
			if ( m_nBlendOpAlpha != value )
			{
				m_nBlendOpAlpha = value;
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_SRCBLENDALPHA:
			if ( m_nSrcBlendAlpha != value )
			{
				m_nSrcBlendAlpha = value;
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_DESTBLENDALPHA:
			if ( m_nDstBlendAlpha != value )
			{
				m_nDstBlendAlpha = value;
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_SRGBWRITEENABLE:
			if ( m_bSRGBWriteEnable != ( value != 0 ) )
			{
				m_bSRGBWriteEnable = ( value != 0 );
				m_bTargetsDirty = true; // sRGB is an attachment view, fixed for a pass.
				m_bPSOStateDirty = true;
				m_bPSExtraDirty = true;
			}
			break;
		case D3DRS_ALPHATESTENABLE:
			if ( m_bAlphaTestEnable != ( value != 0 ) )
			{
				m_bAlphaTestEnable = ( value != 0 );
				m_psExtra.alphaTestEnable = m_bAlphaTestEnable ? 1 : 0;
				if ( !m_bUberShaders )
					m_bPSOStateDirty = true;
				m_bPSExtraDirty = true;
			}
			break;
		case D3DRS_ALPHAREF:
			if ( m_nAlphaRef != value )
			{
				m_nAlphaRef = value;
				m_psExtra.alphaTestRef = (float)( value & 0xFF ) / 255.0f;
				m_bPSExtraDirty = true;
			}
			break;
		case D3DRS_ALPHAFUNC:
			if ( m_nAlphaFunc != value )
			{
				m_nAlphaFunc = value;
				m_psExtra.alphaTestFunc = (int32_t)value;
				if ( !m_bUberShaders )
					m_bPSOStateDirty = true;
				m_bPSExtraDirty = true;
			}
			break;
		case D3DRS_STENCILENABLE:
			if ( m_bStencilEnable != ( value != 0 ) )
			{
				m_bStencilEnable = ( value != 0 );
				m_bDepthStencilDirty = true;
			}
			break;
		case D3DRS_STENCILFAIL:
			if ( m_nStencilFail != value ) { m_nStencilFail = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_STENCILZFAIL:
			if ( m_nStencilZFail != value ) { m_nStencilZFail = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_STENCILPASS:
			if ( m_nStencilPass != value ) { m_nStencilPass = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_STENCILFUNC:
			if ( m_nStencilFunc != value ) { m_nStencilFunc = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_STENCILREF:
			if ( m_nStencilRef != value ) { m_nStencilRef = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_STENCILMASK:
			if ( m_nStencilMask != value ) { m_nStencilMask = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_STENCILWRITEMASK:
			if ( m_nStencilWriteMask != value ) { m_nStencilWriteMask = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_TWOSIDEDSTENCILMODE:
			if ( m_bTwoSidedStencil != ( value != 0 ) ) { m_bTwoSidedStencil = ( value != 0 ); m_bDepthStencilDirty = true; }
			break;
		case D3DRS_CCW_STENCILFAIL:
			if ( m_nCCWStencilFail != value ) { m_nCCWStencilFail = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_CCW_STENCILZFAIL:
			if ( m_nCCWStencilZFail != value ) { m_nCCWStencilZFail = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_CCW_STENCILPASS:
			if ( m_nCCWStencilPass != value ) { m_nCCWStencilPass = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_CCW_STENCILFUNC:
			if ( m_nCCWStencilFunc != value ) { m_nCCWStencilFunc = value; m_bDepthStencilDirty = true; }
			break;
		case D3DRS_SCISSORTESTENABLE:
			if ( m_bScissorTestEnable != ( value != 0 ) )
			{
				m_bScissorTestEnable = ( value != 0 );
				m_bScissorDirty = true;
			}
			break;
		case D3DRS_DEPTHBIAS:
		{
			float fval = 0.0f;
			memcpy( &fval, &value, sizeof( float ) );
			if ( m_flDepthBias != fval )
			{
				m_flDepthBias = fval;
				m_bRasterStateDirty = true;
			}
			break;
		}
		case D3DRS_SLOPESCALEDEPTHBIAS:
		{
			float fval = 0.0f;
			memcpy( &fval, &value, sizeof( float ) );
			if ( m_flSlopeScaleDepthBias != fval )
			{
				m_flSlopeScaleDepthBias = fval;
				m_bRasterStateDirty = true;
			}
			break;
		}
		case D3DRS_ADAPTIVETESS_Y:
			if ( m_bAlphaToCoverage != ( value != 0 ) )
			{
				m_bAlphaToCoverage = ( value != 0 );
				m_bPSOStateDirty = true;
			}
			break;
		case D3DRS_CLIPPLANEENABLE:
			if ( m_nClipPlaneEnableMask != ( value & 0x3 ) )
			{
				m_nClipPlaneEnableMask = ( value & 0x3 );
				m_vsExtra.clipPlaneMask = m_nClipPlaneEnableMask;
				m_bVSExtraDirty = true;
			}
			break;
		default:
			break;
	}
}

void CMetalContext::SetSamplerState( uint32_t stage, uint32_t d3dSampType, uint32_t value )
{
	if ( stage >= kMaxSamplers )
		return;

	MetalSamplerDescState &s = m_samplers[stage];
	switch ( d3dSampType )
	{
		case D3DSAMP_ADDRESSU:      if ( s.addressU != value ) { s.addressU = value; m_nDirtySamplerMask |= ( 1u << stage ); } break;
		case D3DSAMP_ADDRESSV:      if ( s.addressV != value ) { s.addressV = value; m_nDirtySamplerMask |= ( 1u << stage ); } break;
		case D3DSAMP_ADDRESSW:      if ( s.addressW != value ) { s.addressW = value; m_nDirtySamplerMask |= ( 1u << stage ); } break;
		case D3DSAMP_BORDERCOLOR:   if ( s.borderColor != value ) { s.borderColor = value; m_nDirtySamplerMask |= ( 1u << stage ); } break;
		case D3DSAMP_MAGFILTER:     if ( s.magFilter != value ) { s.magFilter = value; m_nDirtySamplerMask |= ( 1u << stage ); } break;
		case D3DSAMP_MINFILTER:     if ( s.minFilter != value ) { s.minFilter = value; m_nDirtySamplerMask |= ( 1u << stage ); } break;
		case D3DSAMP_MIPFILTER:     if ( s.mipFilter != value ) { s.mipFilter = value; m_nDirtySamplerMask |= ( 1u << stage ); } break;
		case D3DSAMP_MIPMAPLODBIAS:
		{
			float fval = 0.0f;
			memcpy( &fval, &value, sizeof( float ) );
			if ( s.mipMapLodBias != fval ) { s.mipMapLodBias = fval; m_nDirtySamplerMask |= ( 1u << stage ); }
			break;
		}
		case D3DSAMP_MAXMIPLEVEL:   if ( s.maxMipLevel != value ) { s.maxMipLevel = value; m_nDirtySamplerMask |= ( 1u << stage ); } break;
		case D3DSAMP_MAXANISOTROPY: if ( s.maxAnisotropy != value ) { s.maxAnisotropy = value; m_nDirtySamplerMask |= ( 1u << stage ); } break;
		case D3DSAMP_SRGBTEXTURE:
			if ( s.srgbTexture != ( value != 0 ? 1u : 0u ) )
			{
				s.srgbTexture = ( value != 0 ? 1u : 0u );
				m_nDirtyTextureMask |= ( 1u << stage ); // Switches between linear & sRGB MTLTextureView!
			}
			break;
		case D3DSAMP_SHADOWFILTER:
			if ( s.shadowFilter != value )
			{
				s.shadowFilter = value;
				m_nDirtySamplerMask |= ( 1u << stage );
			}
			break;
		default:
			break;
	}
}

void CMetalContext::SetSamplerStates( uint32_t stage, uint32_t addrU, uint32_t addrV, uint32_t addrW, uint32_t minF, uint32_t magF, uint32_t mipF )
{
	if ( stage >= kMaxSamplers )
		return;
	MetalSamplerDescState &s = m_samplers[stage];
	if ( s.addressU != addrU || s.addressV != addrV || s.addressW != addrW ||
		 s.minFilter != minF || s.magFilter != magF || s.mipFilter != mipF )
	{
		s.addressU = addrU;
		s.addressV = addrV;
		s.addressW = addrW;
		s.minFilter = minF;
		s.magFilter = magF;
		s.mipFilter = mipF;
		m_nDirtySamplerMask |= ( 1u << stage );
	}
}

void CMetalContext::SetTexture( uint32_t stage, CMetalTexture *pTex )
{
	if ( stage >= kMaxSamplers )
		return;
	if ( m_boundTextures[stage] != pTex )
	{
		m_boundTextures[stage] = pTex;
		m_nDirtyTextureMask |= ( 1u << stage );
	}
}

//-----------------------------------------------------------------------------
// Shaders, Constants, Vertex Streams, Index Buffers
//-----------------------------------------------------------------------------
void CMetalContext::SetVertexShader( CMetalShader *pVS )
{
	if ( m_pCurVS != pVS )
	{
		m_pCurVS = pVS;
		m_nDirtyTextureMask = m_nDirtySamplerMask = 0xffff;
		m_bPSOStateDirty = true;
		m_bVSFloatDirty = true;
		m_bVSExtraDirty = true;
	}
}

void CMetalContext::SetPixelShader( CMetalShader *pPS )
{
	if ( m_pCurPS != pPS )
	{
		m_pCurPS = pPS;
		m_bPSOStateDirty = true;
		m_bPSFloatDirty = true;
		m_bPSExtraDirty = true;
		m_nDirtyTextureMask = 0xFFFF;
		m_nDirtySamplerMask = 0xFFFF;
	}
}

void CMetalContext::ScrubShaderReference( CMetalShader *pShader )
{
	if ( !pShader )
		return;
	if ( m_pCurVS == pShader )
	{
		m_pCurVS = nullptr;
		m_bPSOStateDirty = true;
	}
	if ( m_pCurPS == pShader )
	{
		m_pCurPS = nullptr;
		m_bPSOStateDirty = true;
	}
}

void CMetalContext::SetVertexShaderConstantF( uint32_t startReg, const float *pData, uint32_t vec4Count )
{
	if ( !pData || vec4Count == 0 || startReg >= kMaxVSFloatConsts )
		return;
	uint32_t count = std::min( vec4Count, kMaxVSFloatConsts - startReg );
	memcpy( &m_vsConstantsF[startReg][0], pData, count * 4 * sizeof( float ) );
	m_bVSFloatDirty = true;
}

void CMetalContext::SetVertexShaderConstantB( uint32_t startReg, const int32_t *pData, uint32_t boolCount )
{
	if ( !pData || boolCount == 0 || startReg >= 16 )
		return;
	uint32_t count = std::min( boolCount, 16u - startReg );
	for ( uint32_t i = 0; i < count; ++i )
	{
		m_vsExtra.vb[startReg + i] = pData[i] ? 1 : 0;
	}
	m_bVSExtraDirty = true;
}

void CMetalContext::SetVertexShaderConstantI( uint32_t startReg, const int32_t *pData, uint32_t vec4iCount )
{
	if ( !pData || vec4iCount == 0 || startReg >= 16 )
		return;
	uint32_t count = std::min( vec4iCount, 16u - startReg );
	memcpy( &m_vsExtra.vi[startReg][0], pData, count * 4 * sizeof( int32_t ) );
	m_bVSExtraDirty = true;
}

void CMetalContext::SetPixelShaderConstantF( uint32_t startReg, const float *pData, uint32_t vec4Count )
{
	if ( !pData || vec4Count == 0 || startReg >= kMaxPSFloatConsts )
		return;
	uint32_t count = std::min( vec4Count, kMaxPSFloatConsts - startReg );
	memcpy( &m_psConstantsF[startReg][0], pData, count * 4 * sizeof( float ) );
	m_bPSFloatDirty = true;
}

void CMetalContext::SetPixelShaderConstantB( uint32_t startReg, const int32_t *pData, uint32_t boolCount )
{
	if ( !pData || boolCount == 0 || startReg >= 16 )
		return;
	uint32_t count = std::min( boolCount, 16u - startReg );
	for ( uint32_t i = 0; i < count; ++i )
	{
		m_psExtra.pb[startReg + i] = pData[i] ? 1 : 0;
	}
	m_bPSExtraDirty = true;
}

void CMetalContext::SetPixelShaderConstantI( uint32_t startReg, const int32_t *pData, uint32_t vec4iCount )
{
	if ( !pData || vec4iCount == 0 || startReg >= 16 )
		return;
	uint32_t count = std::min( vec4iCount, 16u - startReg );
	memcpy( &m_psExtra.pi[startReg][0], pData, count * 4 * sizeof( int32_t ) );
	m_bPSExtraDirty = true;
}

void CMetalContext::SetVertexDeclaration( IDirect3DVertexDeclaration9 *pDecl )
{
	if ( m_pCurVertexDecl != pDecl )
	{
		m_pCurVertexDecl = pDecl;
		m_bPSOStateDirty = true;
		m_bVertexBuffersDirty = true;
	}
}

void CMetalContext::ScrubVertexDeclaration( IDirect3DVertexDeclaration9 *pDecl )
{
	if ( m_pCurVertexDecl == pDecl )
	{
		m_pCurVertexDecl = nullptr;
		m_bPSOStateDirty = true;
	}
}

void CMetalContext::SetStreamSource( uint32_t streamIndex, CMetalBuffer *pBuf, uint32_t offsetBytes, uint32_t strideBytes )
{
	if ( streamIndex >= kMaxStreams )
		return;
	MetalStreamBinding &s = m_streams[streamIndex];
	if ( s.pBuffer != pBuf || s.offsetBytes != offsetBytes || s.strideBytes != strideBytes )
	{
		if ( s.strideBytes != strideBytes )
		{
			m_bPSOStateDirty = true;
		}
		s.pBuffer = pBuf;
		s.offsetBytes = offsetBytes;
		s.strideBytes = strideBytes;
		m_bVertexBuffersDirty = true;
	}
}

void CMetalContext::ScrubBufferReference( CMetalBuffer *pBuf )
{
	if ( !pBuf )
		return;
	for ( uint32_t i = 0; i < kMaxStreams; ++i )
	{
		if ( m_streams[i].pBuffer == pBuf )
		{
			m_streams[i] = { nullptr, 0, 0 };
			m_bPSOStateDirty = true;
			m_bVertexBuffersDirty = true;
		}
	}
	if ( m_pCurIndexBuffer == pBuf )
	{
		m_pCurIndexBuffer = nullptr;
	}
}

void CMetalContext::SetIndices( CMetalBuffer *pIndexBuf, bool bIndex32 )
{
	m_pCurIndexBuffer = pIndexBuf;
	m_bCurIndex32 = bIndex32;
}

//-----------------------------------------------------------------------------
// Occlusion & Event Queries
//-----------------------------------------------------------------------------
uint32_t CMetalContext::AllocateOcclusionSlot( uint64_t **ppResultPtrOut )
{
	constexpr uint32_t kOcclusionSlots = 4096;
	uint32_t slot = ( m_nNextOcclusionSlot++ ) % kOcclusionSlots;
	if ( m_pOcclusionResults )
	{
		m_pOcclusionResults[slot] = 0;
		if ( ppResultPtrOut )
			*ppResultPtrOut = &m_pOcclusionResults[slot];
	}
	else if ( ppResultPtrOut )
	{
		*ppResultPtrOut = nullptr;
	}
	return slot * sizeof( uint64_t );
}

void CMetalContext::BeginOcclusionQuery( uint32_t slotOffsetBytes )
{
	m_bOcclusionCountingActive = true;
	m_nActiveOcclusionOffset = slotOffsetBytes;
	if ( m_currentRenderEnc && m_occlusionBuffer )
	{
		[m_currentRenderEnc setVisibilityResultMode:MTLVisibilityResultModeCounting offset:slotOffsetBytes];
	}
}

void CMetalContext::EndOcclusionQuery()
{
	if ( m_bOcclusionCountingActive )
	{
		m_bOcclusionCountingActive = false;
		if ( m_currentRenderEnc )
		{
			[m_currentRenderEnc setVisibilityResultMode:MTLVisibilityResultModeDisabled offset:0];
		}
	}
}
