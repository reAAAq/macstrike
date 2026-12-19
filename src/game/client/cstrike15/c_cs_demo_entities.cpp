// Additional client classes instantiated in 2020 classic match recordings.
#include "cbase.h"
#include "econ_entity.h"
#include "tier0/memdbgon.h"

// The wearable's inherited economy fields have the same layout as
// DT_EconEntity. Let the regular economy and entity proxies handle them.
class C_EconWearable : public C_EconEntity
{
public:
	DECLARE_CLASS( C_EconWearable, C_EconEntity );
	DECLARE_CLIENTCLASS();
};

IMPLEMENT_CLIENTCLASS_DT( C_EconWearable, DT_WearableItem, CEconWearable )
END_RECV_TABLE()

// The player_ping game event drives the HUD. The replicated entity retains
// its handles independently for demo deltas and baseline restoration.
class C_PlayerPing : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_PlayerPing, C_BaseEntity );
	DECLARE_CLIENTCLASS();
	bool ShouldDraw() OVERRIDE { return false; }
	CHandle<C_BaseEntity> m_hPlayer;
	CHandle<C_BaseEntity> m_hPingedEntity;
	int m_iType = 0;
	bool m_bUrgent = false;
};

IMPLEMENT_CLIENTCLASS_DT( C_PlayerPing, DT_PlayerPing, CPlayerPing )
	RecvPropEHandle( RECVINFO( m_hPlayer ) ),
	RecvPropEHandle( RECVINFO( m_hPingedEntity ) ),
	RecvPropInt( RECVINFO( m_iType ) ),
	RecvPropBool( RECVINFO( m_bUrgent ) ),
END_RECV_TABLE()
