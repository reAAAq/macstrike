#include "rkhud_roundtimer.h"
#include "cbase.h"
#include "hud_macros.h"
#include "legacy_ui.h"
#include "legacy_radio.h"
#include "c_cs_player.h"
#include "c_playerresource.h"
#include "voice_status.h"
#include "inetchannelinfo.h"
#include <tier0/valve_minmax_off.h>
#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

namespace
{
ConVar showTarget( "hud_showtargetid", "1", FCVAR_ARCHIVE, "Show the player identified by the game under the crosshair" );
LegacyUI::Overlay damage, freeze, voice, hint, vote, radio, timeout, playback, target;
struct Status
{
    float damageUntil[4]{};
    float hintUntil = 0, voteUntil = 0, nextVoice = 0;
    float radioUntil = 0;
    int wheel = -1, selection = -1;
    int killer = 0;
    int yes = 0, no = 0;
    bool voting = false;
    Rml::String message, question;
} status;

void Label( Rml::ElementDocument *doc, const Rml::String &id, const Rml::String &value )
{
    auto *element = doc->GetElementById( id );
    if( !element )
        return;
    // Server-provided strings are always plain text, never parsed as markup.
    if( !element->GetFirstChild() )
        element->AppendChild( doc->CreateElement( "#text" ) );
    auto *label = dynamic_cast<Rml::ElementText*>( element->GetFirstChild() );
    if( label && label->GetText() != value )
        label->SetText( value );
}

Rml::String Translate( const char *text )
{
    if( text && *text )
    {
        if( const auto *value = g_pVGuiLocalize->Find( text ) )
        {
            char result[1024];
            V_UnicodeToUTF8( value, result, sizeof(result) );
            return result;
        }
        return text;
    }
    return "";
}

bool __MsgFunc_Damage( const CCSUsrMsg_Damage &msg )
{
    auto *player = GetHudPlayer();
    if( !player || msg.victim_entindex() != player->entindex() || msg.amount() <= 0 )
        return true;
    const auto &pos = msg.inflictor_world_pos();
    Vector hit( pos.x(), pos.y(), pos.z() );
    Vector delta = hit - player->GetRenderOrigin();
    const bool near = hit == vec3_origin || VectorNormalize( delta ) < 50;
    Vector forward, right;
    AngleVectors( player->EyeAngles(), &forward, &right, nullptr );
    const float front = DotProduct( delta, forward ), side = DotProduct( delta, right );
    const float directions[] = { front, side, -front, -side };
    for( int i = 0; i < 4; ++i )
        if( near || directions[i] > .3f )
            status.damageUntil[i] = gpGlobals->curtime + 1.f;
    return true;
}

bool __MsgFunc_HintText( const CCSUsrMsg_HintText &msg )
{
    status.message = Translate( msg.text().c_str() );
    status.hintUntil = gpGlobals->curtime + (status.message.empty() ? 0 : 4.f);
    return true;
}

bool VoteVisible( int team )
{
    auto *player = C_CSPlayer::GetLocalCSPlayer();
    return player && (team <= TEAM_UNASSIGNED || player->GetTeamNumber() == team);
}

void VoteText( const char *format, const char *details )
{
    status.question = Translate( format );
    auto index = status.question.find( "%s1" );
    if( index != Rml::String::npos )
        status.question.replace( index, 3, Translate( details ) );
}

bool __MsgFunc_VoteStart( const CCSUsrMsg_VoteStart &msg )
{
    if( VoteVisible( msg.team() ) )
    {
        VoteText( msg.disp_str().c_str(), msg.details_str().c_str() );
        status.voting = msg.is_yes_no_vote();
        status.voteUntil = gpGlobals->curtime + 30;
        status.yes = status.no = 0;
    }
    return true;
}

bool __MsgFunc_VotePass( const CCSUsrMsg_VotePass &msg )
{
    if( VoteVisible( msg.team() ) )
    {
        VoteText( msg.disp_str().c_str(), msg.details_str().c_str() );
        status.voting = false;
        status.voteUntil = gpGlobals->curtime + 4;
    }
    return true;
}

bool __MsgFunc_VoteFailed( const CCSUsrMsg_VoteFailed &msg )
{
    if( VoteVisible( msg.team() ) )
    {
        status.question = "Vote failed";
        status.voting = false;
        status.voteUntil = gpGlobals->curtime + 4;
    }
    return true;
}
}

static void SyncRadioWheel( bool visible )
{
    using namespace LegacyUI;
    auto *player = C_CSPlayer::GetLocalCSPlayer();
    if( !visible || !Enabled() || !player || !player->IsAlive() || player->IsInVGuiInputMode() ||
        ( RadioGroup() && status.radioUntil < gpGlobals->curtime ) )
        CloseRadio();

    const int tab = WheelTab(), selection = WheelSelection();
    if( !radio.Sync( "hudradio", visible && ( RadioGroup() || tab >= 0 ), false ) )
    {
        CloseRadio();
        status.wheel = -1;
        return;
    }
    if( tab == status.wheel && selection == status.selection )
        return;
    auto *doc = radio.document;
    if( auto *classic = doc->GetElementById( "hudradio" ) )
        classic->SetProperty( "display", tab < 0 ? "block" : "none" );

    // Keep labels as text nodes. Only fixed geometry goes through RML.
    auto *wheel = doc->GetElementById( "chatwheel" );
    if( !wheel && tab >= 0 )
    {
        wheel = doc->AppendChild( doc->CreateElement( "div" ) );
        wheel->SetId( "chatwheel" );
        wheel->SetProperty( "left", "50%" );
        wheel->SetProperty( "top", "50%" );
        wheel->SetProperty( "font-family", "Noto Sans SC" );
        wheel->SetProperty( "font-size", ".19rem" );
        wheel->SetProperty( "text-align", "center" );
        for( int i = 0; i < 8; ++i )
        {
            const float angle = i * M_PI / 4.f;
            auto *item = wheel->AppendChild( doc->CreateElement( "div" ) );
            item->SetId( "phrase" + std::to_string( i + 1 ) );
            item->SetProperty( "left", std::to_string( 3.4f * sinf( angle ) - 1.12f ) + "rem" );
            item->SetProperty( "top", std::to_string( -2.4f * cosf( angle ) - .31f ) + "rem" );
            item->SetProperty( "width", "2.24rem" );
            item->SetProperty( "height", ".62rem" );
            item->SetProperty( "line-height", ".62rem" );
        }
    }
    if( wheel )
        wheel->SetProperty( "display", tab < 0 ? "none" : "block" );
    if( tab >= 0 )
    {
        for( int slot = 1; slot <= 8; ++slot )
        {
            const Rml::String id = "phrase" + std::to_string( slot );
            auto *item = doc->GetElementById( id );
            if( !item )
                continue;
            if( tab != status.wheel )
                Label( doc, id, std::to_string( slot ) + "  " + Translate( WheelToken( slot ) ) );
            item->SetProperty( "color", selection == slot ? "#14202b" : "#f2f6fe" );
            item->SetProperty( "background-color", selection == slot ? "#ffd073" : "#101b26e8" );
        }
    }
    status.wheel = tab;
    status.selection = selection;
}

bool LegacyUI::OpenRadio( int group )
{
    if( !Enabled() || !radio.document || group < 1 || group > 3 )
        return false;
    if( RadioGroup() == group )
    {
        CloseRadio();
        return false;
    }
    status.radioUntil = gpGlobals->curtime + 8;
    for( int i = 1; i <= 3; ++i )
        if( auto *panel = radio.document->GetElementById( "group" + std::to_string( i ) ) )
            panel->SetProperty( "visibility", group == i ? "visible" : "hidden" );
    return true;
}

void RkHudRoundTimer::HookStatus()
{
    status = Status{};
    HOOK_MESSAGE( Damage );
    HOOK_MESSAGE( HintText );
    HOOK_MESSAGE( VoteStart );
    HOOK_MESSAGE( VotePass );
    HOOK_MESSAGE( VoteFailed );
    ListenForGameEvent( "vote_changed" );
    ListenForGameEvent( "show_freezepanel" );
    ListenForGameEvent( "hide_freezepanel" );
}

void RkHudRoundTimer::StatusEvent( IGameEvent *event )
{
    const char *name = event->GetName();
    if( !V_strcmp( name, "show_freezepanel" ) && event->GetInt( "victim" ) == engine->GetLocalPlayer() )
        status.killer = event->GetInt( "killer" );
    else if( !V_strcmp( name, "hide_freezepanel" ) || !V_strcmp( name, "round_start" ) )
        status.killer = 0;
    else if( !V_strcmp( name, "vote_changed" ) )
    {
        status.yes = event->GetInt( "vote_option1" );
        status.no = event->GetInt( "vote_option2" );
    }
}

void RkHudRoundTimer::CloseStatus()
{
    for( auto *panel : { &damage, &freeze, &voice, &hint, &vote } )
        panel->Close();
    LegacyUI::CloseRadio();
    LegacyUI::CloseRadio();
    radio.Close();
    playback.Close();
    timeout.Close();
    target.Close();
    status.nextVoice = 0;
}

void RkHudRoundTimer::UpdateStatus( bool visible )
{
    const float now = gpGlobals->curtime;
    SyncRadioWheel( visible );
    const bool demo = visible && engine->IsPlayingDemo() && !engine->IsPlayingTimeDemo();
    auto *channel = visible && !demo ? engine->GetNetChannelInfo() : nullptr;
    bool stalled = channel && !channel->IsLoopback() && channel->IsTimingOut();
    if( timeout.Sync( "hudautodisconnect", stalled, false ) && stalled )
    {
        int left = (int)ceil( channel->GetTimeoutSeconds() - channel->GetTimeSinceLastReceived() );
        Label( timeout.document, "BottomLabel", "Disconnecting in " + std::to_string( MAX( 0, left ) ) + "s" );
    }
    if( playback.Sync( "huddemoplayback", demo, false ) && demo )
    {
        int total = MAX( 1, engine->GetDemoPlaybackTotalTicks() );
        int tick = clamp( engine->GetDemoPlaybackTick(), 0, total );
        int seconds = (int)(tick * gpGlobals->interval_per_tick);
        int length = (int)(total * gpGlobals->interval_per_tick);
        char text[96];
        V_snprintf( text, sizeof(text), "%s    %d:%02d  /  %d:%02d    %.2fx",
                    engine->IsPaused() ? "PAUSED" : "DEMO", seconds/60, seconds%60,
                    length/60, length%60, engine->GetDemoPlaybackTimeScale() );
        Label( playback.document, "time", text );
        if( auto *bar = playback.document->GetElementById( "seek" ) )
            bar->SetProperty( Rml::PropertyId::Width, Rml::Property( 100.f*tick/total, Rml::Property::PERCENT ) );
    }
    bool hit = false;
    for( float until : status.damageUntil )
        hit |= now < until;
    if( damage.Sync( "huddamageindicator", visible && hit, false ) && hit )
    {
        const char *ids[] = { "DamageTop", "DamageRight", "DamageBottom", "DamageLeft" };
        for( int i = 0; i < 4; ++i )
        {
            float a = clamp( (status.damageUntil[i] - now)*1.4f, 0.f, 1.f );
            if( auto *part = damage.document->GetElementById( ids[i] ) )
                part->SetProperty( Rml::PropertyId::Opacity, Rml::Property( a, Rml::Property::NUMBER ) );
        }
    }
    if( hint.Sync( "hudhinttext", visible && status.hintUntil > now, false ) && status.hintUntil > now )
        Label( hint.document, "HintLabel", status.message );

    if( vote.Sync( "hudvote", visible && status.voteUntil > now, false ) && status.voteUntil > now )
    {
        Label( vote.document, "VoteDescLabel", status.question );
        Label( vote.document, "option0", (status.voting ? "Yes   " : "") + std::to_string( status.yes ) );
        Label( vote.document, "option1", (status.voting ? "No   " : "") + std::to_string( status.no ) );
    }
    auto *local = C_CSPlayer::GetLocalCSPlayer();
    // GetIDTarget already applies mp_playerid, smoke, flash and the hold timer.
    int index = visible && local && LegacyUI::Enabled() && showTarget.GetBool() ? local->GetIDTarget() : 0;
    auto *player = index > 0 && index <= gpGlobals->maxClients ? ToCSPlayer( UTIL_PlayerByIndex( index ) ) : nullptr;
    bool show = player && player->IsAlive() && !player->IsDormant() && !local->IsBlinded();
    if( target.Sync( "hudreticle", show, false ) && show )
    {
        bool ally = player->GetTeamNumber() == local->GetTeamNumber() && !local->IsOtherEnemy( player );
        Rml::String text = g_PR->GetPlayerName( index );
        if( ally )
            text += "   " + std::to_string( player->GetHealth() ) + "%";
        Label( target.document, "target", text );
        if( auto *element = target.document->GetElementById( "target" ) )
        {
            element->SetClass( "friend", ally );
            element->SetClass( "enemy", !ally );
        }
    }
    bool killed = visible && local && !local->IsAlive() && status.killer > 0 &&
        status.killer <= gpGlobals->maxClients && g_PR->IsConnected( status.killer );
    if( freeze.Sync( "hudfreezepanel", killed, false ) && killed )
    {
        Label( freeze.document, "killer", g_PR->GetPlayerName( status.killer ) );
        bool ct = g_PR->GetTeam( status.killer ) == TEAM_CT;
        for( auto id : { "CT", "T" } )
            if( auto *badge = freeze.document->GetElementById( id ) )
                badge->SetProperty( "visibility", (id[0] == 'C') == ct ? "visible" : "hidden" );
    }

    if( !voice.Sync( "hudvoicestatus", visible, false ) || !visible || now < status.nextVoice )
        return;
    status.nextVoice = now + .1f;
    int active = 0;
    auto *manager = GetClientVoiceMgr();
    for( int i = 1; manager && i <= gpGlobals->maxClients && active < 5; ++i )
    {
        if( !g_PR->IsConnected( i ) || !manager->IsPlayerSpeaking( i ) ||
            !manager->IsPlayerAudible( i ) || manager->IsPlayerBlocked( i ) )
            continue;
        Label( voice.document, "name" + std::to_string( active++ ), g_PR->GetPlayerName( i ) );
    }
    for( int i = 0; i < 5; ++i )
        if( auto *row = voice.document->GetElementById( "speaker" + std::to_string( i ) ) )
            row->SetProperty( "visibility", i < active ? "visible" : "hidden" );
}
