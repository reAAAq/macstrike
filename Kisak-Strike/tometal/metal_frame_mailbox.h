#pragma once

#include <cstdint>
#include <mutex>

// One producer, one consumer and two independent Metal completion threads.
// Only the newest completed snapshot is eligible for display. The renderer
// never waits for a free texture, even if the display is asleep.
class CMetalFrameMailbox
{
public:
	// Three scene command buffers, one pending image, one display copy.
	static constexpr int kSlots = 5;

	int Reserve()
	{
		std::lock_guard<std::mutex> lock( m_mutex );
		for ( int slot = 0; slot < kSlots; ++slot )
		{
			if ( m_state[slot] == Free )
			{
				m_state[slot] = Writing;
				return slot;
			}
		}
		return -1;
	}

	void Publish( int slot, uint64_t frame, bool success )
	{
		std::lock_guard<std::mutex> lock( m_mutex );
		if ( !success || frame <= m_newest )
		{
			m_state[slot] = Free;
			return;
		}
		if ( m_pending >= 0 )
			m_state[m_pending] = Free;
		m_state[slot] = Ready;
		m_pending = slot;
		m_newest = frame;
	}

	int Take( uint64_t &frame )
	{
		std::lock_guard<std::mutex> lock( m_mutex );
		const int slot = m_pending;
		if ( slot >= 0 )
		{
			m_state[slot] = Reading;
			m_pending = -1;
			frame = m_newest;
		}
		return slot;
	}

	void Release( int slot )
	{
		std::lock_guard<std::mutex> lock( m_mutex );
		m_state[slot] = Free;
	}

private:
	enum State { Free, Writing, Ready, Reading };
	State m_state[kSlots] = {};
	int m_pending = -1;
	uint64_t m_newest = 0;
	std::mutex m_mutex;
};
