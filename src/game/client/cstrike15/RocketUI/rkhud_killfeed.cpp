#include "rkhud_killfeed.h"

#include "cbase.h"
#include "hud_macros.h"
#include "c_cs_player.h"
#include "legacy_ui.h"
#include "c_playerresource.h"
#include "c_cs_playerresource.h"

#include <tier0/valve_minmax_off.h> // included to fix an error with min/max and rocketui

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"
#include <deque>

DECLARE_HUDELEMENT( RkHudKillfeed );

ConVar rocket_hud_killfeed_linger_time( "rocket_hud_killfeed_linger_time", "5", 0, "How long in seconds to keep each killfeed entry on screen." );

static LegacyUI::Overlay notices;

struct KillfeedEntry
{
    Rml::String attackerName, assisterName;
    bool assisted, assistedFlash, assister_ct;
    Rml::String gunName;
    Rml::String victimName;
    Rml::String icon;
    bool known, attacker_ct, victim_ct, local, smoke, blind, noscope, suicide;
    bool headshot;
    bool wallbang;
    float noticeSpawnTime;
};

// Struct layout for data-binding model.
struct KillFeedData
{
    std::deque<KillfeedEntry> entries;
} killFeedData;

void RkHudKillfeed::OnPlayerDeath( IGameEvent *event )
{
    KillfeedEntry entry{};
    int nAttacker = engine->GetPlayerForUserID( event->GetInt( "attacker" ) );
    int nVictim = engine->GetPlayerForUserID( event->GetInt( "userid" ) );

    if( !m_dataModel || !g_PR || nVictim < 1 || !g_PR->IsConnected( nVictim ) )
        return;

    extern ConVar cl_show_clan_in_death_notice;
    const auto displayName = []( int index ) {
        Rml::String result;
        if( cl_show_clan_in_death_notice.GetBool() )
        {
            if( auto *gr = GetCSResources() )
            {
                // This accessor also suppresses tags for anonymized players.
                const char *clan = gr->GetClanTag( index );
                if( clan && *clan ) result = Rml::String( clan ) + " ";
            }
        }
        return result + g_PR->GetPlayerName( index );
    };
    extern ConVar mp_display_kill_assists;
    const int nAssister = engine->GetPlayerForUserID( event->GetInt( "assister" ) );
    entry.assisted = mp_display_kill_assists.GetBool() && nAssister > 0 && nAssister != nAttacker
        && nAssister != nVictim && g_PR->IsConnected( nAssister );
    if( entry.assisted )
    {
        entry.assisterName = displayName( nAssister );
        entry.assister_ct = g_PR->GetTeam( nAssister ) == TEAM_CT;
        entry.assistedFlash = event->GetBool( "assistedflash" );
    }
    entry.victimName = displayName( nVictim );
    entry.victim_ct = g_PR->GetTeam( nVictim ) == TEAM_CT;
    const bool bomb = !V_strcmp( event->GetString( "weapon" ), "planted_c4" );
    entry.suicide = !bomb && ( nAttacker == nVictim || nAttacker < 1 || !g_PR->IsConnected( nAttacker ) );
    if( !entry.suicide && !bomb )
    {
        entry.attackerName = displayName( nAttacker );
        entry.attacker_ct = g_PR->GetTeam( nAttacker ) == TEAM_CT;
    }
    entry.local = nAttacker == engine->GetLocalPlayer() || nVictim == engine->GetLocalPlayer();
    entry.gunName = bomb ? "c4" : event->GetString( "weapon" );
    char icon[128];
    entry.known = LegacyUI::Equipment( entry.gunName.c_str(), icon, sizeof(icon) ) && !entry.suicide;
    entry.icon = icon;
    entry.smoke = event->GetBool( "thrusmoke" );
    entry.blind = event->GetBool( "attackerblind" );
    entry.noscope = event->GetBool( "noscope" );
    entry.headshot = ( event->GetInt( "headshot" ) > 0 );
    entry.wallbang = ( event->GetInt( "penetrated" ) > 0 );

    entry.noticeSpawnTime = gpGlobals->curtime;

    if( killFeedData.entries.size() >= 6 )
        killFeedData.entries.pop_front();
    killFeedData.entries.push_back( entry );

    m_dataModel.DirtyVariable( "killfeed_entries");
    m_dataModel.Update();
}

// called every frame
void RkHudKillfeed::CheckForOldEntries()
{
    if( killFeedData.entries.empty() )
        return;

    // pop off the first guy, then we're done. This gets called often enough to not matter about the rest.
    if( (gpGlobals->curtime - killFeedData.entries.front().noticeSpawnTime) > rocket_hud_killfeed_linger_time.GetFloat() )
    {
        killFeedData.entries.pop_front();
        m_dataModel.DirtyVariable( "killfeed_entries");
        m_dataModel.Update();
    }
}

static void UnloadRkKillFeed()
{
    RkHudKillfeed *pKillFeed = GET_HUDELEMENT( RkHudKillfeed );
    if( !pKillFeed )
    {
        Warning( "Couldn't grab hud killfeed to load!\n" );
        return;
    }

    // Not loaded.
    if( !pKillFeed->m_pInstance )
        return;

    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    if( hudCtx )
    {
        notices.Close();
        hudCtx->RemoveDataModel( "killfeed_model" );
        pKillFeed ->m_dataModel = nullptr;
    }
    else
    {
        Warning( "couldn't access hudctx to unload killfeed datamodel!\n" );
    }

    pKillFeed->m_pInstance->Close();
    pKillFeed->m_pInstance = nullptr;
    pKillFeed->m_bVisible = false;
}

static void LoadRkKillFeed()
{
    RkHudKillfeed *pKillFeed = GET_HUDELEMENT( RkHudKillfeed );
    if( !pKillFeed )
    {
        Warning( "Couldn't grab hud killfeed to load!\n" );
        return;
    }

    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    if( !hudCtx )
    {
        Error( "Couldn't access hudctx!\n" );
        /* Exit */
    }

    if( pKillFeed->m_pInstance || pKillFeed->m_dataModel )
    {
        Warning( "RkKillFeed already loaded, call unload first!\n" );
        return;
    }

    // Create the data binding, this will sync data between rocketui and the game.
    Rml::DataModelConstructor constructor = hudCtx->CreateDataModel( "killfeed_model" );
    if( !constructor )
    {
        Error( "Couldn't create datamodel for killfeed!\n" );
        /* Exit */
    }

    // Register KillfeedEntry struct definition
    if( auto killfeedentry_handle = constructor.RegisterStruct<KillfeedEntry>() )
    {
        killfeedentry_handle.RegisterMember( "attacker_name", &KillfeedEntry::attackerName );
        killfeedentry_handle.RegisterMember( "assisted", &KillfeedEntry::assisted );
        killfeedentry_handle.RegisterMember( "assisted_flash", &KillfeedEntry::assistedFlash );
        killfeedentry_handle.RegisterMember( "assister_name", &KillfeedEntry::assisterName );
        killfeedentry_handle.RegisterMember( "assister_ct", &KillfeedEntry::assister_ct );
        killfeedentry_handle.RegisterMember( "gun_name", &KillfeedEntry::gunName );
        killfeedentry_handle.RegisterMember( "victim_name", &KillfeedEntry::victimName );
        killfeedentry_handle.RegisterMember( "icon", &KillfeedEntry::icon );
        killfeedentry_handle.RegisterMember( "known", &KillfeedEntry::known );
        killfeedentry_handle.RegisterMember( "attacker_ct", &KillfeedEntry::attacker_ct );
        killfeedentry_handle.RegisterMember( "victim_ct", &KillfeedEntry::victim_ct );
        killfeedentry_handle.RegisterMember( "local", &KillfeedEntry::local );
        killfeedentry_handle.RegisterMember( "smoke", &KillfeedEntry::smoke );
        killfeedentry_handle.RegisterMember( "blind", &KillfeedEntry::blind );
        killfeedentry_handle.RegisterMember( "noscope", &KillfeedEntry::noscope );
        killfeedentry_handle.RegisterMember( "suicide", &KillfeedEntry::suicide );
        killfeedentry_handle.RegisterMember( "headshot", &KillfeedEntry::headshot );
        killfeedentry_handle.RegisterMember( "wallbang", &KillfeedEntry::wallbang );
    }

    // Register array-type of KillfeedEntry
    constructor.RegisterArray<std::deque<KillfeedEntry>>();

    // Bind the killfeed entry array
    constructor.Bind( "killfeed_entries", &killFeedData.entries );

    pKillFeed->m_dataModel = constructor.GetModelHandle();

    // Load document from file.
    pKillFeed->m_pInstance = RocketUI()->LoadDocumentFile( ROCKET_CONTEXT_HUD, "hud_killfeed.rml", &LoadRkKillFeed, &UnloadRkKillFeed );
    if( !pKillFeed->m_pInstance )
    {
        Error( "Couldn't create hud_killfeed document!\n" );
        /* Exit */
    }

    pKillFeed->ShowPanel( true, false );
}

RkHudKillfeed::RkHudKillfeed(const char *value) : CHudElement( value ),
                                                  m_bVisible( false ),
                                                  m_pInstance( nullptr )
{
    SetHiddenBits( /* HIDEHUD_MISCSTATUS */ 0 );
}

RkHudKillfeed::~RkHudKillfeed() noexcept
{
    StopListeningForAllEvents();

    UnloadRkKillFeed();
}

void RkHudKillfeed::LevelInit()
{
    ListenForGameEvent( "player_death" );

    LoadRkKillFeed();
}

void RkHudKillfeed::LevelShutdown()
{
    killFeedData.entries.clear();

    UnloadRkKillFeed();
}

void RkHudKillfeed::ShowPanel(bool bShow, bool force)
{
    if( !m_pInstance )
        return;

    const bool converted = notices.Sync( "huddeathnotice", bShow );
    const bool base = bShow && !converted;
    if( base != m_bVisible )
        LegacyUI::Show( m_pInstance, base );
    m_bVisible = base;
    if( bShow )
    {
        CheckForOldEntries();
        m_dataModel.Update();
    }
}

void RkHudKillfeed::SetActive(bool bActive)
{
    ShowPanel( bActive, false );
    CHudElement::SetActive( bActive );
}

bool RkHudKillfeed::ShouldDraw()
{
    return cl_drawhud.GetBool() && CHudElement::ShouldDraw();
}

void RkHudKillfeed::FireGameEvent(IGameEvent *event)
{
    // We only listen for "player_death"
    OnPlayerDeath( event );
}