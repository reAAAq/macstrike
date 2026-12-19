// RmlUi on the active Metal render pass. Geometry is copied into this frame's
// ring because RmlUi may free or reuse the client arrays as soon as we return.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>

#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "tometal/tometal.h"
#include "tier1/callqueue.h"
#include "metal_context.h"
#include "metal_texture.h"

namespace
{
// RmlUi owns the document, glyph atlas and texture dictionary on the main
// thread. A queued draw holds a strong ARC reference to the Metal texture,
// independent of the lifetime of its RmlUi handle.
constexpr size_t vertexStride = 20; // Checked against Rml::Vertex in RocketRender.
struct UIState
{
	bool scissored = false;
	int x = 0, y = 0, w = 0, h = 0;
	bool transformed = false;
	float transform[16] = {};
};

struct UIDraw
{
	UIState state;
	size_t vertexOffset, indexOffset;
	int vertexCount, indexCount;
	id<MTLTexture> texture;
	float x, y;
};

struct UIFrame
{
	int width = 0, height = 0;
	UIState state;
	std::vector<uint8_t> vertices;
	std::vector<int> indices;
	std::vector<UIDraw> draws;
};
thread_local UIFrame *capture = nullptr;

void ReplayUI( const std::shared_ptr<UIFrame> &frame )
{
	auto *ctx = g_pMetalContext;
	if ( !ctx )
		return;
	ctx->BeginUIFrame( frame->width, frame->height );
	for ( const auto &draw : frame->draws )
	{
		const auto &state = draw.state;
		ctx->EnableUIScissor( state.scissored );
		if ( state.scissored )
			ctx->SetUIScissor( state.x, state.y, state.w, state.h );
		ctx->SetUITransform( state.transformed ? state.transform : nullptr );
		ctx->EncodeUIGeometry( frame->vertices.data() + draw.vertexOffset, draw.vertexCount,
			frame->indices.data() + draw.indexOffset, draw.indexCount, draw.texture, draw.x, draw.y );
	}
	ctx->EndUIFrame();
}

struct UIUniforms
{
	float transform[16];
	float translation[2];
	float scale[2];
};

NSString *const uiSource = @R"MSL(
#include <metal_stdlib>
using namespace metal;
struct Vertex { packed_float2 pos; uchar4 color; packed_float2 uv; };
struct Uniforms { float4x4 transform; float2 translation; float2 scale; };
struct Varyings { float4 position [[position]]; float4 color; float2 uv; };

vertex Varyings ui_vs(uint vid [[vertex_id]], const device Vertex *vertices [[buffer(0)]],
                      constant Uniforms &u [[buffer(1)]])
{
	Vertex v = vertices[vid];
	float4 p = u.transform * float4(float2(v.pos) + u.translation, 0.0, 1.0);
	Varyings out;
	out.position = float4(p.xy * u.scale + float2(-p.w, p.w), 0.0, p.w);
	out.color = float4(v.color) / 255.0;
	out.uv = float2(v.uv);
	return out;
}
fragment float4 ui_ps(Varyings in [[stage_in]], texture2d<float> tex [[texture(0)]])
{
	constexpr sampler s(filter::linear, address::clamp_to_edge);
	return in.color * tex.sample(s, in.uv);
}
)MSL";

id<MTLTexture> UploadUITexture( id<MTLDevice> device, const uint8_t *pixels, uint32_t w, uint32_t h )
{
	if ( !pixels || !w || !h )
		return nil;
	MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
		width:w height:h mipmapped:NO];
	desc.storageMode = MTLStorageModeShared;
	desc.usage = MTLTextureUsageShaderRead;
	id<MTLTexture> tex = [device newTextureWithDescriptor:desc];
	[tex replaceRegion:MTLRegionMake2D( 0, 0, w, h ) mipmapLevel:0 withBytes:pixels bytesPerRow:w * 4];
	return tex;
}
}

void ToMetal_QueueUI( ICallQueue *queue, void (*render)() )
{
	Assert( !capture );
	auto frame = std::make_shared<UIFrame>();
	capture = frame.get();
	render();
	capture = nullptr;
	if ( !frame->draws.empty() )
		queue->QueueCall( ReplayUI, frame );
}

uintptr_t CMetalContext::CreateUITexture( const uint8_t *pixels, uint32_t w, uint32_t h )
{
	id<MTLTexture> tex = UploadUITexture( m_device, pixels, w, h );
	if ( !tex )
		return 0;
	const uintptr_t handle = m_nextUITexture++;
	m_uiTextures.emplace( handle, tex );
	return handle;
}

void CMetalContext::ReleaseUITexture( uintptr_t hTexture )
{
	m_uiTextures.erase( hTexture );
}

MetalPSOHandle CMetalContext::GetUIPipeline()
{
	CMetalTexture *rt = m_encodedColorTargets[0].pTex;
	if ( !rt )
		return nil;
	const uint32_t samples = std::max( rt->GetSampleCount(), 1u );
	CMetalTexture *ds = m_encodedDepthTarget.pTex;
	const uint32_t depth = ds ? ds->GetMTLPixelFormat( false ) : 0;
	uint64_t key = (uint64_t)samples << 56 | (uint64_t)depth << 44;
	uint32_t formats[kMaxRenderTargets] = {};
	for ( uint32_t i = 0; i < kMaxRenderTargets; ++i )
	{
		CMetalTexture *tex = m_encodedColorTargets[i].pTex;
		if ( tex )
			formats[i] = tex->GetMTLPixelFormat( m_bEncodedSRGBWrite && tex->HasSRGBView() );
		key |= (uint64_t)formats[i] << ( i * 11 );
	}
	auto cached = m_uiPipelines.find( key );
	if ( cached != m_uiPipelines.end() )
		return cached->second;

	NSError *error = nil;
	id<MTLLibrary> lib = [m_device newLibraryWithSource:uiSource options:nil error:&error];
	if ( !lib )
	{
		Warning( "[ToMetal] UI shader compilation failed: %s\n", error.localizedDescription.UTF8String );
		return nil;
	}
	MTLRenderPipelineDescriptor *desc = [[MTLRenderPipelineDescriptor alloc] init];
	desc.vertexFunction = [lib newFunctionWithName:@"ui_vs"];
	desc.fragmentFunction = [lib newFunctionWithName:@"ui_ps"];
	desc.rasterSampleCount = samples;
	desc.depthAttachmentPixelFormat = (MTLPixelFormat)depth;
	if ( ds && ds->IsStencil() )
		desc.stencilAttachmentPixelFormat = (MTLPixelFormat)depth;
	for ( uint32_t i = 0; i < kMaxRenderTargets; ++i )
	{
		desc.colorAttachments[i].pixelFormat = (MTLPixelFormat)formats[i];
		desc.colorAttachments[i].writeMask = MTLColorWriteMaskNone;
	}
	auto color = desc.colorAttachments[0];
	color.writeMask = MTLColorWriteMaskRed | MTLColorWriteMaskGreen | MTLColorWriteMaskBlue;
	color.blendingEnabled = YES;
	color.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
	color.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
	id<MTLRenderPipelineState> pso = [m_device newRenderPipelineStateWithDescriptor:desc error:&error];
	if ( !pso )
	{
		Warning( "[ToMetal] UI pipeline creation failed: %s\n", error.localizedDescription.UTF8String );
		return nil;
	}
	if ( !m_disabledDSS )
		m_disabledDSS = [m_device newDepthStencilStateWithDescriptor:[[MTLDepthStencilDescriptor alloc] init]];
	if ( !m_uiWhiteTexture )
	{
		const uint8_t white[] = { 255, 255, 255, 255 };
		m_uiWhiteTexture = UploadUITexture( m_device, white, 1, 1 );
	}
	m_uiPipelines.emplace( key, pso );
	return pso;
}

void CMetalContext::BeginUIFrame( int width, int height )
{
	if ( capture )
	{
		capture->width = capture->state.w = width;
		capture->height = capture->state.h = height;
		return;
	}
	m_nUIViewportW = width;
	m_nUIViewportH = height;
	m_bUIScissorEnable = false;
	m_uiScissor = { 0, 0, width, height };
	SetUITransform( nullptr );
}

void CMetalContext::EndUIFrame()
{
	if ( capture )
		return;
	// Restore D3D dynamic state on the next draw without splitting the pass.
	m_bViewportDirty = m_bScissorDirty = m_bRasterStateDirty = true;
	m_bDepthStencilDirty = m_bPSOStateDirty = m_bVertexBuffersDirty = true;
	m_nDirtyTextureMask = m_nDirtySamplerMask = 0xffff;
}

void CMetalContext::EnableUIScissor( bool enable )
{
	if ( capture )
		capture->state.scissored = enable;
	else
		m_bUIScissorEnable = enable;
}

void CMetalContext::SetUIScissor( int x, int y, int width, int height )
{
	if ( capture )
	{
		capture->state.x = x;
		capture->state.y = y;
		capture->state.w = width;
		capture->state.h = height;
		return;
	}
	m_uiScissor = { x, y, x + width, y + height };
}

void CMetalContext::SetUITransform( const float *matrix )
{
	if ( capture )
	{
		capture->state.transformed = matrix != nullptr;
		if ( matrix )
			memcpy( capture->state.transform, matrix, sizeof( capture->state.transform ) );
		return;
	}
	if ( matrix )
		memcpy( m_uiTransform, matrix, sizeof( m_uiTransform ) );
	else
	{
		memset( m_uiTransform, 0, sizeof( m_uiTransform ) );
		m_uiTransform[0] = m_uiTransform[5] = m_uiTransform[10] = m_uiTransform[15] = 1;
	}
}

void CMetalContext::RenderUIGeometry( const void *vertices, int vertexCount, const int *indices,
	int indexCount, uintptr_t texture, float x, float y )
{
	if ( !vertices || !indices || vertexCount <= 0 || indexCount <= 0 ||
	     vertexCount > UINT32_MAX / vertexStride || indexCount > UINT32_MAX / sizeof( int ) )
		return;
	id<MTLTexture> tex = nil;
	if ( texture )
	{
		auto it = m_uiTextures.find( texture );
		if ( it == m_uiTextures.end() )
			return;
		tex = it->second;
	}
	if ( capture )
	{
		const auto *bytes = static_cast<const uint8_t *>( vertices );
		capture->draws.push_back( { capture->state, capture->vertices.size(), capture->indices.size(),
			vertexCount, indexCount, tex, x, y } );
		capture->vertices.insert( capture->vertices.end(), bytes, bytes + vertexCount * vertexStride );
		capture->indices.insert( capture->indices.end(), indices, indices + indexCount );
		return;
	}
	EncodeUIGeometry( vertices, vertexCount, indices, indexCount, tex, x, y );
}

void CMetalContext::EncodeUIGeometry( const void *vertices, int vertexCount, const int *indices,
	int indexCount, MetalTextureObjHandle tex, float x, float y )
{
	constexpr size_t stride = vertexStride;
	if ( m_nUIViewportW <= 0 || m_nUIViewportH <= 0 || !EnsureRenderEncoder() )
		return;
	id<MTLRenderPipelineState> pso = GetUIPipeline();
	if ( !pso )
		return;
	if ( !tex )
		tex = m_uiWhiteTexture;
	const auto &target = m_encodedColorTargets[0];
	const uint32_t w = target.pTex->GetWidth( target.mip );
	const uint32_t h = target.pTex->GetHeight( target.mip );
	MTLScissorRect sc = { 0, 0, w, h };
	if ( m_bUIScissorEnable )
	{
		auto scale = []( int v, int logical, uint32_t actual ) {
			return (NSUInteger)std::max( 0, std::min( logical, v ) ) * actual / logical;
		};
		NSUInteger l = scale( m_uiScissor.left, m_nUIViewportW, w );
		NSUInteger t = scale( m_uiScissor.top, m_nUIViewportH, h );
		NSUInteger r = scale( m_uiScissor.right, m_nUIViewportW, w );
		NSUInteger b = scale( m_uiScissor.bottom, m_nUIViewportH, h );
		if ( r <= l || b <= t )
			return;
		sc = { l, t, r - l, b - t };
	}
	MetalRingAllocation vb = m_ringBuffer.Allocate( vertexCount * stride, 16 );
	MetalRingAllocation ib = m_ringBuffer.Allocate( indexCount * sizeof( int ), 4 );
	if ( !vb.cpuPtr || !ib.cpuPtr )
		return;
	memcpy( vb.cpuPtr, vertices, vertexCount * stride );
	memcpy( ib.cpuPtr, indices, indexCount * sizeof( int ) );
	UIUniforms u = { {}, { x, y }, { 2.0f / m_nUIViewportW, -2.0f / m_nUIViewportH } };
	memcpy( u.transform, m_uiTransform, sizeof( u.transform ) );
	id<MTLRenderCommandEncoder> enc = m_currentRenderEnc;
	[enc setRenderPipelineState:pso];
	[enc setDepthStencilState:m_disabledDSS];
	[enc setCullMode:MTLCullModeNone];
	[enc setTriangleFillMode:MTLTriangleFillModeFill];
	[enc setDepthBias:0 slopeScale:0 clamp:0];
	[enc setViewport:(MTLViewport){ 0, 0, (double)w, (double)h, 0, 1 }];
	[enc setScissorRect:sc];
	[enc setVertexBuffer:vb.buffer offset:vb.offset atIndex:0];
	[enc setVertexBytes:&u length:sizeof( u ) atIndex:1];
	[enc setFragmentTexture:tex atIndex:0];
	[enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:indexCount indexType:MTLIndexTypeUInt32
		indexBuffer:ib.buffer indexBufferOffset:ib.offset];
	m_bPassHasDraws = true;
}
