//========= Copyright Valve Corporation, All rights reserved. ============//
// Adapted from ValveSoftware/source-sdk-2013 20709ee1, game/server/point_worldtext.{h,cpp}.
// The CS:GO table names the SDK color field m_textColor.
#include "cbase.h"
#include "tier0/memdbgon.h"

class CPointWorldText : public CBaseEntity
{
public:
	DECLARE_CLASS( CPointWorldText, CBaseEntity );
	DECLARE_SERVERCLASS();
	DECLARE_DATADESC();

	CPointWorldText()
	{
		m_szText.GetForModify()[0] = 0;
		m_flTextSize = 10.f;
		m_textColor = color32{ 255, 255, 255, 255 };
	}

	void Spawn() OVERRIDE
	{
		SetSolid( SOLID_NONE );
		BaseClass::Spawn();
	}

	int UpdateTransmitState() OVERRIDE
	{
		return SetTransmitState( FL_EDICT_PVSCHECK );
	}

	bool KeyValue( const char *key, const char *value ) OVERRIDE
	{
		if ( FStrEq( key, "message" ) )
		{
			V_strncpy( m_szText.GetForModify(), value, sizeof( m_szText ) );
			return true;
		}
		if ( FStrEq( key, "color" ) )
		{
			int r = 255, g = 255, b = 255, a = 255;
			sscanf( value, "%d %d %d %d", &r, &g, &b, &a );
			m_textColor = color32{ (byte)r, (byte)g, (byte)b, (byte)a };
			return true;
		}
		return BaseClass::KeyValue( key, value );
	}

	void InputSetText( inputdata_t &data ) { KeyValue( "message", data.value.String() ); }
	void InputSetTextSize( inputdata_t &data ) { m_flTextSize = data.value.Float(); }
	void InputSetColor( inputdata_t &data )
	{
		m_textColor = data.value.Color32();
	}

private:
	CNetworkString( m_szText, MAX_PATH );
	CNetworkVar( float, m_flTextSize );
	CNetworkVar( color32, m_textColor );
};

LINK_ENTITY_TO_CLASS( point_worldtext, CPointWorldText );

BEGIN_DATADESC( CPointWorldText )
	DEFINE_AUTO_ARRAY( m_szText, FIELD_CHARACTER ),
	DEFINE_FIELD( m_textColor, FIELD_COLOR32 ),
	DEFINE_KEYFIELD( m_flTextSize, FIELD_FLOAT, "textsize" ),
	DEFINE_INPUTFUNC( FIELD_STRING, "SetText", InputSetText ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetTextSize", InputSetTextSize ),
	DEFINE_INPUTFUNC( FIELD_COLOR32, "SetColor", InputSetColor ),
END_DATADESC()

IMPLEMENT_SERVERCLASS_ST( CPointWorldText, DT_PointWorldText )
	SendPropString( SENDINFO( m_szText ) ),
	SendPropFloat( SENDINFO( m_flTextSize ) ),
	SendPropInt( SENDINFO( m_textColor ), 32, SPROP_UNSIGNED ),
END_SEND_TABLE()
