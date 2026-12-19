#include "rkhud_radar.h"
#include "rkhud_scoreboard.h"
#include "cbase.h"
#include "c_cs_player.h"
#include "c_playerresource.h"
#include "filesystem.h"
#include "legacy_ui.h"
#include "view_scene.h"
#include "tier1/keyvalues.h"
#include <tier0/valve_minmax_off.h>
#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"
#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core/Geometry.h"
#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core/GeometryUtilities.h"
#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core/Texture.h"

extern ConVar cl_hud_radar_scale;
extern ConVar cl_radar_square_with_scoreboard;
extern ConVar rocket_hud_radar_info_linger_time;

// The original convars live in Scaleform, which is excluded from this client.
static ConVar rotateMap( "cl_radar_rotate", "1", FCVAR_ARCHIVE, "Rotate the overview with the view" );
static ConVar mapScale( "cl_radar_scale", "0.7", FCVAR_ARCHIVE, "Radar zoom", true, 0.25f, true, 1.f );
static ConVar centered( "cl_radar_always_centered", "1", FCVAR_ARCHIVE, "Keep the player in the middle of the radar" );

namespace
{
using Point = Rml::Vector2f;
using Tint = Rml::Colourb;

Point Rotate( Point v, float radians )
{
    float c = cosf( radians ), s = sinf( radians );
    return Point( c*v.x - s*v.y, s*v.x + c*v.y );
}

static ConVar cl_ping_fade_deadzone( "cl_ping_fade_deadzone", "60", FCVAR_ARCHIVE,
    "Distance from the crosshair over which a ping is invisible.", true, 0, false, 0 );
static ConVar cl_ping_fade_distance( "cl_ping_fade_distance", "300", FCVAR_ARCHIVE,
    "Distance from the crosshair over which a ping fades.", true, 1, false, 0 );

// A sibling of the overview so map rotation, zoom and clipping do not affect
// the world-space marker. Batch all diamonds into one untextured draw.
class WorldPings final : public Rml::Element
{
public:
    explicit WorldPings( RkHudRadar *owner ) : Element( "worldpings" ), hud( owner ) {}

private:
    void Release() override { delete this; }

    void Diamond( Point center, float radius, Tint tint )
    {
        auto &vertices = mesh.GetVertices();
        auto &indices = mesh.GetIndices();
        const int first = int( vertices.size() );
        for( Point corner : { Point( 0, -1 ), Point( 1, 0 ), Point( 0, 1 ), Point( -1, 0 ) } )
        {
            Rml::Vertex v;
            v.position = center + corner * radius;
            v.colour = tint;
            v.tex_coord = Point( 0, 0 );
            vertices.push_back( v );
        }
        for( int i : { 0, 1, 2, 0, 2, 3 } )
            indices.push_back( first + i );
    }

    void OnRender() override
    {
        C_CSPlayer *viewer = GetHudPlayer();
        if( !viewer || RkHudScoreboard::IsShowingTable() )
            return;
        const auto size = GetContext()->GetDimensions();
        if( size.y <= 0 )
            return;
        const float scale = size.y / 1080.f;
        const Point center( size.x * .5f, size.y * .5f );
        mesh.Release( true );
        for( int slot = 0; slot < MAX_PLAYERS; ++slot )
        {
            auto &ping = hud->m_pings[slot];
            Vector world, screen;
            const float opacity = ping.Resolve( viewer->GetTeamNumber(), world );
            if( opacity <= 0 || ScreenTransform( world, screen ) || !screen.IsValid() ||
                fabsf( screen.x ) > 1.f || fabsf( screen.y ) > 1.f )
                continue;
            const Point delta( screen.x * center.x, -screen.y * center.y );
            const float distance = delta.Magnitude() / scale - cl_ping_fade_deadzone.GetFloat();
            const int alpha = int( 255 * opacity * clamp( distance / cl_ping_fade_distance.GetFloat(), 0.f, 1.f ) );
            if( alpha <= 0 )
                continue;
            const Tint color = ping.urgent ? Tint( 255, 75, 45, alpha ) : Tint( 255, 210, 60, alpha );
            const float radius = ( ping.urgent ? 21.f : 17.f ) * scale;
            const Point at = center + delta - Point( 0, radius );
            Diamond( at, radius, Tint( 15, 15, 15, alpha ) );
            Diamond( at, radius * .88f, color );
            Diamond( at, radius * .58f, Tint( 28, 28, 28, alpha ) );
            Diamond( at, radius * .24f, color );
            if( ping.icon[0] )
            {
                // Inventory silhouettes are centered on a 300 x 96 canvas.
                const Point extent( 100.f * scale, 32.f * scale );
                const Point origin = at - Point( extent.x * .5f, radius + 3.f * scale + extent.y );
                auto &texture = icons[slot];
                if( texture.GetSource() != ping.icon )
                    texture.Set( ping.icon );
                sprite.SetTexture( &texture );
                auto &v = sprite.GetVertices();
                auto &i = sprite.GetIndices();
                v.resize( 8 );
                i.resize( 12 );
                Rml::GeometryUtilities::GenerateQuad( v.data(), i.data(), origin + Point( scale, scale ),
                    extent, Tint( 0, 0, 0, alpha ) );
                Rml::GeometryUtilities::GenerateQuad( v.data()+4, i.data()+6, origin, extent, color, 4 );
                sprite.Render( Point( 0, 0 ) );
            }
        }
        if( !mesh.GetIndices().empty() )
            mesh.Render( Point( 0, 0 ) );
    }

    RkHudRadar *hud;
    Rml::Geometry mesh{this};
    Rml::Texture icons[MAX_PLAYERS];
    Rml::Geometry sprite{this};
};

class Overview final : public Rml::Element
{
public:
    Overview( RkHudRadar *owner ) : Element( "overview" ), hud( owner ) {}

    bool Load( Rml::ElementDocument *doc )
    {
        const char *level = engine->GetLevelNameShort();
        if( !level || !*level || V_strstr( level, ".." ) || strchr( level, '/' ) || strchr( level, '\\' ) )
            return false;
        const Rml::String prefix = Rml::String( "panorama/map_" ) + level;
        KeyValues::AutoDelete kv( "overview" );
        Rml::String file = Rml::String( "resource/overviews/" ) + level + ".txt";
        if( !kv->LoadFromFile( g_pFullFileSystem, file.c_str(), "GAME" ) )
            return false;
        origin = Point( kv->GetFloat( "pos_x" ), kv->GetFloat( "pos_y" ) );
        units = kv->GetFloat( "scale" ) * 1024;
        if( units <= 0 || !LoadMap( map, prefix + ".tga" ) )
            return false;
        if( kv->FindKey( "verticalsections/lower" ) && LoadMap( lower, prefix + "_lower.tga" ) )
            split = kv->GetFloat( "verticalsections/lower/AltitudeMax" );
        sites[0] = Point( kv->GetFloat( "bombA_x" ), kv->GetFloat( "bombA_y" ) );
        sites[1] = Point( kv->GetFloat( "bombB_x" ), kv->GetFloat( "bombB_y" ) );
        icons.Set( "panorama/radar_icons.tga" );
        markers.SetTexture( &icons );
        auto *location = doc->GetElementById( "location" );
        if( location )
            label = static_cast<Rml::ElementText*>( location->AppendChild( doc->CreateElement( "#text" ) ) );
        return true;
    }

private:
    void Release() override { delete this; }

    static bool LoadMap( Rml::Texture &texture, const Rml::String &path )
    {
        const unsigned bytes = g_pFullFileSystem->Size( ("rocketui/" + path).c_str(), "GAME" );
        if( bytes < 1024 * 1024 * 4 + 18 )
            return false;
        texture.Set( path );
        return true;
    }

    Point UV( float x, float y ) const
    {
        return Point( (x - origin.x) / units, (origin.y - y) / units );
    }

    // Atlas cell order matches tools/panorama/radar.py. All markers share one draw.
    void Icon( int cell, Point at, float width, Tint tint, float angle = 0 )
    {
        auto &vertices = markers.GetVertices();
        auto &indices = markers.GetIndices();
        const int first = (int)vertices.size();
        for( int j = 0; j < 4; ++j )
        {
            const float x = (j == 1 || j == 2) ? 1 : 0, y = j >= 2 ? 1 : 0;
            Rml::Vertex v;
            v.position = at + Rotate( Point( x - .5f, y - .5f ) * width, angle );
            v.colour = tint;
            v.tex_coord = Point( (cell + x) / 8, y );
            vertices.push_back( v );
        }
        for( int i : { 0, 1, 2, 0, 2, 3 } )
            indices.push_back( first + i );
    }

    void OnRender() override
    {
        C_CSPlayer *player = GetHudPlayer();
        if( !player || !g_PR )
            return;
        auto *parent = GetParentNode();
        const float r = parent->GetClientWidth() * .5f;
        if( r <= 1 )
            return;
        const Point offset = parent->GetAbsoluteOffset().Round(), mid( r, r );
        const Vector pos = player->GetAbsOrigin();
        const float yaw = DEG2RAD( player->EyeAngles().y - 90.f );
        const bool square = parent->GetParentNode()->IsClassSet( "square" );
        const float angle = !square && rotateMap.GetBool() ? yaw : 0;
        const float span = square ? 1.f : .25f / mapScale.GetFloat();
        Point self = UV( pos.x, pos.y ), center = self;
        if( square )
            center = Point( .5f, .5f );
        else if( !centered.GetBool() )
        {
            const float limit = span * .3f;
            center.x = clamp( self.x, limit, 1.f - limit );
            center.y = clamp( self.y, limit, 1.f - limit );
        }
        auto screen = [&]( Point uv ) { return Rotate( uv - center, angle ) * (2*r / span); };
        if( label && place != player->GetLastKnownPlaceName() )
        {
            place = player->GetLastKnownPlaceName();
            const wchar_t *localized = g_pVGuiLocalize->Find( place.c_str() );
            char text[256];
            if( localized )
                V_UnicodeToUTF8( localized, text, sizeof(text) );
            label->SetText( localized ? text : place );
        }

        // Square mode shows the entire north-up map. Both shapes share the
        // same inverse transform for UVs and forward transform for markers.
        floorMesh.Release( true );
        floorMesh.SetTexture( pos.z < split ? &lower : &map );
        auto &vertices = floorMesh.GetVertices();
        auto &indices = floorMesh.GetIndices();
        const Point corners[] = { { -1,-1 }, { 1,-1 }, { 1,1 }, { -1,1 } };
        const int segments = square ? 4 : 72;
        for( int j = 0; j <= segments; ++j )
        {
            Point delta( 0, 0 );
            if( j )
                delta = square ? corners[j-1] : Rotate( Point( 1, 0 ), (j-1) * (2.f*M_PI / segments) );
            Rml::Vertex v;
            v.position = mid + delta*r;
            v.tex_coord = center + Rotate( delta, -angle ) * (span*.5f);
            v.colour = Tint( 255, 255, 255, 195 );
            vertices.push_back( v );
            if( j )
            {
                indices.push_back( 0 );
                indices.push_back( j );
                indices.push_back( j == segments ? 1 : j + 1 );
            }
        }
        floorMesh.Render( offset );

        auto distanceToCenter = [square]( Point d ) {
            return square ? MAX( fabsf( d.x ), fabsf( d.y ) ) : d.Magnitude();
        };
        markers.Release( true );
        for( int i = 0; i < 2; ++i )
        {
            Point delta = screen( sites[i] );
            if( sites[i].x > 0 && distanceToCenter( delta ) < r*.91f )
                Icon( 4+i, mid + delta, r*.22f, Tint( 255, 220, 100, 240 ) );
        }
        for( int i = 1; i <= gpGlobals->maxClients && i <= MAX_PLAYERS; ++i )
        {
            if( i == player->entindex() || !g_PR->IsConnected( i ) || !g_PR->IsAlive( i ) )
                continue;
            const bool ally = player->GetTeamNumber() == g_PR->GetTeam( i );
            const auto &packet = hud->m_spottedPlayers[i-1];
            C_BasePlayer *other = UTIL_PlayerByIndex( i );
            Point uv;
            if( other && !other->IsDormant() && (ally || other->IsSpotted()) )
            {
                const Vector &world = other->GetAbsOrigin();
                uv = UV( world.x, world.y );
            }
            else
            {
                const float age = gpGlobals->curtime - packet.timelastSpotted;
                if( packet.entId != i || age < 0 || age > rocket_hud_radar_info_linger_time.GetFloat() )
                    continue;
                uv = UV( packet.originX, packet.originY );
            }
            Point delta = screen( uv );
            float distance = distanceToCenter( delta );
            bool outside = distance > r*.92f;
            if( outside )
                delta *= r*.92f / distance;
            Tint tint = ally ? Tint( 114, 202, 255, 255 ) : Tint( 255, 82, 68, 255 );
            Icon( (outside ? 6 : 0) + !ally, mid + delta, r*.15f, tint,
                  outside ? atan2f( delta.y, delta.x ) + M_PI*.5f : 0 );
        }
        for( auto &ping : hud->m_pings )
        {
            Vector world;
            const float opacity = ping.Resolve( player->GetTeamNumber(), world );
            if( opacity <= 0 )
                continue;
            Point delta = screen( UV( world.x, world.y ) );
            const float dist = distanceToCenter( delta );
            if( dist > r*.90f )
                delta *= r*.90f / dist;
            const int alpha = int( 255 * opacity );
            const Tint color = ping.urgent ? Tint( 255, 75, 45, alpha ) : Tint( 255, 210, 60, alpha );
            Icon( 0, mid + delta, r * ( ping.urgent ? .22f : .17f ), color );
        }
        const Point at = mid + screen( self );
        const float direction = angle - yaw;
        const float cone = square ? .42f*r : 1.05f*r;
        Icon( 3, at + Rotate( Point( 0, -cone*.25f ), direction ), cone, Tint(255,255,255,160), direction );
        Icon( 2, at, r*.19f, Tint(255,255,255,255), direction );
        markers.Render( offset );
    }

    Rml::String place;
    RkHudRadar *hud;
    Rml::ElementText *label = nullptr;
    Rml::Texture map, lower, icons;
    Rml::Geometry floorMesh{this}, markers{this};
    Point origin, sites[2];
    float units = 1, split = -FLT_MAX;
};

LegacyUI::Overlay radar;
bool loaded;
bool wasSquare;
}

void RkHudRadar::CloseOverview()
{
    radar.Close();
    loaded = false;
    wasSquare = false;
}

bool RkHudRadar::ShowOverview( bool visible )
{
    bool opening = radar.document == nullptr;
    const float size = LegacyUI::Size() * cl_hud_radar_scale.GetFloat();
    if( !radar.Sync( "hudradar", visible, false, size ) )
        return false;
    if( opening )
    {
        auto *parent = radar.document->GetElementById( "overview" );
        Rml::ElementPtr ptr( new Overview( this ) );
        loaded = parent && static_cast<Overview*>( ptr.get() )->Load( radar.document );
        if( loaded )
        {
            parent->AppendChild( std::move( ptr ) );
            radar.document->AppendChild( Rml::ElementPtr( new WorldPings( this ) ) );
        }
        else
            radar.document->Hide();
        wasSquare = false;
    }
    if( !loaded )
    {
        radar.document->Hide();
        return false;
    }
    const bool square = cl_radar_square_with_scoreboard.GetBool() && RkHudScoreboard::IsShowingTable();
    if( square != wasSquare )
    {
        radar.document->GetElementById( "hudradar" )->SetClass( "square", square );
        wasSquare = square;
    }
    return true;
}
