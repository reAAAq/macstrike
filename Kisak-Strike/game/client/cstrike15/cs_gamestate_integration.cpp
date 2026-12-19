// Map subscriptions for offline competitive and deathmatch integrations.
#include "loopback_http.h"
#include "../../../thirdparty/tracy-0.7.5/import-chrome/src/json.hpp"
#include "cbase.h"
#include "c_cs_playerresource.h"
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

	bool operator==( const MapState &other ) const
	{
		return ct == other.ct && t == other.t && ctLosses == other.ctLosses &&
			tLosses == other.tLosses && round == other.round && warmup == other.warmup &&
			ended == other.ended && dm == other.dm;
	}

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
		if ( waitForScore )
			return;
		if ( m_acknowledged && state == m_sent && now < m_lastPost + m_heartbeat )
		{
			m_changed = -1;
			return;
		}
		if ( m_changed < 0 )
			m_changed = now;
		if ( now < m_next || now < m_changed + m_buffer )
			return;

		m_payload["map"] = state.Serialize();
		const char *headers[] = { "Content-Type: application/json", nullptr };
		std::string body = m_payload.dump( -1, ' ', false, Json::error_handler_t::replace );
		if ( m_post.Start( m_uri.c_str(), body.c_str(), m_timeout, headers ) )
		{
			m_sent = state;
			m_lastPost = now;
		}
		else
			m_next = now + 1.0;
		m_changed = -1;
	}

private:
	CLoopbackPost m_post;
	std::string m_uri;
	long m_timeout;
	float m_throttle, m_buffer, m_heartbeat;
	Json m_payload;
	MapState m_sent = {};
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
				cfg->GetBool( "data/map" ) && CLoopbackPost::Supports( cfg->GetString( "uri" ) ) )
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
