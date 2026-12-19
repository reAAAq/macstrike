#include "rkhud_scoreboard.h"

#include "cbase.h"
#include "hud_macros.h"
#include "c_cs_player.h"
#include "in_buttons.h"
#include "c_playerresource.h"
#include "c_cs_playerresource.h"
#include "legacy_ui.h"

#include <tier0/valve_minmax_off.h> // included to fix an error with min/max and rocketui
#include <c_team.h>

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

DECLARE_HUDELEMENT( RkHudScoreboard );

// Struct layout for data-binding model.
static LegacyUI::Overlay board, match;
static bool matchEnded;
bool LegacyUI::MatchEnded() { return matchEnded; }
static float nextUpdate;

struct PlayerEntry
{
    int entid;
    Rml::String name;
    int teamnum;

    bool dead, local;
    Rml::String balance;
    int score;
    int cash;
    int kills;
    int deaths;
    int assists;
    int ping;
};
struct ScoreboardData
{
    Rml::String mapName, result;
    Rml::String ctLossBonus, tLossBonus;
    int victor;
    int tScore;
    int ctScore;
    int numSpecs;
    Rml::Vector<PlayerEntry> ctPlayers;
    Rml::Vector<PlayerEntry> tPlayers;
} scoreboardData;

static void UnloadRkScoreboard()
{
    RkHudScoreboard *pScoreboard = GET_HUDELEMENT( RkHudScoreboard );
    if( !pScoreboard )
    {
        Warning( "Couldn't grab RkHudScoreboard element to unload!\n");
        return;
    }

    // Not loaded
    if( !pScoreboard->m_pInstance )
        return;

    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    match.Close();
    board.Close();
    pScoreboard->m_bVisible = false;
    if( hudCtx )
    {
        hudCtx->RemoveDataModel( "scoreboard_model" );
        pScoreboard->m_dataModel = nullptr;
    }
    else
    {
        Warning("Couldn't access hudctx to unload scoreboard datamodel!\n");
    }

    pScoreboard->m_pInstance->Close();
    pScoreboard->m_pInstance = nullptr;
}

static void LoadRkScoreboard()
{
    RkHudScoreboard *pScoreboard = GET_HUDELEMENT( RkHudScoreboard );
    if( !pScoreboard )
    {
        Warning( "Couldn't grab hud RkHudScoreboard to load!\n");
        return;
    }

    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    if( !hudCtx )
    {
        Error("Couldn't access hudctx!\n");
        /* Exit */
    }

    // Create the data-binding to sync data between rocketui and the game.
    Rml::DataModelConstructor constructor = hudCtx->CreateDataModel( "scoreboard_model" );
    if( !constructor )
    {
        Error( "Couldn't create datamodel for scoreboard!\n");
        /* Exit */
    }

    // Register the PlayerEntry struct definition
    if( auto playerentry_handle  = constructor.RegisterStruct<PlayerEntry>())
    {
        playerentry_handle.RegisterMember("entid", &PlayerEntry::entid);
        playerentry_handle.RegisterMember("name", &PlayerEntry::name);
        playerentry_handle.RegisterMember("teamnum", &PlayerEntry::teamnum);
        playerentry_handle.RegisterMember("cash", &PlayerEntry::cash);
        playerentry_handle.RegisterMember("kills", &PlayerEntry::kills);
        playerentry_handle.RegisterMember("deaths", &PlayerEntry::deaths);
        playerentry_handle.RegisterMember("assists", &PlayerEntry::assists);
        playerentry_handle.RegisterMember("dead", &PlayerEntry::dead);
        playerentry_handle.RegisterMember("local", &PlayerEntry::local);
        playerentry_handle.RegisterMember("balance", &PlayerEntry::balance);
        playerentry_handle.RegisterMember("score", &PlayerEntry::score);
        playerentry_handle.RegisterMember("ping", &PlayerEntry::ping);
    }

    // Register Array-type of PlayerEntry
    constructor.RegisterArray<Rml::Vector<PlayerEntry>>();

    // Bind the two PlayerEntry arrays of players
    constructor.Bind("victor", &scoreboardData.victor);
    constructor.Bind("result", &scoreboardData.result);
    constructor.Bind("map_name", &scoreboardData.mapName);
    constructor.Bind("ctplayers", &scoreboardData.ctPlayers);
    constructor.Bind("tplayers", &scoreboardData.tPlayers);

    // Bind the plain data
    constructor.Bind("ct_loss_bonus", &scoreboardData.ctLossBonus);
    constructor.Bind("t_loss_bonus", &scoreboardData.tLossBonus);
    constructor.Bind("ct_score", &scoreboardData.ctScore);
    constructor.Bind("t_score", &scoreboardData.tScore);
    constructor.Bind("num_specs", &scoreboardData.numSpecs);

    pScoreboard->m_dataModel = constructor.GetModelHandle();

    // Load document from file.
    pScoreboard->m_pInstance = RocketUI()->LoadDocumentFile( ROCKET_CONTEXT_HUD, "hud_scoreboard.rml", LoadRkScoreboard, UnloadRkScoreboard );
    if( !pScoreboard->m_pInstance )
    {
        Error("Couldn't create hud_scoreboard document!\n");
        /* Exit */
    }

    // Cache some elements from the document for use later.
    pScoreboard->m_elemCtSection = pScoreboard->m_pInstance->GetElementById( "ct" );
    if( !pScoreboard->m_elemCtSection )
    {
        Error( "Couldn't find required element in hud_scoreboard!\n");
        /* Exit */
    }

    pScoreboard->m_elemTSection = pScoreboard->m_pInstance->GetElementById( "t" );
    if( !pScoreboard->m_elemTSection )
    {
        Error( "Couldn't find required element in hud_scoreboard!\n");
        /* Exit */
    }
}

RkHudScoreboard::RkHudScoreboard(const char *value) : CHudElement( value ),
                                                      m_bVisible( false ),
                                                      m_pInstance( nullptr )
{
    SetHiddenBits( /* HIDEHUD_MISCSTATUS */ 0 );
}

RkHudScoreboard::~RkHudScoreboard() noexcept
{
    UnloadRkScoreboard();
}

void RkHudScoreboard::LevelInit()
{
    matchEnded = false;
    nextUpdate = 0;
    for( auto name : { "cs_win_panel_match", "cs_match_end_restart", "round_start" } )
        ListenForGameEvent( name );
    LoadRkScoreboard();
}

void RkHudScoreboard::FireGameEvent( IGameEvent *event )
{
    matchEnded = !V_strcmp( event->GetName(), "cs_win_panel_match" );
    nextUpdate = 0;
}

void RkHudScoreboard::LevelShutdown()
{
    StopListeningForAllEvents();
    UnloadRkScoreboard();
}

void RkHudScoreboard::Update()
{
    C_CS_PlayerResource *gr = GetCSResources();
    C_CSPlayer *local = C_CSPlayer::GetLocalCSPlayer();
    if( !gr || !local )
        return;

    const char *level = engine->GetLevelNameShort();
    scoreboardData.mapName = level;
    if( CSGameRules() )
    {
        if( const auto *title = CSGameRules()->GetFriendlyMapName( level ) )
        {
            char text[128];
            V_UnicodeToUTF8( title, text, sizeof(text) );
            scoreboardData.mapName = text;
        }
    }
    scoreboardData.ctPlayers.clear();
    scoreboardData.tPlayers.clear();
    scoreboardData.numSpecs = 0;
    for( int i = 1; i <= gpGlobals->maxClients; ++i )
    {
        if( !gr->IsConnected( i ) )
            continue;
        const int team = gr->GetTeam( i );
        if( team == TEAM_SPECTATOR )
            ++scoreboardData.numSpecs;
        if( team != TEAM_CT && team != TEAM_TERRORIST )
            continue;

        PlayerEntry row{};
        row.entid = i;
        row.teamnum = team;
        row.dead = !gr->IsAlive( i );
        row.local = i == local->entindex();
        row.name = Rml::String( gr->IsFakePlayer( i ) ? "BOT " : "" ) + gr->GetPlayerName( i );
        row.balance = " ";
        C_CSPlayer *player = ToCSPlayer( UTIL_PlayerByIndex( i ) );
        if( player && team == local->GetTeamNumber() )
        {
            row.cash = player->GetAccount();
            row.balance = "$" + std::to_string( row.cash );
        }
        row.kills = gr->GetKills( i );
        row.deaths = gr->GetDeaths( i );
        row.assists = gr->GetAssists( i );
        row.score = gr->GetScore( i );
        row.ping = gr->GetPing( i );
        (team == TEAM_CT ? scoreboardData.ctPlayers : scoreboardData.tPlayers).push_back( row );
    }

    for( auto *team : { &scoreboardData.ctPlayers, &scoreboardData.tPlayers } )
        std::sort( team->begin(), team->end(), []( const PlayerEntry &a, const PlayerEntry &b ) {
            return a.score != b.score ? a.score > b.score : a.entid < b.entid;
        } );
    m_dataModel.DirtyVariable( "map_name" );
    scoreboardData.ctScore = gr->GetTeamScore( TEAM_CT );
    auto *rules = CSGameRules();
    if ( rules && rules->IsPlayingAnyCompetitiveStrictRuleset() && rules->TeamCashAwardsEnabled() )
    {
        const int base = rules->TeamCashAwardValue( TeamCashAward::LOSER_BONUS );
        const int step = rules->TeamCashAwardValue( TeamCashAward::LOSER_BONUS_CONSECUTIVE_ROUNDS );
        const Rml::String label = LegacyUI::Localized( "#Scoreboard_lossmoneybonus", "Loss Bonus" ) + "  $";
        scoreboardData.ctLossBonus = label + std::to_string( base + rules->m_iNumConsecutiveCTLoses * step );
        scoreboardData.tLossBonus = label + std::to_string( base + rules->m_iNumConsecutiveTerroristLoses * step );
    }
    else
    {
        scoreboardData.ctLossBonus.clear();
        scoreboardData.tLossBonus.clear();
    }
    m_dataModel.DirtyVariable( "ct_loss_bonus" );
    m_dataModel.DirtyVariable( "t_loss_bonus" );
    scoreboardData.tScore = gr->GetTeamScore( TEAM_TERRORIST );

    if( matchEnded )
    {
        int ct = scoreboardData.ctScore, t = scoreboardData.tScore;
        scoreboardData.victor = ct == t ? 0 : (ct > t ? 1 : 2);
        scoreboardData.result = ct == t ? LegacyUI::Localized( "#winpanel_draw", "DRAW" )
            : ct > t ? LegacyUI::Localized( "#SFUI_WinPanel_CT_Win", "COUNTER-TERRORISTS WIN" )
                     : LegacyUI::Localized( "#SFUI_WinPanel_T_Win", "TERRORISTS WIN" );
        m_dataModel.DirtyVariable( "victor" );
        m_dataModel.DirtyVariable( "result" );
    }
    m_dataModel.DirtyVariable( "ct_score" );
    m_dataModel.DirtyVariable( "t_score" );
    m_dataModel.DirtyVariable( "num_specs" );

    m_dataModel.DirtyVariable( "ctplayers");
    m_dataModel.DirtyVariable( "tplayers");

    m_dataModel.Update();
}

// this is called every frame, keep that in mind.
void RkHudScoreboard::ShowPanel( bool bShow, bool force )
{
    if( !m_pInstance )
        return;

    const bool opening = !board.document;
    const bool converted = board.Sync( "scoreboard", bShow );
    match.Sync( "endofmatch", bShow && matchEnded );
    if( !bShow || opening )
        nextUpdate = 0;
    const bool base = bShow && !converted;
    if( m_bVisible != base )
        LegacyUI::Show( m_pInstance, base );
    m_bVisible = base;
    if( bShow && (nextUpdate <= gpGlobals->curtime || nextUpdate > gpGlobals->curtime + .2f) )
    {
        Update();
        nextUpdate = gpGlobals->curtime + .1f;
    }
}

void RkHudScoreboard::SetActive(bool bActive)
{
    ShowPanel( bActive, false );
    CHudElement::SetActive( bActive );
}

bool RkHudScoreboard::ShouldDraw()
{
    int buttons = input->GetButtonBits( false );

    if( !(buttons & IN_SCORE) && !(matchEnded && LegacyUI::Enabled()) )
        return false;

    return cl_drawhud.GetBool() && CHudElement::ShouldDraw();
}