#include "cbase.h"
#include "c_cs_player.h"
#include "c_cs_playerresource.h"
#include "filesystem.h"
#include "cs_gamerules.h"
#include "legacy_ui.h"
#include "rkhud_teammenu.h"
#include "rkhud_loadingscreen.h"
#include "source_panorama.h"

static ConVar cl_panorama_source( "cl_panorama_source", "1", FCVAR_CLIENTDLL,
    "Use installed 2023 XML/CSS/JS for supported menus" );

namespace SourcePanorama
{
static int TeamSeconds( C_CSPlayer *player )
{
    if( player && player->GetTeamNumber() == TEAM_UNASSIGNED && player->GetForceTeamTime() >= 0 )
        return MAX( 0, (int)ceil( player->GetForceTeamTime() - gpGlobals->curtime ) );
    return -1;
}

static void Binding( const char *command, char (&out)[32] )
{
    const char *key = engine->Key_LookupBinding( command );
    V_strncpy( out, key ? key : "-", sizeof( out ) );
}

static int Cvar( const char *name )
{
    ConVar *var = cvar->FindVar( name );
    return var ? var->GetInt() : 0;
}

bool Show( Page page, const char *level )
{
    if( !cl_panorama_source.GetBool() || !LegacyUI::Enabled() ||
        !g_pFullFileSystem->FileExists( "rocketui/legacy/index.html", "GAME" ) )
        return false;
    // The engine rebuilds its main menu while starting a listen server.
    // Leave the loading document in front until it signals that the level is ready.
    if( page == Home && Current() == Loading ) return true;
    State state{};
    state.page = page;
    engine->GetUILanguage( state.language, sizeof( state.language ) );
    V_strncpy( state.game, engine->GetGameDirectory(), sizeof( state.game ) );
    if( page == Loading )
    {
        V_FileBase( level && *level ? level : engine->GetLevelNameShort(), state.map, sizeof( state.map ) );
        state.gameType = Cvar( "game_type" );
        state.gameMode = Cvar( "game_mode" );
        state.roundTime = Cvar( "mp_roundtime" );
        state.fragLimit = Cvar( "mp_fraglimit" );
        state.maxRounds = Cvar( "mp_maxrounds" );
    }
    else if( page != Home )
    {
        V_strncpy( state.map, engine->GetLevelNameShort(), sizeof( state.map ) );
        state.local = engine->GetLocalPlayer();
        if( auto *local = C_CSPlayer::GetLocalCSPlayer() )
        {
            state.team = local->GetTeamNumber();
            state.seconds = TeamSeconds( local );
        }
        if( auto *gr = GetCSResources() )
        {
            for( int i = 1; i <= gpGlobals->maxClients && state.count < ARRAYSIZE( state.players ); ++i )
            {
                if( !gr->IsConnected( i ) ) continue;
                auto &p = state.players[state.count++];
                p.id = i;
                p.team = gr->GetTeam( i );
                p.bot = gr->IsFakePlayer( i );
                V_strncpy( p.name, gr->GetPlayerName( i ), sizeof( p.name ) );
            }
        }
        if( page == Buy )
        {
            Binding( "autobuy", state.autobuy );
            Binding( "rebuy", state.rebuy );
            Binding( "cancelselect", state.cancel );
            Binding( "+speed", state.donate );
            BuyState( state );
        }
    }
    return Present( state );
}

void Hide( Page page ) { Dismiss( page ); }

void Frame()
{
    Page page = Current();
    if( page == None ) return;
    if( (page == Teams || page == Buy) && engine->IsInGame() )
    {
        auto *player = C_CSPlayer::GetLocalCSPlayer();
        if( page == Teams ) Update( TeamSeconds( player ), 0 );
        else if( player && CSGameRules() )
        {
            const float remaining = CSGameRules()->GetBuyTimeLength() -
                MAX( 0.f, CSGameRules()->GetRoundElapsedTime() );
            Update( MAX( 0, (int)ceil( remaining ) ), player->GetAccount() );
        }
    }
    Action a{};
    if( !Poll( a ) ) return;
    Msg( "[Panorama] %s %s\n", a.type, a.value );
    if( a.page == Loading && !V_strcmp( a.type, "close" ) )
    {
        if( RocketLoadingScreenDocument::IsVisible() && engine->IsInGame() )
            RocketLoadingScreenDocument::ShowPanel( false );
    }
    else if( a.page == Teams )
    {
        if( !V_strcmp( a.type, "join" ) && strlen( a.value ) == 1 && a.value[0] >= '0' && a.value[0] <= '3' )
        {
            char cmd[24];
            V_snprintf( cmd, sizeof( cmd ), "jointeam %c 1", a.value[0] );
            RocketTeamMenuDocument::ShowPanel( false );
            engine->ExecuteClientCmd( cmd );
        }
        else if( !V_strcmp( a.type, "close" ) )
            RocketTeamMenuDocument::ShowPanel( false );
    }
    else if( a.page == Buy )
    {
        if( !V_strcmp( a.type, "buy" ) )
        {
            int code = V_atoi( a.value );
            if( code >= 0 && code < 60 ) BuyAction( code / 10, code % 10 );
        }
        if( !V_strcmp( a.type, "close" ) ) engine->ExecuteClientCmd( "buymenu 0" );
    }
    else if( a.page == Home )
    {
        if( !V_strcmp( a.type, "map" ) && a.value[0] && strlen( a.value ) < 64 &&
            strspn( a.value, "abcdefghijklmnopqrstuvwxyz0123456789_" ) == strlen( a.value ) )
        {
            // Only local modes with installed single-map groups are offered.
            if( a.difficulty < 0 || a.difficulty > 5 || !( (a.gameType == 0 && a.gameMode >= 0 && a.gameMode <= 3) ||
                   (a.gameType == 1 && a.gameMode >= 0 && a.gameMode <= 2) ) )
                return;
            char buffer[256];
            V_snprintf( buffer, sizeof( buffer ), "maps/%s.bsp", a.value );
            if( !g_pFullFileSystem->FileExists( buffer, "GAME" ) ) return;
            V_snprintf( buffer, sizeof( buffer ),
                "game_type %d;game_mode %d;bot_difficulty %d;bot_quota_mode fill;bot_quota %d;map %s",
                a.gameType, a.gameMode, clamp( a.difficulty - 2, 0, 3 ), a.difficulty == 0 ? 0 : 10, a.value );
            Dismiss( Home );
            engine->ClientCmd_Unrestricted( buffer );
        }
        else if( !V_strcmp( a.type, "exit" ) && !V_strcmp( a.value, "quit" ) )
            engine->ClientCmd_Unrestricted( "quit" );
    }
}
}

CON_COMMAND( pano_snapshot, "Save the current source menu as screenshots/source_<page>.tiff" )
{
    SourcePanorama::Snapshot( engine->GetGameDirectory() );
}
CON_COMMAND( pano_activate, "Activate the visible source panel at its center by XML id" )
{
    if( args.ArgC() == 2 && strlen( args[1] ) < 96 )
        SourcePanorama::Key( SourcePanorama::None, args[1], true );
}
CON_COMMAND( pano_key, "Send a Panorama key binding to the active source menu" )
{
    if( args.ArgC() == 2 && !V_strncmp( args[1], "key_", 4 ) && strlen( args[1] ) < 24 )
        SourcePanorama::Key( SourcePanorama::None, args[1] );
}
