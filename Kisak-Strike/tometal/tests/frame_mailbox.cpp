#include "../metal_frame_mailbox.h"
#include <cstdio>

#define CHECK(x) do { if ( !(x) ) { std::fprintf( stderr, "Failed: %s\n", #x ); return 1; } } while (0)

int main()
{
	CMetalFrameMailbox box;
	uint64_t frame = 0;
	int ids[CMetalFrameMailbox::kSlots];
	for ( int &slot : ids )
	{
		slot = box.Reserve();
		CHECK( slot >= 0 );
	}
	CHECK( box.Reserve() < 0 );
	CHECK( box.Take( frame ) < 0 );
	box.Publish( ids[0], 1, true );
	box.Publish( ids[2], 3, true );
	CHECK( box.Take( frame ) == ids[2] && frame == 3 );
	box.Publish( ids[1], 2, true ); // Late GPU callback.
	box.Publish( ids[3], 4, false );
	CHECK( box.Take( frame ) < 0 );
	box.Publish( ids[4], 5, true );
	for ( uint64_t i = 6; i <= 10000; ++i )
	{
		const int next = box.Reserve();
		CHECK( next >= 0 && next != ids[2] ); // Consumer still reading.
		box.Publish( next, i, true );
	}
	const int last = box.Take( frame );
	CHECK( last >= 0 && frame == 10000 );
	CHECK( box.Take( frame ) < 0 );
	box.Release( ids[2] );
	box.Release( last );
	for ( int i = 0; i < CMetalFrameMailbox::kSlots; ++i )
		CHECK( box.Reserve() >= 0 );
	CHECK( box.Reserve() < 0 );
	return 0;
}
