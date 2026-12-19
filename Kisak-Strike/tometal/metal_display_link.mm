#import <Foundation/Foundation.h>
#import <QuartzCore/CAMetalDisplayLink.h>

#include "metal_display_link.h"
#include "metal_frame_mailbox.h"
#include "metal_present_stats.h"

// Command completion blocks retain the pool independently of the presenter.
// A write and a display copy can never use the same slot simultaneously.
struct MetalDisplayFrames
{
	CMetalFrameMailbox mailbox;
	id<MTLTexture> textures[CMetalFrameMailbox::kSlots] = {};
};

API_AVAILABLE(macos(14.0))
@interface ToMetalDisplayDelegate : NSObject <CAMetalDisplayLinkDelegate>
{
@public
	std::shared_ptr<MetalDisplayFrames> frames;
	std::shared_ptr<MetalPresentStats> stats;
	id<MTLCommandQueue> queue;
}
@end

@implementation ToMetalDisplayDelegate
- (void)metalDisplayLink:(CAMetalDisplayLink *)link needsUpdate:(CAMetalDisplayLinkUpdate *)update
{
	@autoreleasepool
	{
		auto pool = frames;
		uint64_t frame = 0;
		const int slot = pool->mailbox.Take( frame );
		if ( stats && stats->trace )
			fprintf( stderr, "[MetalTrace] tick %llu %.9f %.9f %.9f\n",
				(unsigned long long)frame, CACurrentMediaTime(),
				update.targetTimestamp, update.targetPresentationTimestamp );
		if ( slot < 0 )
			return;

		id<CAMetalDrawable> drawable = update.drawable;
		id<MTLTexture> src = pool->textures[slot];
		id<MTLTexture> dst = drawable.texture;
		// A resize can retire a layer between its last two callbacks.
		if ( !dst || src.width != dst.width || src.height != dst.height || src.pixelFormat != dst.pixelFormat )
		{
			pool->mailbox.Release( slot );
			return;
		}

		id<MTLCommandBuffer> cmd = [queue commandBuffer];
		id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
		if ( !blit )
		{
			pool->mailbox.Release( slot );
			return;
		}
		[blit copyFromTexture:src toTexture:dst];
		[blit endEncoding];
		[cmd addCompletedHandler:^( id<MTLCommandBuffer> finished ) {
			pool->mailbox.Release( slot );
			if ( finished.error )
				fprintf( stderr, "[ToMetal] Display copy failed: %s\n", finished.error.localizedDescription.UTF8String );
		}];
		MetalPresentStats::Track( stats, drawable, frame );
		[cmd commit];
		[drawable present];
	}
}
@end

bool CMetalDisplayPresenter::Start( CAMetalLayer *layer, int hz, std::shared_ptr<MetalPresentStats> stats )
{
	if ( @available( macOS 14.0, * ) )
	{
		const CGSize size = layer.drawableSize;
		if ( !layer.device || size.width < 1 || size.height < 1 )
			return false;

		m_frames = std::make_shared<MetalDisplayFrames>();
		MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:layer.pixelFormat
			width:(NSUInteger)size.width height:(NSUInteger)size.height mipmapped:NO];
		desc.storageMode = MTLStorageModePrivate;
		desc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
		for ( auto &tex : m_frames->textures )
		{
			tex = [layer.device newTextureWithDescriptor:desc];
			if ( !tex )
				return false;
			tex.label = @"ToMetal display snapshot";
		}

		ToMetalDisplayDelegate *delegate = [ToMetalDisplayDelegate new];
		delegate->frames = m_frames;
		delegate->stats = stats;
		delegate->queue = [layer.device newCommandQueue];
		if ( !delegate->queue )
			return false;
		delegate->queue.label = @"ToMetal display copies";

		CAMetalDisplayLink *link = [[CAMetalDisplayLink alloc] initWithMetalLayer:layer];
		if ( !link )
			return false;
		link.preferredFrameRateRange = CAFrameRateRangeMake( hz, hz, hz );
		link.preferredFrameLatency = 1.0f;

		dispatch_semaphore_t started = dispatch_semaphore_create( 0 );
		m_worker = std::thread( [this, link, delegate, started]() {
			@autoreleasepool
			{
				[NSThread currentThread].name = @"ToMetal display";
				[NSThread currentThread].qualityOfService = NSQualityOfServiceUserInteractive;
				NSRunLoop *loop = [NSRunLoop currentRunLoop];
				// Keep the run loop alive when Core Animation pauses an occluded link.
				[loop addPort:[NSMachPort port] forMode:NSDefaultRunLoopMode];
				link.delegate = delegate;
				[link addToRunLoop:loop forMode:NSDefaultRunLoopMode];
				m_loop = CFRunLoopGetCurrent();
				CFRetain( m_loop );
				dispatch_semaphore_signal( started );
				CFRunLoopRun();
				[link invalidate];
				link.delegate = nil;
			}
		} );
		dispatch_semaphore_wait( started, DISPATCH_TIME_FOREVER );
		return true;
	}
	return false;
}

CMetalDisplayPresenter::~CMetalDisplayPresenter()
{
	if ( m_worker.joinable() )
	{
		// A queued block also handles shutdown before CFRunLoopRun starts.
		CFRunLoopPerformBlock( m_loop, kCFRunLoopDefaultMode, ^{
			CFRunLoopStop( CFRunLoopGetCurrent() );
		} );
		CFRunLoopWakeUp( m_loop );
		m_worker.join();
		CFRelease( m_loop );
	}
}

id<MTLTexture> CMetalDisplayPresenter::AcquireTarget( id<MTLCommandBuffer> cmd, uint64_t frame )
{
	auto pool = m_frames;
	const int slot = pool->mailbox.Reserve();
	if ( slot < 0 )
		return nil;

	[cmd addCompletedHandler:^( id<MTLCommandBuffer> finished ) {
		pool->mailbox.Publish( slot, frame, finished.status == MTLCommandBufferStatusCompleted );
	}];
	return pool->textures[slot];
}
