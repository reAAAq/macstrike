//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_buffer.mm - Apple Silicon Unified Memory (UMA) D3D9 Vertex/Index & Ring Buffers
//
//===================================================================================
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <string.h>
#include <algorithm>

#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "tier0/platform.h"
#include "tier0/dbg.h"

#include "metal_buffer.h"
#include "metal_context.h"

static inline uint32_t AlignUpU32( uint32_t value, uint32_t alignment )
{
	return ( value + ( alignment - 1 ) ) & ~( alignment - 1 );
}

//-----------------------------------------------------------------------------
// CMetalBuffer
//-----------------------------------------------------------------------------
CMetalBuffer::CMetalBuffer( CMetalContext *pCtx, EMetalBufferType type, uint32_t sizeBytes, bool bDynamic )
	: m_pCtx( pCtx )
	, m_type( type )
	, m_nSize( sizeBytes )
	, m_nAllocSize( AlignUpU32( sizeBytes > 0 ? sizeBytes : 64, 256 ) )
	, m_bDynamic( bDynamic )
	, m_bLocked( false )
	, m_nLockOffset( 0 )
	, m_nLockSize( 0 )
	, m_pLockedPtr( nullptr )
	, m_nLastUsedFrameId( 0 )
	, m_mtlBuffer( nil )
{
	m_mtlBuffer = m_pCtx->AcquireBuffer( m_nAllocSize );
}

CMetalBuffer::~CMetalBuffer()
{
	if ( m_mtlBuffer )
	{
		m_pCtx->RetireBuffer( m_mtlBuffer, m_nAllocSize );
		m_mtlBuffer = nil;
	}
}

void *CMetalBuffer::Lock( uint32_t offsetToLock, uint32_t sizeToLock, bool bDiscard, bool bNoOverwrite )
{
	if ( sizeToLock == 0 )
	{
		sizeToLock = ( offsetToLock < m_nSize ) ? ( m_nSize - offsetToLock ) : 0;
	}

	const bool bInFlight = ( m_nLastUsedFrameId > 0 ) && ( m_nLastUsedFrameId > m_pCtx->GetCompletedFrameId() );

	if ( m_mtlBuffer == nil )
	{
		m_mtlBuffer = m_pCtx->AcquireBuffer( m_nAllocSize );
		m_nLastUsedFrameId = 0;
	}
	else if ( !bNoOverwrite && ( bDiscard || bInFlight ) )
	{
		if ( bDiscard )
		{
			// Zero-copy orphan: recycle previous buffer once in-flight GPU frame finishes.
			m_pCtx->RetireBuffer( m_mtlBuffer, m_nAllocSize );
			m_mtlBuffer = m_pCtx->AcquireBuffer( m_nAllocSize );
			m_nLastUsedFrameId = 0;
		}
		else if ( bInFlight )
		{
			// Partial update without DISCARD or NOOVERWRITE while GPU is still reading:
			// Copy-on-write into a fresh shared buffer so in-flight GPU draws never tear.
			id<MTLBuffer> newBuf = m_pCtx->AcquireBuffer( m_nAllocSize );
			const bool bFullLock = ( offsetToLock == 0 && sizeToLock >= m_nSize );
			if ( !bFullLock && newBuf && m_mtlBuffer )
			{
				memcpy( [newBuf contents], [m_mtlBuffer contents], m_nSize );
			}
			m_pCtx->RetireBuffer( m_mtlBuffer, m_nAllocSize );
			m_mtlBuffer = newBuf;
			m_nLastUsedFrameId = 0;
		}
	}

	uint8_t *pBase = m_mtlBuffer ? static_cast<uint8_t *>( [m_mtlBuffer contents] ) : nullptr;
	m_bLocked = true;
	m_nLockOffset = offsetToLock;
	m_nLockSize = sizeToLock;
	m_pLockedPtr = pBase ? ( pBase + offsetToLock ) : nullptr;
	return m_pLockedPtr;
}

void CMetalBuffer::Unlock( int32_t actualSize, const void *pActualData )
{
	if ( !m_bLocked )
		return;

	if ( pActualData && m_pLockedPtr )
	{
		uint32_t copyBytes = ( actualSize >= 0 ) ? static_cast<uint32_t>( actualSize ) : m_nLockSize;
		if ( m_nLockOffset + copyBytes > m_nAllocSize )
		{
			copyBytes = ( m_nLockOffset < m_nAllocSize ) ? ( m_nAllocSize - m_nLockOffset ) : 0;
		}
		if ( copyBytes > 0 )
		{
			memcpy( m_pLockedPtr, pActualData, copyBytes );
		}
	}

	m_bLocked = false;
	m_pLockedPtr = nullptr;
}

//-----------------------------------------------------------------------------
// CMetalRingBuffer
//-----------------------------------------------------------------------------
CMetalRingBuffer::CMetalRingBuffer()
	: m_pCtx( nullptr )
	, m_nSlabCapacity( kDefaultFrameSlabBytes )
	, m_nCurSlot( 0 )
{
	for ( uint32_t i = 0; i < kFramesInFlight; ++i )
	{
		m_primaryBuffers[i] = nil;
		m_primaryPtrs[i] = nullptr;
		m_primaryOffsets[i] = 0;
	}
}

CMetalRingBuffer::~CMetalRingBuffer()
{
	Shutdown();
}

bool CMetalRingBuffer::Init( CMetalContext *pCtx, uint32_t slabBytes )
{
	m_pCtx = pCtx;
	m_nSlabCapacity = AlignUpU32( slabBytes, 4096 );
	id<MTLDevice> device = m_pCtx->GetMTLDevice();
	if ( !device )
		return false;

	for ( uint32_t i = 0; i < kFramesInFlight; ++i )
	{
		id<MTLBuffer> buf = [device newBufferWithLength:m_nSlabCapacity
												options:MTLResourceStorageModeShared | MTLResourceCPUCacheModeWriteCombined];
		if ( !buf )
		{
			buf = [device newBufferWithLength:m_nSlabCapacity options:MTLResourceStorageModeShared];
		}
		if ( !buf )
			return false;

		buf.label = [NSString stringWithFormat:@"ToMetal_RingSlab_%u", i];
		m_primaryBuffers[i] = buf;
		m_primaryPtrs[i] = static_cast<uint8_t *>( [buf contents] );
		m_primaryOffsets[i] = 0;
	}
	return true;
}

void CMetalRingBuffer::Shutdown()
{
	for ( uint32_t i = 0; i < kFramesInFlight; ++i )
	{
		m_primaryBuffers[i] = nil;
		m_primaryPtrs[i] = nullptr;
		m_primaryOffsets[i] = 0;
		for ( auto &slab : m_overflowSlabs[i] )
		{
			slab.buffer = nil;
			slab.basePtr = nullptr;
		}
		m_overflowSlabs[i].clear();
	}
	m_pCtx = nullptr;
}

void CMetalRingBuffer::BeginFrameSlot( uint32_t frameSlot )
{
	m_nCurSlot = frameSlot % kFramesInFlight;
	m_primaryOffsets[m_nCurSlot] = 0;

	// Reset any overflow slabs allocated in this slot (keep at most 1 warm, release extras).
	auto &overflows = m_overflowSlabs[m_nCurSlot];
	if ( overflows.size() > 1 )
	{
		for ( size_t i = 1; i < overflows.size(); ++i )
		{
			overflows[i].buffer = nil;
		}
		overflows.resize( 1 );
	}
	if ( !overflows.empty() )
	{
		overflows[0].offset = 0;
	}
}

MetalRingAllocation CMetalRingBuffer::Allocate( uint32_t sizeBytes, uint32_t alignment )
{
	MetalRingAllocation result = { nil, 0, nullptr };
	if ( sizeBytes == 0 )
		sizeBytes = 16;
	if ( alignment < 16 )
		alignment = 16;

	uint32_t alignedOfs = AlignUpU32( m_primaryOffsets[m_nCurSlot], alignment );
	if ( alignedOfs + sizeBytes <= m_nSlabCapacity )
	{
		result.buffer = m_primaryBuffers[m_nCurSlot];
		result.offset = alignedOfs;
		result.cpuPtr = m_primaryPtrs[m_nCurSlot] + alignedOfs;
		m_primaryOffsets[m_nCurSlot] = alignedOfs + sizeBytes;
		return result;
	}

	// Check existing overflow slabs for this frame slot.
	auto &overflows = m_overflowSlabs[m_nCurSlot];
	for ( auto &slab : overflows )
	{
		uint32_t ofs = AlignUpU32( slab.offset, alignment );
		if ( ofs + sizeBytes <= slab.capacity )
		{
			result.buffer = slab.buffer;
			result.offset = ofs;
			result.cpuPtr = slab.basePtr + ofs;
			slab.offset = ofs + sizeBytes;
			return result;
		}
	}

	// Allocate a new overflow slab.
	uint32_t newCap = std::max( m_nSlabCapacity, AlignUpU32( sizeBytes, 4096 ) );
	id<MTLDevice> device = m_pCtx->GetMTLDevice();
	id<MTLBuffer> newBuf = [device newBufferWithLength:newCap options:MTLResourceStorageModeShared];
	if ( !newBuf )
		return result;

	newBuf.label = [NSString stringWithFormat:@"ToMetal_RingOverflow_%u_%zu", m_nCurSlot, overflows.size()];
	OverflowSlab slab;
	slab.buffer = newBuf;
	slab.basePtr = static_cast<uint8_t *>( [newBuf contents] );
	slab.capacity = newCap;
	slab.offset = sizeBytes;
	overflows.push_back( slab );

	result.buffer = newBuf;
	result.offset = 0;
	result.cpuPtr = slab.basePtr;
	return result;
}
