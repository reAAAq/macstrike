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
extern ConVar cl_hud_playercount_pos;
static LegacyUI::Overlay teamCounter, winPanel, progressBar, alerts, spectator;
static int winningTeam;
static float winUntil, alertUntil;
static Rml::String mvpName, alertText;

struct RoundTimerData
{
    Rml::String win_text, mvp, action, alert, observed;
    int winner, progress, spec_team;
    bool has_mvp;
    Rml::String clock;
    bool urgent, counts, bottom;
    int ct_alive, t_alive;
    // Empty, dead, bot, player, local player. Keep each slot attached
    // to the same player index when a teammate dies or respawns.
    int portrait[10], health[10];
    int MinutesLeft;
    int SecondsLeft;
    bool bombPlanted;
    int ctScore;
    int tScore;
} roundTimerData;

static const char *const portraitKeys[] = {
    "avatar0", "avatar1", "avatar2", "avatar3", "avatar4",
    "avatar5", "avatar6", "avatar7", "avatar8", "avatar9"
};
static const char *const healthKeys[] = {
    "life0", "life1", "life2", "life3", "life4",
    "life5", "life6", "life7", "life8", "life9"
};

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

    pRoundTimer->CloseStatus();
    spectator.Close();
    alerts.Close();
    progressBar.Close();
    winPanel.Close();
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

    constructor.Bind( "win_text", &roundTimerData.win_text );
    constructor.Bind( "mvp", &roundTimerData.mvp );
    constructor.Bind( "action", &roundTimerData.action );
    constructor.Bind( "alert", &roundTimerData.alert );
    constructor.Bind( "observed", &roundTimerData.observed );
    constructor.Bind( "winner", &roundTimerData.winner );
    constructor.Bind( "progress", &roundTimerData.progress );
    constructor.Bind( "spec_team", &roundTimerData.spec_team );
    constructor.Bind( "has_mvp", &roundTimerData.has_mvp );
    constructor.Bind( "clock", &roundTimerData.clock );
    constructor.Bind( "urgent", &roundTimerData.urgent );
    constructor.Bind( "counts", &roundTimerData.counts );
    constructor.Bind( "counter_bottom", &roundTimerData.bottom );
    constructor.Bind( "ct_alive", &roundTimerData.ct_alive );
    constructor.Bind( "t_alive", &roundTimerData.t_alive );
    for( int i = 0; i < ARRAYSIZE( portraitKeys ); ++i )
    {
        constructor.Bind( portraitKeys[i], &roundTimerData.portrait[i] );
        constructor.Bind( healthKeys[i], &roundTimerData.health[i] );
    }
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
    HookStatus();
    winningTeam = 0;
    winUntil = alertUntil = 0;
    mvpName.clear();
    for( const char *name : { "round_end", "round_mvp", "round_start", "bomb_planted", "bomb_defused" } )
        ListenForGameEvent( name );
    LoadRkRoundTimer();
}

void RkHudRoundTimer::FireGameEvent( IGameEvent *event )
{
    StatusEvent( event );
    const char *name = event->GetName();
    if( !V_strcmp( name, "round_start" ) )
    {
        winningTeam = 0;
        mvpName.clear();
        winUntil = alertUntil = 0;
    }
    else if( !V_strcmp( name, "round_end" ) )
    {
        winningTeam = event->GetInt( "winner" );
        winUntil = gpGlobals->curtime + 7;
    }
    else if( !V_strcmp( name, "round_mvp" ) )
    {
        int i = engine->GetPlayerForUserID( event->GetInt( "userid" ) );
        if( g_PR && i > 0 && g_PR->IsConnected( i ) )
            mvpName = g_PR->GetPlayerName( i );
    }
    else if( !V_strcmp( name, "bomb_planted" ) || !V_strcmp( name, "bomb_defused" ) )
    {
        alertUntil = gpGlobals->curtime + 4;
        alertText = !V_strcmp( name, "bomb_planted" ) ? LegacyUI::Localized( "#Time_Bomb_Planted", "Bomb planted" )
            : LegacyUI::Localized( "#SFUI_Notice_Bomb_Defused", "The bomb has been defused." );
    }
}

void RkHudRoundTimer::LevelShutdown()
{
    StopListeningForAllEvents();
    UnloadRkRoundTimer();
}

void RkHudRoundTimer::ShowPanel(bool bShow, bool force)
{
    if( !m_pInstance )
        return;

    bShow = bShow && CSGameRules() && g_PR;
    UpdateStatus( bShow );
    const bool converted = teamCounter.Sync( "hudteamcounter", bShow );
    C_CSPlayer *subject = bShow && LegacyUI::Enabled() ? GetHudPlayer() : nullptr;
    const bool showWin = bShow && !LegacyUI::MatchEnded() && gpGlobals->curtime < winUntil &&
        (winningTeam == TEAM_CT || winningTeam == TEAM_TERRORIST);
    const bool showProgress = subject && subject->IsAlive() && subject->m_iProgressBarDuration > 0;
    const bool showSpec = subject && subject != C_CSPlayer::GetLocalCSPlayer() && subject->IsAlive();
    winPanel.Sync( "hudwinpanel", showWin );
    progressBar.Sync( "hudprogressbar", showProgress );
    alerts.Sync( "hudalerts", bShow && gpGlobals->curtime < alertUntil && !showProgress );
    spectator.Sync( "hudspecplayer", showSpec );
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
    if( showWin && winPanel.document )
    {
        if( winningTeam != roundTimerData.winner )
        {
            const auto text = winningTeam == TEAM_CT ? LegacyUI::Localized( "#SFUI_WinPanel_CT_Win", "Counter-Terrorists Win" )
                : LegacyUI::Localized( "#SFUI_WinPanel_T_Win", "Terrorists Win" );
            update( "win_text", roundTimerData.win_text, text );
            update( "winner", roundTimerData.winner, winningTeam );
        }
        update( "has_mvp", roundTimerData.has_mvp, !mvpName.empty() );
        update( "mvp", roundTimerData.mvp, mvpName );
    }
    if( showSpec )
    {
        update( "observed", roundTimerData.observed, g_PR->GetPlayerName( subject->entindex() ) );
        update( "spec_team", roundTimerData.spec_team, subject->GetTeamNumber() );
    }
    if( showProgress )
    {
        const float elapsed = gpGlobals->curtime - subject->m_flProgressBarStartTime;
        const int pct = clamp( (int)(100.f * elapsed / subject->m_iProgressBarDuration), 0, 100 );
        update( "progress", roundTimerData.progress, pct );
        const char *action = subject->m_bIsDefusing ? "DEFUSING" :
            (subject->m_bIsGrabbingHostage ? "RESCUING HOSTAGE" : "PLANTING" );
        update( "action", roundTimerData.action, action );
    }
    if( gpGlobals->curtime < alertUntil )
        update( "alert", roundTimerData.alert, alertText );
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
        int portraits[10]{}, hp[10]{};
        auto *local = C_CSPlayer::GetLocalCSPlayer();
        for( int i = 1; i <= gpGlobals->maxClients; ++i )
        {
            if( !g_PR->IsConnected( i ) ) continue;
            const int team = g_PR->GetTeam( i );
            if( team != TEAM_CT && team != TEAM_TERRORIST ) continue;
            const bool alive = g_PR->IsAlive( i );
            const int index = team == TEAM_CT ? ct++ : t++;
            if( alive )
                ++(team == TEAM_CT ? ctAlive : tAlive);
            if( index >= 5 ) continue;
            const int slot = (team == TEAM_CT ? 0 : 5) + index;
            const bool self = local && local->entindex() == i;
            portraits[slot] = !alive ? 1 : self ? 4 : g_PR->IsFakePlayer( i ) ? 2 : 3;
            if( alive && local && local->GetTeamNumber() == team )
                hp[slot] = clamp( self ? local->GetHealth() : g_PR->GetHealth( i ), 0, 100 );
        }
        for( int i = 0; i < ARRAYSIZE( portraits ); ++i )
        {
            update( portraitKeys[i], roundTimerData.portrait[i], portraits[i] );
            update( healthKeys[i], roundTimerData.health[i], hp[i] );
        }
        update( "counts", roundTimerData.counts, cl_hud_playercount_showcount.GetBool() || ct > 5 || t > 5 );
        update( "counter_bottom", roundTimerData.bottom, cl_hud_playercount_pos.GetBool() );
        update( "ct_alive", roundTimerData.ct_alive, ctAlive );
        update( "t_alive", roundTimerData.t_alive, tAlive );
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
