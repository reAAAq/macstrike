#include "cbase.h"
#include "c_cs_player.h"
#include "c_cs_playerresource.h"
#include "filesystem.h"
#include "cs_gamerules.h"
#include "cs_weapon_parse.h"
#include "legacy_ui.h"
#include "rkhud_teammenu.h"
#include "rkhud_pausemenu.h"
#include "materialsystem/imaterialsystem.h"
#include "rkhud_loadingscreen.h"
#include "source_panorama.h"
#include "materialsystem/materialsystem_config.h"
#include "tier0/icommandline.h"

static ConVar cl_panorama_source( "cl_panorama_source", "1", FCVAR_CLIENTDLL,
    "Use installed 2023 XML/CSS/JS for supported menus" );

static ConVar cl_panorama_background( "cl_panorama_background", "de_dust2", FCVAR_CLIENTDLL | FCVAR_ARCHIVE,
    "Map image used for the local main menu" );

namespace SourcePanorama
{
static bool configDirty;

// Only numeric, local settings. Never forward a panel-supplied console command.
static const SettingRange options[] = {
    { "sensitivity", .05f, 8 }, { "zoom_sensitivity_ratio_mouse", .1f, 1.5f },
    { "m_rawinput", 0, 1 }, { "option_duck_method", 0, 1 }, { "option_speed_method", 0, 1 },
    { "m_pitch", -.022f, .022f }, { "m_customaccel", 0, 3 },
    { "voice_enable", 0, 1 }, { "voice_positional", 0, 1 }, { "voice_caster_scale", 0, 1 },
    { "snd_musicvolume_multiplier_inoverlay", 0, 1 }, { "snd_mute_mvp_music_live_players", 0, 1 },
    { "snd_dzmusic_volume", 0, .6f },
    { "joystick_force_disabled_set_from_options", 0, 1 }, { "joy_inverty", 0, 1 },
    { "joy_movement_stick", 0, 2 }, { "joy_yawsensitivity", -3.5f, -.1f },
    { "joy_pitchsensitivity", -3.5f, -.1f }, { "zoom_sensitivity_ratio_joystick", .1f, 1 },
    { "volume", 0, 1 }, { "voice_scale", 0, 1 }, { "snd_menumusic_volume", 0, 1 },
    { "snd_roundstart_volume", 0, 1 }, { "snd_roundend_volume", 0, 1 }, { "snd_mvp_volume", 0, 1 },
    { "snd_mapobjective_volume", 0, 1 }, { "snd_tensecondwarning_volume", 0, 1 },
    { "snd_deathcamera_volume", 0, 1 }, { "snd_mute_losefocus", 0, 1 },
    { "gameinstructor_enable", 0, 1 }, { "con_enable", 0, 1 }, { "cl_hud_color", 0, 11 },
    { "safezonex", .85f, 1 }, { "safezoney", .85f, 1 },
    { "hud_scaling", .5f, .95f }, { "cl_hud_background_alpha", 0, 1 },
    { "cl_hud_healthammo_style", 0, 1 }, { "cl_hud_bomb_under_radar", 0, 1 },
    { "cl_hud_playercount_pos", 0, 1 }, { "cl_hud_playercount_showcount", 0, 1 },
    { "cl_hide_avatar_images", 0, 2 }, { "cl_sanitize_player_names", 0, 1 },
    { "cl_show_clan_in_death_notice", 0, 1 }, { "spec_usenumberkeys_nobinds", 0, 1 },
    { "cl_obs_interp_enable", 0, 1 }, { "viewmodel_presetpos", 1, 3 },
    { "cl_radar_square_with_scoreboard", 0, 1 },
    { "cl_radar_scale", .4f, 1 }, { "cl_hud_radar_scale", .8f, 1.3f },
    { "cl_radar_rotate", 0, 1 }, { "cl_radar_always_centered", 0, 1 },
    { "cl_crosshaircolor", 0, 5 },
    { "cl_crosshair_dynamic_splitdist", 0, 16 },
    { "cl_crosshair_dynamic_splitalpha_innermod", 0, 1 },
    { "cl_crosshair_dynamic_splitalpha_outermod", .3f, 1 },
    { "cl_crosshair_dynamic_maxdist_splitratio", 0, 1 },
    { "cl_crosshairstyle", 0, 5 }, { "cl_crosshairdot", 0, 1 },
    { "cl_crosshair_drawoutline", 0, 1 }, { "cl_crosshair_outlinethickness", .1f, 3 },
    { "cl_crosshairusealpha", 0, 1 }, { "cl_crosshairgap_useweaponvalue", 0, 1 },
    { "cl_crosshairsize", 0, 10 }, { "cl_crosshairgap", -5, 5 },
    { "cl_crosshairthickness", 0, 6 }, { "cl_crosshairalpha", 0, 255 },
    { "cl_crosshaircolor_r", 0, 255 }, { "cl_crosshaircolor_g", 0, 255 }, { "cl_crosshaircolor_b", 0, 255 }
};

// Video edits stay in the document until the packaged Apply button is used.
// The first three presets run ConfigureCurrentSystemLevel() and can reset
// mat_picmip and filtering. Apply explicit overrides after the last preset.
const SettingRange videoOptions[] = {
    { "gpu_mem_level", 0, 3 }, { "cpu_level", 0, 3 }, { "gpu_level", 0, 3 },
    { "csm_quality_level", 0, 3 }, { "mat_queue_mode", -1, 0 }, { "mat_picmip", -1, 4 },
    { "mat_forceaniso", 0, 16 }, { "mat_antialias", 0, 8 },
    { "mat_monitorgamma", 1.6f, 2.6f }, { "cl_showfps", 0, 1 },
    { "r_player_visibility_mode", 0, 1 }, { "mat_texturestreaming", 0, 1 },
    { "mat_enable_uber_shaders", -1, 1 }
};

static bool VideoValueAllowed( const SettingRange &opt, float value )
{
    if( !( value >= opt.low && value <= opt.high ) ) return false;
    if( !V_strcmp( opt.name, "mat_monitorgamma" ) ) return true;
    if( value != (int)value ) return false;
    if( !V_strcmp( opt.name, "mat_antialias" ) )
        return value == 0 || value == 4 || value == 8;
    if( !V_strcmp( opt.name, "mat_forceaniso" ) )
        return value == 0 || value == 1 || value == 2 || value == 4 || value == 8 || value == 16;
    return true;
}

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

// Query only the actions shown in keyboard and controller settings. Never send the
// contents of a config file or arbitrary command bindings to the view.
static void ReadKeyboardSettings()
{
    static const char *const actions[] = {
        "show_loadout_toggle", "+forward", "+back", "+moveleft", "+moveright",
        "+speed", "+jump", "+duck", "+use", "+attack", "+attack2", "+reload",
        "+quickinv", "invprev", "invnext", "lastinv", "drop", "+lookatweapon",
        "buymenu", "autobuy", "rebuy", "slot1", "slot2", "slot3", "slot4",
        "slot5", "slot6", "slot7", "slot8", "slot9", "slot10", "slot11",
        "slot12", "slot13", "+spray_menu", "+showscores", "+cl_show_team_equipment",
        "callvote", "teammenu", "toggleconsole", "player_ping", "radio", "radio1",
        "radio2", "radio3", "messagemode2", "messagemode", "+voicerecord",
        "clutch_mode_toggle", "+radialradio", "+radialradio2", "+radialradio3",
        "invnextnongrenade", "invnextitem", "togglescores", "+lookspin",
        "gamepadslot2", "gamepadslot3", "gamepadslot4", "gamepadslot5", "gamepadslot6"
    };
    KeyBinding keys[ARRAYSIZE( actions )];
    int count = 0;
    for( const char *action : actions )
    {
        auto &entry = keys[count++];
        entry.action = action;
        const char *key = engine->Key_LookupBindingEx( action, -1, 0, BINDINGLOOKUP_KEYBOARD_ONLY );
        V_strncpy( entry.key, key ? key : "-", sizeof( entry.key ) );
        const char *pad = engine->Key_LookupBindingEx( action, -1, 0, BINDINGLOOKUP_JOYSTICK_ONLY );
        V_strncpy( entry.joystick, pad ? pad : "-", sizeof( entry.joystick ) );
    }
    UpdateBindings( keys, count );
}

static int Cvar( const char *name )
{
    ConVar *var = cvar->FindVar( name );
    return var ? var->GetInt() : 0;
}

void ReadWeaponStats( State &state )
{
    const auto *factor = cvar->FindVar( "cash_player_killed_enemy_factor" );
    const int base = Cvar( "cash_player_killed_enemy_default" );
    const bool awards = Cvar( "mp_playercashawards" ) && factor && base > 0;
    for( int i = 0; i < state.itemCount; ++i )
    {
        auto &item = state.items[i];
        const auto *info = GetWeaponInfo( AliasToWeaponID( item.gun ) );
        if( !info || !IsGunWeapon( info->GetWeaponType() ) ) continue;
        // Match weapon initialization. Legacy script fields alone do not
        // carry reserve ammo for schema-backed weapons.
        char name[80];
        V_snprintf( name, sizeof( name ), "weapon_%s", item.gun );
        CEconItemView view;
        const auto *def = GetItemSchema()->GetItemDefinitionByName( name );
        if( def )
            view.Init( def->GetDefinitionIndex(), AE_USE_SCRIPT_VALUE, AE_USE_SCRIPT_VALUE, 0 );
        const auto *weapon = def ? &view : nullptr;
        item.clip = info->GetPrimaryClipSize( weapon );
        item.reserve = info->GetPrimaryReserveAmmoMax( weapon );
        item.damage = info->GetDamage( weapon );
        item.cycleTime = info->GetCycleTime( weapon );
        item.armorRatio = info->GetArmorRatio( weapon );
        if( awards )
        {
            item.reward = RoundFloatToInt( info->GetKillAward( weapon ) * factor->GetFloat() );
            item.rewardPercent = RoundFloatToInt( 100.f * info->GetKillAward( weapon ) / base );
        }
    }
}

static void ReadSettings( State &state )
{
    // Desktop fullscreen may use a render size smaller than the panel.
    V_strncpy( state.background, cl_panorama_background.GetString(), sizeof( state.background ) );
    engine->GetScreenSize( state.width, state.height );
    const auto &video = materials->GetCurrentConfigForVideoCard();
    const bool desktop = video.NoWindowBorder() ||
        ( CommandLine()->FindParm( "-noexclusivefs" ) && !CommandLine()->FindParm( "-exclusivefs" ) );
    state.displayMode = video.Windowed() ? 0 : ( desktop ? 2 : 1 );
    state.samples = video.m_nAASamples;
    state.filtering = Cvar( "mat_forceaniso" );
    state.vsync = video.WaitForVSync() ? ( video.m_bWantTripleBuffered ? 2 : 1 ) : 0;
    state.tv = video.m_bGammaTVEnabled;
    state.motionBlur = video.MotionBlur();
    // These are the renderer's active levels. Their restart variants
    // and "auto" choices belong to the video configuration UI.
    state.shadows = Cvar( "csm_quality_level" );
    state.textureDetail = Cvar( "gpu_mem_level" );
    state.effects = Cvar( "cpu_level" );
    state.shaders = Cvar( "gpu_level" );
    state.queueMode = Cvar( "mat_queue_mode" );
    state.fxaa = Cvar( "mat_software_aa_strength" ) > 0;
    static_assert( ARRAYSIZE( videoOptions ) <= ARRAYSIZE( state.video ), "Too many video settings" );
    for( const auto &opt : videoOptions )
    {
        if( CommandLine()->FindParm( "-gl" ) && ( !V_strcmp( opt.name, "r_player_visibility_mode" ) ||
            !V_strcmp( opt.name, "mat_enable_uber_shaders" ) ) )
            continue;
        if( auto *v = cvar->FindVar( opt.name ) )
            state.video[state.numVideo++] = { opt.name, v->GetFloat(),
                clamp( (float)V_atof( v->GetDefault() ), opt.low, opt.high ) };
    }
    static_assert( ARRAYSIZE( options ) <= ARRAYSIZE( state.settings ), "Too many menu settings" );
    for( const auto &opt : options )
    {
        if( auto *v = cvar->FindVar( opt.name ) )
            state.settings[state.numSettings++] = { opt.name, v->GetFloat(),
                clamp( (float)V_atof( v->GetDefault() ), opt.low, opt.high ) };
    }
}

bool Enabled()
{
    return cl_panorama_source.GetBool() && LegacyUI::Enabled() &&
        g_pFullFileSystem->FileExists( "rocketui/legacy/index.html", "GAME" );
}

void ReadRoster( Roster &state )
{
    state.local = engine->GetLocalPlayer();
    if( auto *local = C_CSPlayer::GetLocalCSPlayer() )
    {
        state.team = local->GetTeamNumber();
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
}

bool Show( Page page, const char *level )
{
    if( !Enabled() )
        return false;
    // The engine rebuilds its main menu while starting a listen server.
    // Leave the loading document in front until it signals that the level is ready.
    if( page == Home && Current() == Loading ) return true;
    State state{};
    state.page = page;
    engine->GetUILanguage( state.language, sizeof( state.language ) );
    V_strncpy( state.game, engine->GetGameDirectory(), sizeof( state.game ) );
    CUtlVector<unsigned char> frame;
    if( page == Home || page == PauseMenu )
    {
        ReadSettings( state );
        if( page == PauseMenu )
        {
            V_strncpy( state.map, engine->GetLevelNameShort(), sizeof( state.map ) );
            // CSGOBackbufferImagePanel is a snapshot. Read the last frame
            // once on entry, never while rendering the normal game HUD.
            if( state.width > 0 && state.height > 0 && state.width <= 8192 && state.height <= 8192 )
            {
                frame.SetCount( state.width * state.height * 3 );
                V_memset( frame.Base(), 0, frame.Count() );
                CMatRenderContextPtr context( materials );
                context->ReadPixels( 0, 0, state.width, state.height, frame.Base(), IMAGE_FORMAT_RGB888 );
                state.backbuffer = frame.Base();
            }
        }
    }
    else if( page == Loading )
    {
        V_FileBase( level && *level ? level : engine->GetLevelNameShort(), state.map, sizeof( state.map ) );
        state.gameType = Cvar( "game_type" );
        state.gameMode = Cvar( "game_mode" );
        state.roundTime = Cvar( "mp_roundtime" );
        state.fragLimit = Cvar( "mp_fraglimit" );
        state.maxRounds = Cvar( "mp_maxrounds" );
    }
    else
    {
        V_strncpy( state.map, engine->GetLevelNameShort(), sizeof( state.map ) );
        ReadRoster( state );
        state.seconds = TeamSeconds( C_CSPlayer::GetLocalCSPlayer() );
        if( page == Buy )
        {
            Binding( "autobuy", state.autobuy );
            Binding( "rebuy", state.rebuy );
            Binding( "cancelselect", state.cancel );
            BuyState( state );
        }
    }
    return Present( state );
}

void Hide( Page page ) { Dismiss( page ); }

// A change in MSAA can recreate render targets, whose initialization
// runs ConfigureCurrentSystemLevel again. Finish the explicit mip override
// after the renderer processes the mode change, before replying to refresh.
static int pendingMip = -2;

void Frame()
{
    if( pendingMip >= -1 )
    {
        auto *mip = cvar->FindVar( "mat_picmip" );
        if( mip && mip->GetInt() != pendingMip )
        {
            mip->SetValue( pendingMip );
            engine->ClientCmd_Unrestricted( "mat_savechanges" );
        }
        pendingMip = -2;
    }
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
            BuyAction( a.value );
        else if( !V_strcmp( a.type, "autobuy" ) ) engine->ExecuteClientCmd( "autobuy" );
        else if( !V_strcmp( a.type, "rebuy" ) ) engine->ExecuteClientCmd( "rebuy" );
        else if( !V_strcmp( a.type, "close" ) ) engine->ExecuteClientCmd( "buymenu 0" );
    }
    else if( a.page == Home || a.page == PauseMenu )
    {
        if( a.page == PauseMenu && ( !V_strcmp( a.type, "pause" ) || !V_strcmp( a.type, "close" ) ) )
        {
            // The offline overlay may only leave the menu, switch teams or
            // disconnect. It cannot quit the process or launch a new map.
            RocketPauseMenuDocument::ShowPanel( false );
            if( !V_strcmp( a.value, "teams" ) )
                RocketTeamMenuDocument::ShowPanel( true );
            else if( !V_strcmp( a.value, "disconnect" ) )
                engine->ClientCmd_Unrestricted( "disconnect" );
        }
        else if( !V_strcmp( a.type, "bindings" ) )
            ReadKeyboardSettings();
        else if( !V_strcmp( a.type, "refresh" ) )
        {
            State current{};
            current.page = a.page;
            ReadSettings( current );
            UpdateSettings( current, V_atoi( a.value ) );
        }
        else if( !V_strcmp( a.type, "save" ) )
        {
            // The packaged script requests a write on every tab switch.
            // Just browsing the menus should leave config.cfg alone.
            if( configDirty )
            {
                configDirty = false;
                engine->ClientCmd_Unrestricted( "host_writeconfig" );
            }
        }
        else if( !V_strcmp( a.type, "video" ) && !V_strcmp( a.value, "apply" ) )
        {
            // Validate the entire edit before touching any live setting.
            for( int i = 0; i < NumVideoOptions; ++i )
                if( a.edited[i] && !VideoValueAllowed( videoOptions[i], a.video[i] ) ) return;

            bool changed = false;
            for( int i = 0; i < NumVideoOptions; ++i )
            {
                if( !a.edited[i] ) continue;
                if( !V_strcmp( videoOptions[i].name, "mat_picmip" ) )
                {
                    pendingMip = (int)a.video[i];
                    continue;
                }
                auto *v = cvar->FindVar( videoOptions[i].name );
                if( v && v->GetFloat() != a.video[i] )
                {
                    v->SetValue( a.video[i] );
                    changed = true;
                }
            }
            if( changed ) engine->ClientCmd_Unrestricted( "mat_savechanges;host_writeconfig" );
        }
        else if( !V_strcmp( a.type, "setting" ) )
        {
            for( const auto &opt : options )
            {
                if( !V_strcmp( a.value, opt.name ) && a.number >= opt.low && a.number <= opt.high )
                {
                    if( !V_strcmp( opt.name, "m_pitch" ) && fabsf( a.number ) != .022f ) return;
                    if( !V_strcmp( opt.name, "m_customaccel" ) && a.number != 0 && a.number != 3 ) return;
                    auto *v = cvar->FindVar( opt.name );
                    if( v && v->GetFloat() != a.number )
                    {
                        v->SetValue( a.number );
                        configDirty = true;
                    }
                    return;
                }
            }
        }
        else if( !V_strcmp( a.type, "background" ) && !V_strcmp( a.value, "random" ) )
        {
            cl_panorama_background.SetValue( "random" );
            configDirty = true;
        }
        else if( ( ( a.page == Home && !V_strcmp( a.type, "map" ) ) || !V_strcmp( a.type, "background" ) ) && a.value[0] && strlen( a.value ) < 64 &&
            strspn( a.value, "abcdefghijklmnopqrstuvwxyz0123456789_" ) == strlen( a.value ) )
        {
            char buffer[256];
            V_snprintf( buffer, sizeof( buffer ), "maps/%s.bsp", a.value );
            if( !g_pFullFileSystem->FileExists( buffer, "GAME" ) ) return;
            if( !V_strcmp( a.type, "background" ) )
            {
                cl_panorama_background.SetValue( a.value );
                configDirty = true;
                return;
            }
            if( a.difficulty < 0 || a.difficulty > 5 || !( (a.gameType == 0 && a.gameMode >= 0 && a.gameMode <= 3) ||
                   (a.gameType == 1 && a.gameMode >= 0 && a.gameMode <= 2) ) )
                return;
            V_snprintf( buffer, sizeof( buffer ),
                "game_type %d;game_mode %d;game_online 0;custom_bot_difficulty %d;map %s",
                a.gameType, a.gameMode, a.difficulty, a.value );
            Dismiss( Home );
            engine->ClientCmd_Unrestricted( buffer );
        }
        else if( a.page == Home && !V_strcmp( a.type, "exit" ) && !V_strcmp( a.value, "quit" ) )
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
