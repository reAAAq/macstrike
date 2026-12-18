//================ Copyright (c) 2026 Kisak-Strike macOS arm64 Port =================
//
// metal_query.h - D3D9 Occlusion & Event Queries on Native Metal
//
//===================================================================================
#ifndef TOMETAL_QUERY_H
#define TOMETAL_QUERY_H

#include <stdint.h>
#include "metal_context.h"

class CMetalQuery
{
public:
	CMetalQuery( CMetalContext *pCtx, uint32_t d3dQueryType );
	~CMetalQuery();

	void IssueBegin();
	void IssueEnd();

	// Returns true when data is ready (S_OK); false if still pending (S_FALSE).
	bool GetData( void *pData, uint32_t sizeBytes, bool bFlush );

private:
	CMetalContext	*m_pCtx;
	uint32_t		m_d3dType;		// D3DQUERYTYPE_OCCLUSION (9) or D3DQUERYTYPE_EVENT (8)
	uint32_t		m_slotOffsetBytes;
	uint64_t		*m_pResultPtr;
	MetalCmdBufHandle m_pendingCmd;
	bool			m_bStarted;
	bool			m_bStopped;
};

#endif // TOMETAL_QUERY_H
