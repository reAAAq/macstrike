#include "rkhud_roundtimer.h"

#include "cbase.h"
#include "hud_macros.h"
#include "c_cs_player.h"
#include "c_playerresource.h"
#include "legacy_ui.h"

#include <tier0/valve_minmax_off.h> // included to fix an error with min/max and rocketui
#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

DECLARE_HUDELEMENT( RkHudRoundTimer );

// Struct layout for data-binding model.
extern ConVar cl_hud_playercount_showcount;
static LegacyUI::Overlay teamCounter;

struct RoundTimerData
{
    Rml::String clock;
    bool urgent, counts;
    int ct_alive, t_alive, ct_total, t_total;
    int MinutesLeft;
    int SecondsLeft;
    bool bombPlanted;
    int ctScore;
    int tScore;
} roundTimerData;

RkHudRoundTimer::RkHudRoundTimer(const char *value) : CHudElement( value ),
                                                      m_bVisible( false ),
                                                      m_pInstance( nullptr )
{
    SetHiddenBits( /* HIDEHUD_MISCSTATUS */ 0 );
}

static void UnloadRkRoundTimer()
{
    RkHudRoundTimer *pRoundTimer = GET_HUDELEMENT(RkHudRoundTimer);
    if (!pRoundTimer)
    {
        Warning("Couldn't grab hud roundtimer to load!\n");
        return;
    }

    // Not loaded
    if( !pRoundTimer->m_pInstance )
        return;

    teamCounter.Close();
    pRoundTimer->m_bVisible = false;
    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    if( hudCtx )
    {
        hudCtx->RemoveDataModel( "roundtimer_model" );
        pRoundTimer->m_dataModel = nullptr;
    }
    else
    {
        Warning("Couldn't access hudctx to unload scoreboard datamodel!\n");
    }

    pRoundTimer->m_pInstance->Close();
    pRoundTimer->m_pInstance = nullptr;
}

static void LoadRkRoundTimer()
{
    RkHudRoundTimer *pRoundTimer = GET_HUDELEMENT(RkHudRoundTimer);
    if (!pRoundTimer)
    {
        Warning("Couldn't grab hud roundtimer to load!\n");
        return;
    }

    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    if (!hudCtx)
    {
        Error("Couldn't access hudctx!\n");
        /* Exit */
    }

    if( pRoundTimer->m_pInstance || pRoundTimer->m_dataModel )
    {
        Warning( "RkRoundTimer already loaded, call unload first!\n");
        return;
    }

    // Create the data binding, this will sync data between rocketui and the game.
    Rml::DataModelConstructor constructor = hudCtx->CreateDataModel("roundtimer_model" );
    if( !constructor )
    {
        Error( "Couldn't create datamodel for roundtimer!\n" );
        /* Exit */
    }

    constructor.Bind( "clock", &roundTimerData.clock );
    constructor.Bind( "urgent", &roundTimerData.urgent );
    constructor.Bind( "counts", &roundTimerData.counts );
    constructor.Bind( "ct_alive", &roundTimerData.ct_alive );
    constructor.Bind( "t_alive", &roundTimerData.t_alive );
    constructor.Bind( "ct_total", &roundTimerData.ct_total );
    constructor.Bind( "t_total", &roundTimerData.t_total );
    constructor.Bind( "minutes_left", &roundTimerData.MinutesLeft );
    constructor.Bind( "seconds_left", &roundTimerData.SecondsLeft );
    constructor.Bind( "bomb_planted", &roundTimerData.bombPlanted );
    constructor.Bind( "ct_score", &roundTimerData.ctScore );
    constructor.Bind( "t_score", &roundTimerData.tScore );

    pRoundTimer->m_dataModel = constructor.GetModelHandle();

    pRoundTimer->m_pInstance = RocketUI()->LoadDocumentFile( ROCKET_CONTEXT_HUD, "hud_roundtimer.rml", &LoadRkRoundTimer, &UnloadRkRoundTimer );

    if( !pRoundTimer->m_pInstance )
    {
        Error( "Couldn't create hud_roundtimer document!\n" );
        /* Exit */
    }

    pRoundTimer->ShowPanel( false, false );
}

RkHudRoundTimer::~RkHudRoundTimer() noexcept
{
    UnloadRkRoundTimer();
}

void RkHudRoundTimer::LevelInit()
{
    LoadRkRoundTimer();
}

void RkHudRoundTimer::LevelShutdown()
{
    UnloadRkRoundTimer();
}

void RkHudRoundTimer::ShowPanel(bool bShow, bool force)
{
    if( !m_pInstance )
        return;

    bShow = bShow && CSGameRules() && g_PR;
    const bool converted = teamCounter.Sync( "hudteamcounter", bShow );
    const bool base = bShow && !converted;
    if( m_bVisible != base )
        LegacyUI::Show( m_pInstance, base );
    m_bVisible = base;
    if( !bShow )
        return;

    const float left = CSGameRules()->IsFreezePeriod()
        ? CSGameRules()->GetRoundStartTime() - gpGlobals->curtime : CSGameRules()->GetRoundRemainingTime();
    const int seconds = MAX( 0, (int)ceil( left ) );
    auto update = [&]( const char *key, auto &field, const auto &value ) {
        if( field != value )
        {
            field = value;
            m_dataModel.DirtyVariable( key );
        }
    };
    update( "seconds_left", roundTimerData.SecondsLeft, seconds % 60 );
    update( "minutes_left", roundTimerData.MinutesLeft, seconds / 60 );
    update( "ct_score", roundTimerData.ctScore, g_PR->GetTeamScore( TEAM_CT ) );
    update( "t_score", roundTimerData.tScore, g_PR->GetTeamScore( TEAM_TERRORIST ) );
    update( "bomb_planted", roundTimerData.bombPlanted, !!CSGameRules()->m_bBombPlanted );
    if( converted )
    {
        char clock[16];
        V_snprintf( clock, sizeof(clock), "%d:%02d", seconds / 60, seconds % 60 );
        update( "clock", roundTimerData.clock, clock );
        update( "urgent", roundTimerData.urgent, seconds <= 10 && !CSGameRules()->IsFreezePeriod() );
        int ct = 0, t = 0, ctAlive = 0, tAlive = 0;
        for( int i = 1; i <= gpGlobals->maxClients; ++i )
        {
            if( !g_PR->IsConnected( i ) )
                continue;
            switch( g_PR->GetTeam( i ) )
            {
                case TEAM_CT: ++ct; ctAlive += g_PR->IsAlive( i ); break;
                case TEAM_TERRORIST: ++t; tAlive += g_PR->IsAlive( i ); break;
            }
        }
        update( "counts", roundTimerData.counts, cl_hud_playercount_showcount.GetBool() || ct > 5 || t > 5 );
        update( "ct_alive", roundTimerData.ct_alive, ctAlive );
        update( "t_alive", roundTimerData.t_alive, tAlive );
        update( "ct_total", roundTimerData.ct_total, ct );
        update( "t_total", roundTimerData.t_total, t );
    }
    m_dataModel.Update();
}

void RkHudRoundTimer::SetActive(bool bActive)
{
    ShowPanel( bActive, false );
    CHudElement::SetActive( bActive );
}

bool RkHudRoundTimer::ShouldDraw()
{
    C_CSPlayer *localPlayer = C_CSPlayer::GetLocalCSPlayer();

    if( !localPlayer || localPlayer->GetTeamNumber() == TEAM_UNASSIGNED )
        return false;

    return cl_drawhud.GetBool() && CHudElement::ShouldDraw();
}