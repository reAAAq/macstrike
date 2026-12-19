#ifndef CS_FOOTSTEPS_H
#define CS_FOOTSTEPS_H
#pragma once

#include "SoundEmitterSystem/isoundemittersystembase.h"

extern ISoundEmitterSystemBase *soundemitterbase;

// Surface properties contain unqualified names, while the CS:GO sound
// scripts have CT_ and T_ entries. Custom maps can still provide a bare
// name. Preserve the shared handle exclusively for that neutral variant.
inline bool HasStepSound( const char *name )
{
	return soundemitterbase->IsValidIndex( soundemitterbase->GetSoundIndex( name ) );
}

template <class Cache>
inline void CacheStepSounds( const char *name, Cache cache )
{
	if ( !name || !*name )
		return;
	CFmtStr ct( "CT_%s", name ), t( "T_%s", name );
	bool hasCT = HasStepSound( ct );
	bool hasT = HasStepSound( t );
	if ( hasCT )
		cache( ct, false );
	if ( hasT )
		cache( t, false );
	// Report genuinely missing sounds through the usual precache path.
	if ( !hasCT || !hasT || HasStepSound( name ) )
		cache( name, true );
}

#endif
