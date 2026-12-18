//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_query.mm - D3D9 Occlusion & Event Queries on Native Metal
//
//===================================================================================
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

#include <string.h>

#undef MIN
#undef MAX
#define DONT_DEFINE_BOOL
#include "tier0/platform.h"
#include "togl/rendermechanism.h"

#include "metal_query.h"

CMetalQuery::CMetalQuery( CMetalContext *pCtx, uint32_t d3dQueryType )
	: m_pCtx( pCtx )
	, m_d3dType( d3dQueryType )
	, m_slotOffsetBytes( 0 )
	, m_pResultPtr( nullptr )
	, m_pendingCmd( nil )
	, m_bStarted( false )
	, m_bStopped( false )
{
}

CMetalQuery::~CMetalQuery()
{
	m_pResultPtr = nullptr;
	m_pCtx = nullptr;
}

void CMetalQuery::IssueBegin()
{
	if ( !m_pCtx )
		return;
	if ( m_d3dType == D3DQUERYTYPE_OCCLUSION )
	{
		m_slotOffsetBytes = m_pCtx->AllocateOcclusionSlot( &m_pResultPtr );
		m_pCtx->BeginOcclusionQuery( m_slotOffsetBytes );
		m_bStarted = true;
		m_bStopped = false;
	}
}

void CMetalQuery::IssueEnd()
{
	if ( !m_pCtx )
		return;
	if ( m_d3dType == D3DQUERYTYPE_OCCLUSION && m_bStarted )
		m_pCtx->EndOcclusionQuery();

	// A frame may contain several command buffers. A query belongs to the
	// buffer that recorded it, even if Present has already advanced the frame.
	m_pendingCmd = m_pCtx->EnsureCommandBuffer();
	m_bStarted = false;
	m_bStopped = true;
}

bool CMetalQuery::GetData( void *pData, uint32_t sizeBytes, bool bFlush )
{
	if ( !m_pCtx )
	{
		if ( pData && sizeBytes >= sizeof( uint32_t ) )
			memset( pData, 0, sizeBytes );
		return true;
	}

	if ( !m_bStopped )
	{
		if ( pData && sizeBytes >= sizeof( uint32_t ) )
			memset( pData, 0, sizeBytes );
		return false;
	}

	if ( m_pendingCmd )
	{
		if ( bFlush && m_pendingCmd.status == MTLCommandBufferStatusNotEnqueued )
			m_pCtx->FlushCommandBuffer( false );
		if ( m_pendingCmd.status < MTLCommandBufferStatusCompleted )
		{
			if ( !bFlush || m_pendingCmd.status < MTLCommandBufferStatusCommitted )
				return false;
			[m_pendingCmd waitUntilCompleted];
		}
		m_pendingCmd = nil;
	}

	if ( m_d3dType == D3DQUERYTYPE_OCCLUSION )
	{
		uint64_t val = m_pResultPtr ? *m_pResultPtr : 0;
		if ( pData )
		{
			if ( sizeBytes >= sizeof( uint64_t ) )
				*(uint64_t *)pData = val;
			else if ( sizeBytes >= sizeof( uint32_t ) )
				*(uint32_t *)pData = (uint32_t)( val > 0xFFFFFFFFULL ? 0xFFFFFFFFU : val );
		}
	}
	else if ( m_d3dType == D3DQUERYTYPE_EVENT )
	{
		if ( pData )
		{
			if ( sizeBytes >= sizeof( uint32_t ) )
				*(uint32_t *)pData = 1;
			else if ( sizeBytes >= 1 )
				*(uint8_t *)pData = 1;
		}
	}
	else
	{
		if ( pData && sizeBytes > 0 )
			memset( pData, 0, sizeBytes );
	}
	return true;
}
