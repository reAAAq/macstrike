#pragma once

#import <Metal/Metal.h>
#import <QuartzCore/CABase.h>

#include <atomic>
#include <cstdio>
#include <memory>

// Presentation may run on a different thread. Core Animation can report the
// result after both the originating command buffer and the context are gone.
struct MetalPresentStats
{
	std::atomic<uint32_t> submitted{0}, shown{0}, replaced{0};
	double start = 0;
	bool trace = false;

	static void Track( const std::shared_ptr<MetalPresentStats> &owner,
		id<MTLDrawable> drawable, uint64_t frame )
	{
		if ( !owner )
			return;

		auto stats = owner; // Capture by value in the asynchronous block.
		++stats->submitted;
		const double submit = stats->trace ? CACurrentMediaTime() : 0;
		[drawable addPresentedHandler:^( id<MTLDrawable> finished ) {
			const double shownAt = finished.presentedTime;
			auto &counter = shownAt > 0 ? stats->shown : stats->replaced;
			counter.fetch_add( 1, std::memory_order_relaxed );
			if ( stats->trace )
				fprintf( stderr, "[MetalTrace] present %llu %.9f %.9f\n",
					(unsigned long long)frame, submit, shownAt );
		}];
	}
};
