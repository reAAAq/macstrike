// Render visible player geometry into a shared-depth scratch target before
// viewmodels, flash overlays or HUD panels enter the scene.
#include "cbase.h"
#include "cs_view_scene.h"
#include "c_cs_player.h"
#include "cs_gamerules.h"
#include "view_shared.h"
#include "rendertexture.h"
#include "model_types.h"
#include "materialsystem/itexture.h"
#include "tier1/callqueue.h"
#include "tometal/tometal.h"
#include "tier0/memdbgon.h"

static ConVar r_player_visibility_mode( "r_player_visibility_mode", "1", FCVAR_ARCHIVE | FCVAR_RELEASE,
	"Boost the local contrast of stationary players on Metal.", true, 0, true, 1 );

// Only handles whose smoke effect has started are on this list.
extern CUtlVector<EHANDLE> g_SmokeGrenadeHandles;

namespace
{
bool OverlapsSmoke( const Vector &eye, const Vector &center )
{
	// Expand by a player's half-height to include the head and legs when
	// the center ray only grazes a cloud. Even a short chord suppresses
	// contrast. The normal targeting/visibility thresholds are unchanged.
	const float radius = SmokeGrenadeRadius + 36.0f;
	for ( int i = 0; i < g_SmokeGrenadeHandles.Count(); ++i )
	{
		auto *smoke = g_SmokeGrenadeHandles[i].Get();
		if ( smoke && CSGameRules()->CheckTotalSmokedLength( radius * radius, smoke->GetAbsOrigin(), eye, center ) != 0 )
			return true;
	}
	return false;
}

float PlayerContrastWeight( C_CSPlayer *player, const Vector &eye )
{
	if ( !player || !player->IsAlive() || player->IsDormant() || !player->IsVisible() ||
		 !player->ShouldDraw() || player->GetRenderAlpha() != 255 )
		return 0;
	const float speed = player->GetAbsVelocity().Length();
	if ( speed >= 20.0f )
		return 0;
	Vector mins, maxs;
	player->GetRenderBoundsWorldspace( mins, maxs );
	if ( engine->CullBox( mins, maxs ) || OverlapsSmoke( eye, player->WorldSpaceCenter() ) )
		return 0;

	// Fade small animation/interpolation velocities and favour distant players.
	const float distance = eye.DistTo( player->WorldSpaceCenter() );
	return RemapValClamped( distance, 100.0f, 1400.0f, 0.32f, 1.0f ) *
		   RemapValClamped( speed, 2.0f, 20.0f, 1.0f, 0.0f );
}

void OnRenderThread( IMatRenderContext *context, void (*fn)() )
{
	if ( ICallQueue *queue = context->GetCallQueue() )
		queue->QueueCall( fn );
	else
		fn();
}
}

void CCSViewRender::PostViewDrawScene( const CViewSetup &view )
{
	if ( !r_player_visibility_mode.GetBool() || !ToMetal_IsActive() || view.m_bOrtho ||
		 view.m_bRenderToSubrectOfLargerScreen || view.x || view.y ||
		 !CSGameRules() || g_pStudioRender->IsForcedMaterialOverride() )
		return;

	struct Candidate { C_CSPlayer *player; float weight; };
	CUtlVectorFixed<Candidate, MAX_PLAYERS> players;
	auto *viewer = GetLocalOrInEyeCSPlayer();
	for ( int i = 1; i <= gpGlobals->maxClients; ++i )
	{
		auto *player = ToCSPlayer( UTIL_PlayerByIndex( i ) );
		if ( player == viewer )
			continue;
		float weight = PlayerContrastWeight( player, view.origin );
		if ( weight > 0 )
			players.AddToTail( Candidate{ player, weight } );
	}
	if ( players.Count() == 0 )
		return;

	auto *mask = GetFullFrameFrameBufferTexture( 1 );
	if ( IsErrorTexture( mask ) || mask->GetActualWidth() != view.width || mask->GetActualHeight() != view.height )
		return;
	if ( !m_playerMask )
	{
		auto *vmt = new KeyValues( "UnlitGeneric" );
		vmt->SetString( "$basetexture", "white" );
		vmt->SetInt( "$model", 1 );
		vmt->SetInt( "$nofog", 1 );
		vmt->SetInt( "$linearwrite", 1 );
		m_playerMask.Init( "__macstrike_player_mask", vmt );
	}
	if ( !m_playerMask || m_playerMask->IsErrorMaterial() )
		return;

	CMatRenderContextPtr context( materials );
	if ( context->GetRenderTarget() == mask )
		return;
	Vector original;
	render->GetColorModulation( original.Base() );
	const float blend = render->GetBlend();
	context->PushRenderTargetAndViewport( mask, 0, 0, view.width, view.height );
	context->ClearColor4ub( 0, 0, 0, 0 );
	context->ClearBuffers( true, false, false );
	context->OverrideDepthEnable( true, false, true );
	g_pStudioRender->ForcedMaterialOverride( m_playerMask );
	render->SetBlend( 1.0f );
	RenderableInstance_t instance;
	instance.m_nAlpha = 255;
	for ( int i = 0; i < players.Count(); ++i )
	{
		const auto &item = players[i];
		float rgb[3] = { item.weight, item.weight, item.weight };
		render->SetColorModulation( rgb );
		item.player->DrawModel( STUDIO_RENDER | STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE |
			STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS, instance );
	}
	g_pStudioRender->ForcedMaterialOverride( nullptr );
	render->SetColorModulation( original.Base() );
	render->SetBlend( blend );
	context->OverrideDepthEnable( false, false );
	OnRenderThread( context, ToMetal_CapturePlayerMask );
	context->PopRenderTargetAndViewport();
	OnRenderThread( context, ToMetal_ApplyPlayerContrast );
}

void CCSViewRender::Shutdown()
{
	m_playerMask.Shutdown();
	CViewRender::Shutdown();
}
