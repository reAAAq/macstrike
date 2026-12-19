#include "rkhud_scoreboard.h"

#include "cbase.h"
#include "hud_macros.h"
#include "c_cs_player.h"
#include "in_buttons.h"
#include "c_playerresource.h"
#include "c_team.h"
#include "c_cs_playerresource.h"
#include "legacy_ui.h"
#include "gametypes/igametypes.h"

#include <tier0/valve_minmax_off.h> // included to fix an error with min/max and rocketui
#include <c_team.h>

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

DECLARE_HUDELEMENT( RkHudScoreboard );
extern IGameTypes *g_pGameTypes;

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

    bool dead, local, bot;
    int mvps, equipment;
    Rml::String balance;
    int score;
    int cash;
    int kills;
    int deaths;
    int assists;
    int ping;
};
struct RoundColumn
{
    int number;
    bool ct, t, current, half;
};

struct ScoreboardData
{
    Rml::String mode, timer, server, ctAlive, tAlive, modeIcon;
    Rml::Vector<RoundColumn> rounds;
    Rml::String mapName, result, ctName, tName, botLabel;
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
        playerentry_handle.RegisterMember("bot", &PlayerEntry::bot);
        playerentry_handle.RegisterMember("mvps", &PlayerEntry::mvps);
        playerentry_handle.RegisterMember("equipment", &PlayerEntry::equipment);
        playerentry_handle.RegisterMember("balance", &PlayerEntry::balance);
        playerentry_handle.RegisterMember("score", &PlayerEntry::score);
        playerentry_handle.RegisterMember("ping", &PlayerEntry::ping);
    }

    // Register Array-type of PlayerEntry
    constructor.RegisterArray<Rml::Vector<PlayerEntry>>();

    if( auto column = constructor.RegisterStruct<RoundColumn>() )
    {
        column.RegisterMember( "number", &RoundColumn::number );
        column.RegisterMember( "ct", &RoundColumn::ct );
        column.RegisterMember( "t", &RoundColumn::t );
        column.RegisterMember( "current", &RoundColumn::current );
        column.RegisterMember( "half", &RoundColumn::half );
    }
    constructor.RegisterArray<Rml::Vector<RoundColumn>>();
    constructor.Bind( "rounds", &scoreboardData.rounds );
    constructor.Bind( "mode", &scoreboardData.mode );
    constructor.Bind( "mode_icon", &scoreboardData.modeIcon );
    constructor.Bind( "timer", &scoreboardData.timer );
    constructor.Bind( "server_name", &scoreboardData.server );
    constructor.Bind( "ct_name", &scoreboardData.ctName );
    constructor.Bind( "t_name", &scoreboardData.tName );
    constructor.Bind( "bot_label", &scoreboardData.botLabel );
    constructor.Bind( "ct_alive", &scoreboardData.ctAlive );
    constructor.Bind( "t_alive", &scoreboardData.tAlive );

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

static Rml::String SideLabel( int number )
{
    if( C_Team *team = GetGlobalTeam( number ) )
    {
        const char *clan = team->Get_ClanName();
        if( clan && *clan ) return clan;
    }
    // The score column has room for one short line. Use the side abbreviation
    // for long translations so the alive count stays on its own line.
    const bool ct = number == TEAM_CT;
    const char *abbr = ct ? "CT" : "T";
    const auto label = LegacyUI::Localized( ct ? "#SFUI_CT_Label" : "#SFUI_T_Label", abbr );
    wchar_t wide[128];
    V_UTF8ToUnicode( label.c_str(), wide, sizeof( wide ) );
    return V_wcslen( wide ) > 10 ? abbr : label;
}

static Rml::String AliveLabel( const char *side, const Rml::Vector<PlayerEntry> &players )
{
    const int alive = std::count_if( players.begin(), players.end(), []( const PlayerEntry &p ) { return !p.dead; } );
    const Rml::String prefix = Rml::String( "{d:" ) + side;
    const Rml::String token = Rml::String( "#Scoreboard_Players_" ) + side;
    Rml::String label = LegacyUI::Localized( token.c_str(), "" );
    auto fill = [&]( const Rml::String &key, int n ) {
        auto index = label.find( key );
        if( index != Rml::String::npos ) label.replace( index, key.size(), std::to_string( n ) );
    };
    fill( prefix + "_alive}", alive );
    fill( prefix + "_total}", (int)players.size() );
    return label.empty() ? std::to_string( alive ) + "/" + std::to_string( players.size() ) : label;
}

static void UpdateMatchInfo( Rml::DataModelHandle model )
{
    auto *rules = CSGameRules();
    if( !rules ) return;
    auto set = [&]( const char *key, Rml::String &field, const Rml::String &value ) {
        if( field == value ) return;
        field = value;
        model.DirtyVariable( key );
    };
    const char *icon = "casual";
    if( rules->IsPlayingGunGameDeathmatch() ) icon = "deathmatch";
    else if( rules->IsPlayingGunGameProgressive() ) icon = "gungameprogressive";
    else if( rules->IsPlayingGunGameTRBomb() ) icon = "gungametrbomb";
    else if( rules->IsPlayingAnyCompetitiveStrictRuleset() )
        icon = g_pGameTypes && g_pGameTypes->GetCurrentGameMode() == 2 ? "scrimcomp2v2" : "competitive";
    const char *id = g_pGameTypes ? g_pGameTypes->GetCurrentGameModeNameID() : nullptr;
    const Rml::String fallback = Rml::String( "#SFUI_GameMode_" ) + icon;
    set( "mode", scoreboardData.mode, LegacyUI::Localized( id && *id ? id : fallback.c_str(), icon ) );
    set( "mode_icon", scoreboardData.modeIcon, Rml::String( icon ) + ".tga" );
    static ConVarRef host( "hostname", true );
    set( "server_name", scoreboardData.server, host.IsValid() ? host.GetString() : "" );
    set( "ct_name", scoreboardData.ctName, SideLabel( TEAM_CT ) );
    set( "t_name", scoreboardData.tName, SideLabel( TEAM_TERRORIST ) );
    // Player rows are cloned after the document localization pass.
    set( "bot_label", scoreboardData.botLabel, LegacyUI::Localized( "#SFUI_scoreboard_lbl_bot", "BOT" ) );
    set( "ct_alive", scoreboardData.ctAlive, AliveLabel( "CT", scoreboardData.ctPlayers ) );
    set( "t_alive", scoreboardData.tAlive, AliveLabel( "TERRORIST", scoreboardData.tPlayers ) );
    const float left = rules->IsFreezePeriod() ? rules->GetRoundStartTime() - gpGlobals->curtime : rules->GetRoundRemainingTime();
    const int seconds = MAX( 0, (int)ceil( left ) );
    char time[32];
    V_snprintf( time, sizeof(time), "%d:%02d", seconds/60, seconds%60 );
    set( "timer", scoreboardData.timer, time );

    // Keep the current round visible during overtime and on extended local matches.
    static ConVarRef limit( "mp_maxrounds" );
    const int played = rules->GetTotalRoundsPlayed();
    const int count = rules->IsPlayingClassic() ? clamp( MAX( played, limit.GetInt() ), 0, 30 ) : 0;
    scoreboardData.rounds.clear();
    const int first = MAX( 0, played + (matchEnded ? 0 : 1) - count );
    for( int i = first; i < first + count; ++i )
    {
        const int win = i < rules->m_iMatchStats_RoundResults.Count() ? rules->m_iMatchStats_RoundResults[i] : RoundResult::UNKNOWN;
        scoreboardData.rounds.push_back( {i+1,
            win >= RoundResult::CT_WIN_ELIMINATION && win <= RoundResult::CT_WIN_TIME,
            win >= RoundResult::T_WIN_ELIMINATION && win <= RoundResult::T_WIN_TIME,
            !matchEnded && i == played, i+1 == limit.GetInt()/2 && rules->IsPlayingAnyCompetitiveStrictRuleset()} );
    }
    model.DirtyVariable( "rounds" );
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
        row.bot = gr->IsFakePlayer( i );
        row.name = gr->GetPlayerName( i );
        row.mvps = gr->GetNumMVPs( i );
        row.balance = " ";
        C_CSPlayer *player = ToCSPlayer( UTIL_PlayerByIndex( i ) );
        if( player && team == local->GetTeamNumber() )
        {
            if( !row.dead ) row.equipment = gr->HasC4( i ) ? 1 : gr->HasDefuser( i ) ? 2 : 0;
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
    UpdateMatchInfo( m_dataModel );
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
    if( board.document )
    {
        // Center the two tables as a unit, regardless of their current team sizes.
        board.document->UpdateDocument();
        auto *root = board.document->GetElementById( "scoreboard" );
        const float screen = (float)RocketUI()->AccessHudContext()->GetDimensions().y;
        const float top = MAX( 0.f, floorf( (screen - root->GetOffsetHeight()) * .5f ) );
        if( fabsf( root->GetOffsetTop() - top ) >= .5f )
            root->SetProperty( Rml::PropertyId::Top, Rml::Property( top, Rml::Property::PX ) );
    }
}

// this is called every frame, keep that in mind.
void RkHudScoreboard::ShowPanel( bool bShow, bool force )
{
    if( !m_pInstance )
        return;

    const bool opening = !board.document;
    // The Tab layout uses the 1080p menu coordinate system, independently
    // of the user's corner HUD scale. Keep it on screen in narrow windows.
    const auto viewport = RocketUI()->AccessHudContext()->GetDimensions();
    const float size = MIN( viewport.y / 10.8f, viewport.x / 10.4f );
    const bool converted = board.Sync( "scoreboard", bShow, true, size );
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

bool RkHudScoreboard::IsShowingTable()
{
    return board.document && board.document->IsVisible() && !matchEnded;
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