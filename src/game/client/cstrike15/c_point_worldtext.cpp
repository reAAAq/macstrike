//========= Copyright Valve Corporation, All rights reserved. ============//
// Adapted from ValveSoftware/source-sdk-2013 20709ee1, game/client/c_point_worldtext.cpp.
// Use the mounted CS:GO editor/worldtext sheet instead of the TF font tables.
#include "cbase.h"
#include "model_types.h"
#include "precache_register.h"
#include "materialsystem/imesh.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "tier0/memdbgon.h"

PRECACHE_REGISTER_BEGIN( GLOBAL, PointWorldTextMaterial )
	PRECACHE( MATERIAL, "editor/worldtext" )
PRECACHE_REGISTER_END()

class C_PointWorldText : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_PointWorldText, C_BaseEntity );
	DECLARE_CLIENTCLASS();

	bool ShouldDraw() OVERRIDE { return !IsEffectActive( EF_NODRAW ) && m_szText[0] && m_flTextSize > 0; }

	void OnDataChanged( DataUpdateType_t type ) OVERRIDE
	{
		BaseClass::OnDataChanged( type );
		if ( type == DATA_UPDATE_CREATED )
			m_font.Init( "editor/worldtext", TEXTURE_GROUP_OTHER );
		MarkRenderHandleDirty();
	}

	void GetRenderBounds( Vector &mins, Vector &maxs ) OVERRIDE
	{
		const float extent = GlyphSize() * ( 1 + V_strlen( m_szText ) );
		mins.Init( -1, -extent, -extent );
		maxs.Init( 1, extent, extent );
	}

	int DrawModel( int flags, const RenderableInstance_t &instance ) OVERRIDE
	{
		if ( !ShouldDraw() || !m_font || m_font->IsErrorMaterial() || ( flags & STUDIO_SHADOWDEPTHTEXTURE ) )
			return 0;

		Vector right, up;
		AngleVectors( GetAbsAngles(), NULL, &right, &up );
		right *= GlyphSize();
		up *= GlyphSize();
		Vector start = GetAbsOrigin(), cursor = start;
		CMatRenderContextPtr context( materials );
		context->Bind( m_font );
		IMesh *mesh = context->GetDynamicMesh();
		CMeshBuilder builder;
		// Older recordings carry only the base render tint. An absent
		// text-specific color defaults to white and keeps that tint intact.
		const byte r = m_textColor.r * GetRenderColorR() / 255;
		const byte g = m_textColor.g * GetRenderColorG() / 255;
		const byte b = m_textColor.b * GetRenderColorB() / 255;
		const byte a = m_textColor.a * instance.m_nAlpha / 255;
		builder.Begin( mesh, MATERIAL_QUADS, V_strlen( m_szText ) );
		for ( const unsigned char *s = (const unsigned char *)m_szText; *s; ++s )
		{
			if ( *s == '\n' )
			{
				start -= up;
				cursor = start;
				continue;
			}
			// 16 cells per row, starting at ASCII space. Keep UVs inside
			// each 64px cell to avoid sampling the adjacent glyph.
			const int cell = ( *s >= 32 && *s <= 126 ? *s : '?' ) - 32;
			for ( int i = 0; i < 4; ++i )
			{
				const int x = i >= 2, y = i == 1 || i == 2;
				const Vector vertex = cursor + right * x - up * y;
				builder.Position3fv( vertex.Base() );
				builder.TexCoord2f( 0, ( ( cell % 16 ) * 64 + x * 63 + .5f ) / 1024.f,
					( ( cell / 16 ) * 64 + y * 63 + .5f ) / 1024.f );
				builder.Color4ub( r, g, b, a );
				builder.AdvanceVertex();
			}
			cursor += right;
		}
		builder.End();
		mesh->Draw();
		return 1;
	}

private:
	float GlyphSize() const { return clamp( m_flTextSize, 0.f, 1024.f ); }
	CMaterialReference m_font;
	char m_szText[MAX_PATH] = {};
	float m_flTextSize = 0;
	color32 m_textColor = { 255, 255, 255, 255 };
};

IMPLEMENT_CLIENTCLASS_DT( C_PointWorldText, DT_PointWorldText, CPointWorldText )
	RecvPropString( RECVINFO( m_szText ) ),
	RecvPropFloat( RECVINFO( m_flTextSize ) ),
	RecvPropInt( RECVINFO( m_textColor ) ),
END_RECV_TABLE()
