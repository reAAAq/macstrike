//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "weapon_csbasegun.h"
#include "cs_gamerules.h"

#if defined( CLIENT_DLL )
	#define CWeaponTaser C_WeaponTaser
	#define CWeaponPartyPopper  C_WeaponPartyPopper 
	#include "c_cs_player.h"
#else
	#include "cs_player.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

#define TASER_BIRTHDAY_PARTICLES	"weapon_confetti"
#define TASER_BIRTHDAY_SOUND		"Weapon_PartyHorn.Single"

static ConVar mp_taser_recharge_time( "mp_taser_recharge_time", "-1", FCVAR_REPLICATED | FCVAR_RELEASE,
	"Seconds to recharge a fired Zeus. Negative keeps it disposable." );

class CWeaponTaser : public CWeaponCSBaseGun
{
public:
	DECLARE_CLASS( CWeaponTaser, CWeaponCSBaseGun );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();
	
	CWeaponTaser();

	virtual void Precache();
	virtual void PrimaryAttack( void );
	virtual const char* GetMuzzleFlashEffectName_1stPerson( void );
	virtual const char* GetMuzzleFlashEffectName_3rdPerson( void );

#if defined( GAME_DLL )
	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo );
	virtual void ItemPostFrame();
	void WeaponReset() OVERRIDE;
	void Recharge();
#endif

	virtual CSWeaponID GetCSWeaponID( void ) const		{ return WEAPON_TASER; }

private:
	CWeaponTaser( const CWeaponTaser& );
	CNetworkVar( float, m_fFireTime );
};

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponTaser, DT_WeaponTaser )

BEGIN_NETWORK_TABLE( CWeaponTaser, DT_WeaponTaser )
#ifdef CLIENT_DLL
	RecvPropFloat( RECVINFO( m_fFireTime ) ),
#else
	SendPropFloat( SENDINFO( m_fFireTime ), 0, SPROP_NOSCALE ),
#endif
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CWeaponTaser )
#ifdef CLIENT_DLL
	DEFINE_PRED_FIELD( m_fFireTime, FIELD_FLOAT, FTYPEDESC_INSENDTABLE ),
#endif
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS_ALIASED( weapon_taser, WeaponTaser );
// PRECACHE_REGISTER( weapon_taser );

CWeaponTaser::CWeaponTaser()
{
	m_fFireTime = 0.0f;
}

void CWeaponTaser::Precache()
{
	BaseClass::Precache();

	PrecacheParticleSystem( TASER_BIRTHDAY_PARTICLES );
	PrecacheScriptSound( TASER_BIRTHDAY_SOUND );
}

void CWeaponTaser::PrimaryAttack( void )
{
	if ( !CSBaseGunFire( GetCycleTime(), Primary_Mode ) )
		return;

	m_fFireTime = gpGlobals->curtime;
#ifdef GAME_DLL
	if ( mp_taser_recharge_time.GetFloat() >= 0 )
		SetContextThink( &CWeaponTaser::Recharge, gpGlobals->curtime + MAX( TICK_INTERVAL, mp_taser_recharge_time.GetFloat() ), "ZeusCharge" );
#endif

	if ( CSGameRules() && CSGameRules()->IsCSGOBirthday() )
	{
		//CPASAttenuationFilter filter( this, params.soundlevel );
		//EmitSound( filter, entindex(), TASER_BIRTHDAY_SOUND, &GetLocalOrigin(), 0.0f );

		CPASAttenuationFilter filter( this );
		filter.UsePredictionRules();
		EmitSound( filter, entindex(), TASER_BIRTHDAY_SOUND );
	}
}

const char* CWeaponTaser::GetMuzzleFlashEffectName_1stPerson( void )
{
	if ( CSGameRules() && CSGameRules()->IsCSGOBirthday() )
	{
		return TASER_BIRTHDAY_PARTICLES;
	}
	else
	{
		return GetCSWpnData().GetMuzzleFlashEffectName_1stPerson( GetEconItemView() );
	}
}

const char* CWeaponTaser::GetMuzzleFlashEffectName_3rdPerson( void )
{
	if ( CSGameRules() && CSGameRules()->IsCSGOBirthday() )
	{
		return TASER_BIRTHDAY_PARTICLES;
	}
	else
	{
		return GetCSWpnData().GetMuzzleFlashEffectName_3rdPerson( GetEconItemView() );
	}
}

#if defined( GAME_DLL )

void CWeaponTaser::Recharge()
{
	if ( mp_taser_recharge_time.GetFloat() >= 0 )
		m_iClip1 = GetMaxClip1();
}

void CWeaponTaser::WeaponReset()
{
	SetContextThink( NULL, TICK_NEVER_THINK, "ZeusCharge" );
	Recharge();
}

bool CWeaponTaser::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	if ( !HasAmmo() && mp_taser_recharge_time.GetFloat() < 0 )
	{
		// just drop it if it's out of ammo and we're trying to switch away
		GetPlayerOwner()->CSWeaponDrop( this );
	}

	return BaseClass::Holster(pSwitchingTo);
}

void CWeaponTaser::ItemPostFrame()
{
	const float kTaserDropDelay = 0.5f;
	BaseClass::ItemPostFrame();

	if ( GetPlayerOwner() && !HasAmmo() && mp_taser_recharge_time.GetFloat() < 0 && gpGlobals->curtime >= m_fFireTime + kTaserDropDelay )
	{
		GetPlayerOwner()->Weapon_Drop( this, NULL, NULL );
#ifndef CLIENT_DLL
		//pPlayer->RemoveWeaponOnPlayer( this );
		UTIL_Remove(this);
#endif
	}
}

#endif

/*
class CWeaponPartyPopper : public CWeaponTaser
{
	public:
	DECLARE_CLASS( CWeaponPartyPopper, CWeaponTaser );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();

	//CWeaponPartyPopper();

	//virtual void PrimaryAttack( void );

	//virtual CSWeaponID GetCSWeaponID( void ) const		{ return WEAPON_TASER; }

	private:
	//CWeaponPartyPopper( const CWeaponPartyPopper& );
};

IMPLEMENT_NETWORKCLASS_ALIASED( WeaponPartyPopper, DT_WeaponPartyPopper )

BEGIN_NETWORK_TABLE( CWeaponPartyPopper, DT_WeaponPartyPopper )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CWeaponPartyPopper )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS_ALIASED( weapon_partypopper, WeaponPartyPopper );

void CWeaponPartyPopper::PrimaryAttack( void )
{
	BaseClass::PrimaryAttack();

	if ( CSGameRules() && CSGameRules()->IsCSGOBirthday() )
	{
		CPASAttenuationFilter filter( this );
		filter.UsePredictionRules();
		EmitSound( filter, entindex(), TASER_BIRTHDAY_SOUND );
		//EmitSound( filter, entindex(), "Weapon_MAC10.Single" );
	}
}
*/