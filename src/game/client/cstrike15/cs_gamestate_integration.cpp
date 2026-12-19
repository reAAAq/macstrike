// Map subscriptions for offline competitive and deathmatch integrations.
#include "loopback_http.h"
#include "../../../thirdparty/tracy-0.7.5/import-chrome/src/json.hpp"
#include "cbase.h"
#include "c_cs_playerresource.h"
#include "c_cs_player.h"
#include "cs_gamerules.h"
#include "filesystem.h"
#include "tier0/memdbgon.h"

namespace
{
using Json = nlohmann::json;

struct MapState
{
	int ct, t, ctLosses, tLosses, round;
	bool warmup, ended, dm;

	Json Serialize() const
	{
		return {
			{ "name", engine->GetLevelNameShort() },
			{ "mode", dm ? "deathmatch" : "competitive" },
			{ "phase", warmup ? "warmup" : ended ? "gameover" : "live" },
			{ "round", round },
			{ "team_ct", { { "score", ct }, { "consecutive_round_losses", ctLosses } } },
			{ "team_t", { { "score", t }, { "consecutive_round_losses", tLosses } } }
		};
	}
};

class MapSubscription
{
public:
	explicit MapSubscription( KeyValues *cfg ) :
		m_map( cfg->GetBool( "data/map" ) ),
		m_position( cfg->GetBool( "data/player_position" ) ),
		m_phase( cfg->GetBool( "data/phase_countdowns" ) ),
		m_timeDigits( clamp( cfg->GetInt( "output/precision_time", 1 ), 0, 6 ) ),
		m_positionDigits( clamp( cfg->GetInt( "output/precision_position", 2 ), 0, 6 ) ),
		m_vectorDigits( clamp( cfg->GetInt( "output/precision_vector", 2 ), 0, 6 ) ),
		m_uri( cfg->GetString( "uri" ) ),
		m_timeout( 1000 * clamp( cfg->GetFloat( "timeout", 1 ), 0.1f, 60.0f ) ),
		m_throttle( clamp( cfg->GetFloat( "throttle", .1f ), 0.0f, 60.0f ) ),
		m_buffer( clamp( cfg->GetFloat( "buffer", .1f ), 0.0f, 60.0f ) ),
		m_heartbeat( clamp( cfg->GetFloat( "heartbeat", 30 ), 0.1f, 3600.0f ) )
	{
		if ( KeyValues *auth = cfg->FindKey( "auth" ) )
		{
			FOR_EACH_VALUE( auth, entry )
				m_payload["auth"][entry->GetName()] = entry->GetString();
		}
	}

	void Update( double now, const MapState &state, bool waitForScore )
	{
		if ( m_post.Pending() )
		{
			long status = m_post.Poll();
			if ( status < 0 )
				return;
			m_acknowledged = status >= 200 && status < 300;
			m_next = now + ( m_acknowledged ? m_throttle : MAX( m_throttle, 1.0f ) );
		}
		if ( ( m_map && waitForScore ) || now < m_next )
			return;
		if ( m_map )
			m_payload["map"] = state.Serialize();
		if ( m_position )
		{
			C_CSPlayer *player = GetLocalOrInEyeCSPlayer();
			if ( player && player->GetObserverMode() == OBS_MODE_CHASE )
				player = ToCSPlayer( player->GetObserverTarget() );
			if ( player && player->IsAlive() && !player->IsDormant() )
			{
				Vector forward;
				AngleVectors( player->EyeAngles(), &forward );
				m_payload["player"] = { { "position", FormatVector( player->GetAbsOrigin(), m_positionDigits ) },
					{ "forward", FormatVector( forward, m_vectorDigits ) } };
			}
			else
				m_payload.erase( "player" );
		}
		if ( m_phase )
		{
			auto *rules = CSGameRules();
			const char *phase = "live";
			float remaining = rules->GetRoundRemainingTime();
			if ( state.ended )
			{
				phase = "gameover";
				remaining = 0;
			}
			else if ( state.warmup )
			{
				phase = "warmup";
				remaining = rules->GetWarmupPeriodEndTime() - gpGlobals->curtime;
			}
			else if ( rules->GetRoundRestartTime() > gpGlobals->curtime )
			{
				phase = "over";
				remaining = rules->GetRoundRestartTime() - gpGlobals->curtime;
			}
			else if ( rules->IsFreezePeriod() )
			{
				phase = "freezetime";
				remaining = rules->GetRoundStartTime() - gpGlobals->curtime;
			}
			char value[64];
			V_snprintf( value, sizeof( value ), "%.*f", m_timeDigits, MAX( 0.0f, remaining ) );
			m_payload["phase_countdowns"] = { { "phase", phase }, { "phase_ends_in", value } };
		}
		if ( m_acknowledged && m_payload == m_sent && now < m_lastPost + m_heartbeat )
		{
			m_changed = -1;
			return;
		}
		if ( m_changed < 0 )
			m_changed = now;
		if ( now < m_changed + m_buffer )
			return;

		const char *headers[] = { "Content-Type: application/json", nullptr };
		std::string body = m_payload.dump( -1, ' ', false, Json::error_handler_t::replace );
		if ( m_post.Start( m_uri.c_str(), body.c_str(), m_timeout, headers ) )
		{
			m_sent = m_payload;
			m_lastPost = now;
		}
		else
			m_next = now + 1.0;
		m_changed = -1;
	}

private:
	static std::string FormatVector( const Vector &v, int digits )
	{
		char value[192];
		V_snprintf( value, sizeof( value ), "%.*f, %.*f, %.*f", digits, v.x, digits, v.y, digits, v.z );
		return value;
	}

	bool m_map, m_position, m_phase;
	int m_timeDigits, m_positionDigits, m_vectorDigits;
	CLoopbackPost m_post;
	std::string m_uri;
	long m_timeout;
	float m_throttle, m_buffer, m_heartbeat;
	Json m_payload;
	Json m_sent;
	bool m_acknowledged = false;
	double m_changed = -1, m_next = 0, m_lastPost = 0;
};

class CMapIntegration : public CAutoGameSystemPerFrame
{
public:
	CMapIntegration() : CAutoGameSystemPerFrame( "MapIntegration" ) {}

	void LevelInitPostEntity() OVERRIDE
	{
		m_pendingRound = -1;
		FileFindHandle_t handle;
		for ( const char *name = filesystem->FindFirstEx( "cfg/gamestate_integration_*.cfg", "MOD", &handle );
			name; name = filesystem->FindNext( handle ) )
		{
			KeyValues::AutoDelete cfg( new KeyValues( "Integration" ) );
			if ( cfg->LoadFromFile( filesystem, CFmtStr( "cfg/%s", name ), "MOD" ) &&
				( cfg->GetBool( "data/map" ) || cfg->GetBool( "data/player_position" ) || cfg->GetBool( "data/phase_countdowns" ) ) &&
				CLoopbackPost::Supports( cfg->GetString( "uri" ) ) )
				m_clients.AddToTail( new MapSubscription( cfg ) );
		}
		if ( handle != FILESYSTEM_INVALID_FIND_HANDLE )
			filesystem->FindClose( handle );
	}

	void LevelShutdownPreEntity() OVERRIDE { m_clients.PurgeAndDeleteElements(); }
	void Shutdown() OVERRIDE { m_clients.PurgeAndDeleteElements(); }

	void Update( float ) OVERRIDE
	{
		if ( !m_clients.Count() || !g_PR || !CSGameRules() )
			return;
		auto *rules = CSGameRules();
		if ( !rules->IsPlayingAnyCompetitiveStrictRuleset() && !rules->IsPlayingGunGameDeathmatch() )
			return;

		// Use the same replicated loss tiers as the scoreboard, including
		// halftime, a win after losses, and restoring a saved round.
		MapState state = { g_PR->GetTeamScore( TEAM_CT ), g_PR->GetTeamScore( TEAM_TERRORIST ),
			rules->m_iNumConsecutiveCTLoses, rules->m_iNumConsecutiveTerroristLoses,
			rules->GetTotalRoundsPlayed(), rules->IsWarmupPeriod(), rules->IsIntermission(),
			rules->IsPlayingGunGameDeathmatch() };
		const double now = Plat_FloatTime();
		// Rules and team entities replicate independently. Avoid sending a new
		// loss tier with the previous score. Bound the wait for drawn rounds,
		// restores and servers that override scores. Keep polling in-flight POSTs.
		if ( state.round != m_pendingRound )
		{
			m_pendingRound = state.round;
			m_scoreDeadline = now + 1.0;
		}
		bool waitForScore = !state.dm && !state.warmup && state.round != state.ct + state.t
			&& now < m_scoreDeadline;
		FOR_EACH_VEC( m_clients, i )
			m_clients[i]->Update( now, state, waitForScore );
	}

private:
	int m_pendingRound = -1;
	double m_scoreDeadline = 0;
	CUtlVector< MapSubscription * > m_clients;
} g_MapIntegration;
}
