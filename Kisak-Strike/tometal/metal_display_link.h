#pragma once

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <memory>
#include <thread>

struct MetalPresentStats;
struct MetalDisplayFrames;

// Owned by the render thread. Only the display worker touches the link's
// drawables. A new presenter (and texture pool) is created on every Reset.
class CMetalDisplayPresenter
{
public:
	bool Start( CAMetalLayer *layer, int hz, std::shared_ptr<MetalPresentStats> stats,
		id<MTLRenderPipelineState> pipeline, id<MTLSamplerState> sampler );
	~CMetalDisplayPresenter();

	// Encode the scene's final copy into this texture before committing cmd.
	id<MTLTexture> AcquireTarget( id<MTLCommandBuffer> cmd, uint64_t frame );

private:
	std::shared_ptr<MetalDisplayFrames> m_frames;
	std::thread m_worker;
	CFRunLoopRef m_loop = nullptr;
};
