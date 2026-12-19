#pragma once

#include "cs_shareddefs.h"
#include "util_shared.h"

// Hull sweeps see the player's movement box. A ray can refine that to a
// hitbox, but cannot replace the grenade's volume against a door or floor.
// Only do the two extra traces when the original sweep hit a player.
inline void RefineGrenadePlayerHit( const Vector &start, const Vector &end, unsigned int mask,
	const IHandleEntity *ignore, int group, trace_t *result )
{
	if ( !result->DidHit() || !result->m_pEnt || !result->m_pEnt->IsPlayer() )
		return;

	CTraceFilterNoPlayers geometry( ignore, group );
	const Vector size( GRENADE_DEFAULT_SIZE, GRENADE_DEFAULT_SIZE, GRENADE_DEFAULT_SIZE );
	UTIL_TraceHull( start, end, -size, size, mask, &geometry, result );
	if ( result->startsolid || result->allsolid )
		return;

	trace_t hit;
	UTIL_TraceLine( start, end, mask, ignore, group, &hit );
	// Leave an overlapping player instead of retrying behind the launch point.
	if ( !hit.startsolid && !hit.allsolid && hit.m_pEnt && hit.m_pEnt->IsPlayer() &&
		hit.fraction < result->fraction )
		*result = hit;
}
