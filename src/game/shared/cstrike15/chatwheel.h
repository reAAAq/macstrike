#pragma once

// The 2020 CS:GO client publishes both the voice concepts and localized keys.
// Keep the command parser and wheel on one fixed list. Never forward free-form
// text, markup or a user-supplied sound path to other players.
struct ChatWheelPhrase
{
	const char *conceptName;
	const char *token;
};

// Only wheel actions with a known destination also create a team marker.
// Keep the command allowlist identical on both sides of the connection.
enum class ChatWheelPing { None, Aim, Sender };

inline ChatWheelPing GetChatWheelPing( const char *token )
{
	if ( !V_stricmp( token, "#Chatwheel_enemyspotted" ) )
		return ChatWheelPing::Aim;
	if ( !V_stricmp( token, "#Chatwheel_followme" ) || !V_stricmp( token, "#Chatwheel_onmyway" ) ||
		 !V_stricmp( token, "#Chatwheel_rotatetome" ) )
		return ChatWheelPing::Sender;
	return ChatWheelPing::None;
}

inline const ChatWheelPhrase *FindChatWheelPhrase( const char *token )
{
	static const ChatWheelPhrase phrases[] = {
		{ "CW.GoA", "#Chatwheel_aplan" },
		{ "CW.GoB", "#Chatwheel_bplan" },
		{ "CW.GoToLocMid", "#Chatwheel_midplan" },
		{ "CW.Regroup", "#Chatwheel_rotatetome" },
		{ "CW.StickTogether", "#Chatwheel_sticktogether" },
		{ "CW.SpreadOut", "#Chatwheel_spreadout" },
		{ "CW.TeamFallBack", "#Chatwheel_fallback" },
		{ "CW.HoldPosition", "#Chatwheel_holdposition" },
		{ "CW.CheckHostage", "#Chatwheel_gethostage" },
		{ "CW.HeardNoise", "#Chatwheel_heardnoise" },
		{ "CW.SeesEnemy", "#Chatwheel_enemyspotted" },
		{ "CW.SeesSingleEnemy", "#Chatwheel_oneenemyhere" },
		{ "CW.SeesEnemiesMultiple", "#Chatwheel_multipleenemieshere" },
		{ "CW.NeedBackup", "#Chatwheel_needbackup" },
		{ "CW.SniperWarning", "#Chatwheel_sniperspotted" },
		{ "CW.BombCarrierHere", "#Chatwheel_bombcarrierspotted" },
		{ "CW.InPosition", "#Chatwheel_inposition" },
		{ "CW.CoveringYou", "#Chatwheel_coveringyou" },
		{ "CW.SectorClear", "#Chatwheel_sectorclear" },
		{ "CW.GoGoGo", "#Chatwheel_gogogo" },
		{ "CW.OMW", "#Chatwheel_onmyway" },
		{ "CW.FollowMe", "#Chatwheel_followme" },
		{ "CW.FollowingYou", "#Chatwheel_followingyou" },
		{ "CW.Agree", "#Chatwheel_affirmative" },
		{ "CW.Disagree", "#Chatwheel_negative" },
		{ "CW.Thanks", "#Chatwheel_thanks" },
		{ "CW.Sorry", "#Chatwheel_sorry" },
		{ "CW.Cheer", "#Chatwheel_cheer" },
		{ "CW.Compliment", "#Chatwheel_compliment" },
		{ "CW.PepTalk", "#Chatwheel_peptalk" },
		{ "CW.EcoRound", "#Chatwheel_requestecoround" },
		{ "CW.SpendRound", "#Chatwheel_requestspend" },
		{ "CW.NeedDrop", "#Chatwheel_requestweapon" },
		{ "CW.NeedPlan", "#Chatwheel_requestplan" },
		{ "CW.NeedDecoy", "#Chatwheel_decoy" },
		{ "CW.NeedSmoke", "#Chatwheel_smoke" },
		{ "CW.NeedGrenade", "#Chatwheel_grenade" },
		{ "CW.NeedFire", "#Chatwheel_fire" },
		{ "CW.NeedFlash", "#Chatwheel_flashbang" },
		{ "CW.BombAt", "#Chatwheel_bombat" },
		{ "CW.DroppedBomb", "#Chatwheel_droppedbomb" },
		{ "CW.GuardingDroppedBomb", "#Chatwheel_guardingbomb" },
		{ "CW.IFixBomb", "#Chatwheel_ifixbomb" },
		{ "CW.YouFixBomb", "#Chatwheel_youfixbomb" },
		{ "CW.WeHaveTheBomb", "#Chatwheel_ihavethebomb" },
	};
	for ( const auto &phrase : phrases )
		if ( !V_stricmp( token, phrase.token ) )
			return &phrase;
	return NULL;
}
