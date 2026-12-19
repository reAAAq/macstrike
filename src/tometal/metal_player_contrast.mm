// Local player contrast for the native macOS renderer. The mask is a
// depth-tested second draw of stationary players, cleared for every view.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <algorithm>

#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "tier0/dbg.h"
#include "tometal/tometal.h"
#include "metal_context.h"
#include "metal_texture.h"

namespace
{
NSString *const contrastSource = @R"MSL(
#include <metal_stdlib>
using namespace metal;

vertex float4 contrast_vs(uint id [[vertex_id]])
{
    return float4(id == 1 ? 3.0 : -1.0, id == 2 ? 3.0 : -1.0, 0.0, 1.0);
}

fragment float4 contrast_ps(float4 p [[position]], texture2d<float> frame [[texture(0)]],
                            texture2d<float> mask [[texture(1)]])
{
    constexpr sampler tap(coord::pixel, filter::linear, address::clamp_to_edge);
    constexpr float2 ring[] = { {1,0}, {-1,0}, {0,1}, {0,-1},
                                {0.707,0.707}, {0.707,-0.707}, {-0.707,0.707}, {-0.707,-0.707} };
    float radius = clamp(float(frame.get_height()) / 600.0, 1.0, 3.0);
    float weight = mask.read(uint2(p.xy)).r;
    float nearby = 0.0;
    float coverage[8];
    for (uint i = 0; i < 8; ++i) {
        coverage[i] = mask.sample(tap, p.xy + ring[i] * radius).r;
        nearby = max(nearby, coverage[i]);
    }
    float strength = max(nearby, weight);
    if (strength < 0.03) discard_fragment();

    // Separate the two sides of the silhouette so smoothing the background
    // never drags a uniform or a brightly lit wall across the boundary.
    constexpr float3 luma = float3(0.299, 0.587, 0.114);
    float4 src = frame.read(uint2(p.xy));
    bool inside = weight >= 0.03;
    float3 same = src.rgb, other = float3(0);
    float n = 1.0, m = 0.0;
    for (uint i = 0; i < 8; ++i) {
        float3 c = frame.sample(tap, p.xy + ring[i] * radius).rgb;
        if ((coverage[i] >= 0.03) == inside) { same += c; n += 1.0; }
        else { other += c; m += 1.0; }
    }
    float3 result = src.rgb;
    float y = dot(src.rgb, luma);
    if (inside) {
        result += strength * (src.rgb - same/n) * 0.38;
        if (m > 0.0) {
            float diff = y - dot(other/m, luma);
            result += strength * clamp(diff * 0.25, -0.085, 0.085);
        }
    } else if (m > 0.0) {
        float player = dot(other/m, luma);
        float lowContrast = 1.0 - smoothstep(0.02, 0.24, abs(y - player));
        float edge = strength * min(m * 0.32, 1.0);
        result = mix(src.rgb, same/n, edge * 0.42);
        // A subtle light surround in dark areas, dark in bright areas.
        result += edge * lowContrast * (player < 0.45 ? 0.105 : -0.105);
    }
    return float4(saturate(result), src.a);
}
)MSL";

id<MTLRenderPipelineState> MakePipeline( id<MTLDevice> device, MTLPixelFormat format, NSUInteger samples )
{
	NSError *error = nil;
	id<MTLLibrary> lib = [device newLibraryWithSource:contrastSource options:nil error:&error];
	if ( !lib )
	{
		Warning( "Player contrast shader: %s\n", error.localizedDescription.UTF8String );
		return nil;
	}
	MTLRenderPipelineDescriptor *desc = [MTLRenderPipelineDescriptor new];
	desc.label = @"Player contrast";
	desc.vertexFunction = [lib newFunctionWithName:@"contrast_vs"];
	desc.fragmentFunction = [lib newFunctionWithName:@"contrast_ps"];
	desc.colorAttachments[0].pixelFormat = format;
	desc.rasterSampleCount = samples;
	id<MTLRenderPipelineState> pipeline = [device newRenderPipelineStateWithDescriptor:desc error:&error];
	if ( !pipeline )
		Warning( "Player contrast pipeline: %s\n", error.localizedDescription.UTF8String );
	return pipeline;
}
}

void ToMetal_CapturePlayerMask()
{
	auto *ctx = g_pMetalContext;
	if ( !ctx )
		return;
	ctx->m_playerMask = nil;
	const auto &color = ctx->m_encodedColorTargets[0];
	const auto &depth = ctx->m_encodedDepthTarget;
	// Never consume a mask drawn without a compatible scene depth attachment.
	if ( !ctx->m_currentRenderEnc || !ctx->m_bPassHasDraws || !depth.pTex ||
		 !color.pTex || color != ctx->m_colorTargets[0] || color.mip || color.face )
		return;
	ctx->m_playerMask = color.pTex->GetMTLTexture( false );
	ctx->m_playerMaskDepth = depth;
	ctx->EndRenderPass();
}

void ToMetal_ApplyPlayerContrast( MetalPlayerRegion region )
{
	auto *ctx = g_pMetalContext;
	if ( !ctx )
		return;
	id<MTLTexture> mask = ctx->m_playerMask;
	ctx->m_playerMask = nil;
	const auto &color = ctx->m_colorTargets[0];
	if ( !mask || !color.pTex || color.mip || color.face || ctx->m_depthTarget != ctx->m_playerMaskDepth )
		return;
	id<MTLTexture> frame = color.pTex->GetMTLTexture( false );
	if ( !frame || frame == mask || frame.width != mask.width || frame.height != mask.height )
		return;

	const int left = std::max( 0, region.left ), top = std::max( 0, region.top );
	const int right = std::min( int( frame.width ), region.right );
	const int bottom = std::min( int( frame.height ), region.bottom );
	if ( right <= left || bottom <= top )
		return;
	id<MTLTexture> target = color.pTex->IsMultisampled() ? color.pTex->GetMSAAMTLTexture( false ) : frame;
	if ( ctx->m_contrastFormat != target.pixelFormat || ctx->m_contrastSamples != target.sampleCount )
	{
		ctx->m_contrastFormat = target.pixelFormat;
		ctx->m_contrastSamples = target.sampleCount;
		ctx->m_contrastPSO = MakePipeline( ctx->m_device, target.pixelFormat, target.sampleCount );
	}
	if ( !ctx->m_contrastPSO )
		return;
	id<MTLTexture> copy = ctx->m_contrastSource;
	if ( !copy || copy.width != frame.width || copy.height != frame.height || copy.pixelFormat != frame.pixelFormat )
	{
		MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:frame.pixelFormat
			width:frame.width height:frame.height mipmapped:NO];
		desc.storageMode = MTLStorageModePrivate;
		desc.usage = MTLTextureUsageShaderRead;
		copy = [ctx->m_device newTextureWithDescriptor:desc];
		ctx->m_contrastSource = copy;
	}
	if ( !copy )
		return;
	ctx->EndRenderPass();
	id<MTLCommandBuffer> cmd = ctx->EnsureCommandBuffer();
	id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
	// Include the largest filter radius and linear tap footprint.
	const auto origin = MTLOriginMake( std::max( 0, left - 4 ), std::max( 0, top - 4 ), 0 );
	const auto size = MTLSizeMake( std::min( int( frame.width ), right + 4 ) - origin.x,
		std::min( int( frame.height ), bottom + 4 ) - origin.y, 1 );
	[blit copyFromTexture:frame sourceSlice:0 sourceLevel:0 sourceOrigin:origin
		sourceSize:size toTexture:copy destinationSlice:0 destinationLevel:0 destinationOrigin:origin];
	[blit endEncoding];

	MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
	auto out = pass.colorAttachments[0];
	out.texture = target;
	out.loadAction = MTLLoadActionLoad;
	out.storeAction = MTLStoreActionStore;
	if ( target != frame )
	{
		out.resolveTexture = frame;
		out.storeAction = MTLStoreActionStoreAndMultisampleResolve;
	}
	id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:pass];
	MTLScissorRect scissor = { NSUInteger( left ), NSUInteger( top ), NSUInteger( right - left ), NSUInteger( bottom - top ) };
	[enc setScissorRect:scissor];
	[enc setRenderPipelineState:ctx->m_contrastPSO];
	[enc setFragmentTexture:copy atIndex:0];
	[enc setFragmentTexture:mask atIndex:1];
	[enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
	[enc endEncoding];
}
