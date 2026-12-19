//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_buffer.h - Apple Silicon Unified Memory (UMA) D3D9 Vertex/Index & Ring Buffers
//
//===================================================================================
#ifndef TOMETAL_BUFFER_H
#define TOMETAL_BUFFER_H

#include <stdint.h>
#include <stddef.h>
#include <vector>

#ifdef __OBJC__
@protocol MTLDevice;
@protocol MTLBuffer;
typedef id<MTLBuffer> MetalBufferHandle;
#else
typedef void *MetalBufferHandle;
#endif

class CMetalContext;

enum EMetalBufferType
{
	kMetalVertexBuffer = 0,
	kMetalIndexBuffer  = 1,
};

//-----------------------------------------------------------------------------
// CMetalBuffer: Backs IDirect3DVertexBuffer9 and IDirect3DIndexBuffer9 on
// Apple Silicon Unified Memory (MTLResourceStorageModeShared).
// - D3DLOCK_NOOVERWRITE: O(1) direct pointer offset into active shared buffer.
// - D3DLOCK_DISCARD: Orphans active buffer into CMetalContext's 3-frame recycle
//   pool and swaps in a recycled/fresh shared buffer with zero CPU/GPU stalls.
//-----------------------------------------------------------------------------
class CMetalBuffer
{
public:
	CMetalBuffer( CMetalContext *pCtx, EMetalBufferType type, uint32_t sizeBytes, bool bDynamic );
	~CMetalBuffer();

	void *Lock( uint32_t offsetToLock, uint32_t sizeToLock, bool bDiscard, bool bNoOverwrite );
	void Unlock( int32_t actualSize = -1, const void *pActualData = nullptr );

	uint32_t GetSize() const { return m_nSize; }
	bool IsDynamic() const { return m_bDynamic; }
	EMetalBufferType GetType() const { return m_type; }

	MetalBufferHandle GetMTLBuffer() const { return m_mtlBuffer; }

	void MarkUsedInFrame( uint64_t frameId ) { m_nLastUsedFrameId = frameId; }
	uint64_t GetLastUsedFrame() const { return m_nLastUsedFrameId; }

private:
	CMetalContext		*m_pCtx;
	EMetalBufferType	m_type;
	uint32_t			m_nSize;
	uint32_t			m_nAllocSize;
	bool				m_bDynamic;
	bool				m_bLocked;

	uint32_t			m_nLockOffset;
	uint32_t			m_nLockSize;
	uint8_t				*m_pLockedPtr;

	uint64_t			m_nLastUsedFrameId;
	MetalBufferHandle	m_mtlBuffer;
};

//-----------------------------------------------------------------------------
// CMetalRingBuffer: Per-frame bump-allocated UMA ring buffer for transient
// DrawIndexedPrimitiveUP, clear quads, RocketUI HUD meshes, and large uniforms.
// Automatically allocates overflow slabs if a single frame exceeds capacity.
//-----------------------------------------------------------------------------
struct MetalRingAllocation
{
	MetalBufferHandle	buffer;
	uint32_t			offset;
	void				*cpuPtr;
};

class CMetalRingBuffer
{
public:
	static constexpr uint32_t kFramesInFlight = 3;
	static constexpr uint32_t kDefaultFrameSlabBytes = 32 * 1024 * 1024; // 32 MB per frame

	CMetalRingBuffer();
	~CMetalRingBuffer();

	bool Init( CMetalContext *pCtx, uint32_t slabBytes = kDefaultFrameSlabBytes );
	void Shutdown();

	// Resets the bump cursor for frameSlot (0 .. kFramesInFlight - 1) once its fence completes.
	void BeginFrameSlot( uint32_t frameSlot );

	// Allocates aligned transient UMA memory valid for the current frame.
	MetalRingAllocation Allocate( uint32_t sizeBytes, uint32_t alignment = 256 );

private:
	struct OverflowSlab
	{
		MetalBufferHandle	buffer;
		uint8_t				*basePtr;
		uint32_t			capacity;
		uint32_t			offset;
	};

	CMetalContext				*m_pCtx;
	uint32_t					m_nSlabCapacity;
	uint32_t					m_nCurSlot;
	MetalBufferHandle			m_primaryBuffers[kFramesInFlight];
	uint8_t						*m_primaryPtrs[kFramesInFlight];
	uint32_t					m_primaryOffsets[kFramesInFlight];
	std::vector<OverflowSlab>	m_overflowSlabs[kFramesInFlight];
};

#endif // TOMETAL_BUFFER_H
