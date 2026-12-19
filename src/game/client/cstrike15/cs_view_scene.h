//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef CS_VIEW_SCENE_H
#define CS_VIEW_SCENE_H
#ifdef _WIN32
#pragma once
#endif

#include "viewrender.h"
#ifdef __APPLE__
#include "materialsystem/MaterialSystemUtil.h"
#endif

//-----------------------------------------------------------------------------
// Purpose: Implements the interview to view rendering for the client .dll
//-----------------------------------------------------------------------------
class CCSViewRender : public CViewRender
{
public:
	CCSViewRender();

	virtual void Init( void );
#ifdef __APPLE__
	void Shutdown() OVERRIDE;
	void PostViewDrawScene( const CViewSetup &view ) OVERRIDE;
#endif

	virtual void Render2DEffectsPreHUD( const CViewSetup &view );
	virtual void Render2DEffectsPostHUD( const CViewSetup &view );
	virtual void RenderPlayerSprites( void );
	virtual void RenderSmokeOverlay( bool bPreViewModel = true );

private:

	void PerformFlashbangEffect( const CViewSetup &view );
	void PerformNightVisionEffect( const CViewSetup &view );
	
	ITexture *m_pFlashTexture;
#ifdef __APPLE__
	CMaterialReference m_playerMask;
#endif
};

#endif //CS_VIEW_SCENE_H