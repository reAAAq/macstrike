// Per-bot execution of the classic DM scripts. Only the graph is shared.
#pragma once
#include "cs_bot_dm_tree.h"

namespace DeathmatchAI
{
struct Decision
{
	Decision() : enemy( NULL ), shot( NULL ), trigger( false ), fire( false ) {}
	CCSPlayer *enemy;
	CWeaponCSBase *shot;
	bool trigger, fire;
};

struct Stats
{
	int ticks, seen, heard, attack, ready, hunt, investigate, heal, flee, buy;
};

struct Record
{
	Record() {}
	Record( const Vector &p, float t, CCSPlayer *who = NULL )
		: point( p ), player( who ), observed( t ), ready( t ), score( 0 ), isPlayer( who != NULL ) {}
	Vector point;
	CHandle<CCSPlayer> player;
	float observed, ready, score;
	bool isPlayer;
};

typedef CUtlVector<Record> Records;

struct Life
{
	Life( CCSBot &bot ) : owner( &bot ), spawn( bot.DeathmatchSpawnTick() ), tick( 0 ), noise( 0 ),
		bought( false ), moveNode( -1 ), goal( vec3_origin ), burstEnd( 0 ), resume( 0 ), nextShot( 0 )
	{
		Q_memset( visited, 0, sizeof( visited ) );
	}
	CHandle<CCSBot> owner;
	int spawn, tick;
	float noise;
	bool bought;
	int moveNode;
	Vector goal;
	float burstEnd, resume, nextShot;
	int visited[MaxNodes];
	float deadline[MaxNodes];
	Records board[MaxSlots];
};

enum Result { Failure, Running, Success };

class Runner
{
public:
	Runner( const Tree &t, Life &s, CCSBot &b, Decision &d, Stats &counters )
		: tree( t ), state( s ), bot( b ), decision( d ), stats( counters ),
		  skill( t.Profile( b.GetProfile()->GetSkill() ) ), now( gpGlobals->curtime ), origin( b.GetAbsOrigin() ) {}

	void Tick()
	{
		++state.tick;
		++stats.ticks;
		// Only memory keys survive a tick. Never refresh a remembered
		// position by reading a player through a wall.
		bool keep[MaxSlots] = {};
		for ( int i = 0; i < tree.memories; ++i )
		{
			const Memory &m = tree.expiry[i];
			keep[m.slot] = true;
			Records &list = state.board[m.slot];
			for ( int j = list.Count() - 1; j >= 0; --j )
			{
				const Record &r = list[j];
				if ( now - r.observed >= m.duration || ( m.distance > 0 && origin.DistTo( r.point ) < m.distance )
					|| ( r.isPlayer && ( !r.player || !r.player->IsAlive() || !bot.IsEnemy( r.player ) ) ) )
					list.FastRemove( j );
			}
		}
		for ( int i = 0; i < tree.slots; ++i )
			if ( !keep[i] )
				state.board[i].RemoveAll();
		if ( tree.damage >= 0 && bot.GetTimeSinceBurnedByFlames() < 1.0f )
			state.board[tree.damage].AddToTail( Record( origin, now ) );
		// BuyState waits 0.25 s before issuing its first purchase. When
		// action_buy just handed off an empty loadout, do not replace
		// that state with an attack before it can equip a weapon or fail.
		if ( state.bought && bot.IsBuying() && !bot.GetActiveCSWeapon() )
			return;
		Run( 0 );
	}

private:
	void Sense( KeyValues *kv, Records &out )
	{
		const char *kind = kv->GetString( "entity_type_filter" );
		if ( FStrEq( kind, "PLAYERS" ) )
		{
			if ( bot.IsBlind() )
				return;
			for ( int i = 1; i <= gpGlobals->maxClients; ++i )
			{
				CCSPlayer *p = ToCSPlayer( UTIL_PlayerByIndex( i ) );
				if ( p && p != &bot && p->IsAlive() && bot.IsEnemy( p ) && bot.FInViewCone( p->WorldSpaceCenter() ) )
					out.AddToTail( Record( p->WorldSpaceCenter(), now, p ) );
			}
		}
		else if ( FStrEq( kind, "NOISE" ) )
		{
			const Vector *p = bot.GetNoisePosition();
			if ( p && bot.LastNoiseTime() > state.noise )
			{
				state.noise = bot.LastNoiseTime();
				if ( origin.DistTo( *p ) <= kv->GetFloat( "shape/radius" ) )
				{
					out.AddToTail( Record( *p, state.noise ) );
					++stats.heard;
				}
			}
		}
		else if ( bot.GetTimeSinceAttacked() < 0.25f )
		{
			CCSPlayer *p = bot.GetAttacker();
			if ( p && p->IsAlive() && bot.IsEnemy( p ) )
				out.AddToTail( Record( p->WorldSpaceCenter(), now, p ) );
		}
	}

	void Remember( Records &memory, const Record &item )
	{
		for ( int i = 0; i < memory.Count(); ++i )
		{
			Record &old = memory[i];
			if ( item.player && old.player == item.player )
			{
				float ready = old.ready;
				old = item;
				old.ready = MIN( ready, item.ready );
				return;
			}
		}
		if ( memory.Count() >= MAX_PLAYERS )
			memory.Remove( 0 );
		memory.AddToTail( item );
	}

	bool Accept( const Node &n, const Record &r )
	{
		KeyValues *kv = n.values;
		switch ( n.kind )
		{
		case decorator_picker_nearby:
			return origin.DistTo( r.point ) <= kv->GetFloat( "cutoff_distance" );
		case decorator_picker_visible:
			if ( !kv->GetBool( "check_fov", true ) )
				return bot.IsVisible( r.point, false, r.player.Get() );
			if ( r.player && bot.IsVisible( r.player.Get(), true ) )
			{
				++stats.seen;
				return true;
			}
			return false;
		case decorator_picker_reaction_time:
			return now >= r.ready;
		case decorator_picker_random_by_distance:
		{
			float chance = RemapValClamped( r.score, kv->GetFloat( "distance_min" ), kv->GetFloat( "distance_max" ), 1.f, 0.f );
			return RandomFloat( 0, 1 ) < chance;
		}
		case decorator_picker_dedup:
		{
			const Records &list = state.board[n.against];
			for ( int j = 0; j < list.Count(); ++j )
				if ( list[j].point.DistTo( r.point ) < kv->GetFloat( "distance_threshold" ) )
					return false;
			return true;
		}
		default:
			return false;
		}
	}

	Result Move( int id, const Record &target )
	{
		if ( bot.IsBuying() || bot.IsEscapingFromFlames() )
			return Running;
		const char *dest = tree.nodes[id].values->GetString( "destination" );
		const bool hunt = FStrEq( dest, "TargetHuntArea" );
		const bool flee = FStrEq( dest, "FleeSpot" );
		if ( bot.IsAttacking() && !flee && !FStrEq( dest, "Enemy" ) )
			return Running;
		if ( state.moveNode == id && bot.IsMovingTo() && ( hunt || state.goal.DistTo( target.point ) < 80 ) )
			return Running;
		if ( origin.DistTo( target.point ) < 48 )
			return Success;
		if ( hunt )
			++stats.hunt;
		else if ( flee )
			++stats.flee;
		else if ( FStrEq( dest, "Event" ) )
			++stats.investigate;
		state.moveNode = id;
		state.goal = target.point;
		bot.Run();
		bot.MoveTo( state.goal, FASTEST_ROUTE );
		return Running;
	}

	// The first seven rows have the same order as CSWeaponType. Subsequent
	// legacy enum values differ. Leave knives and non-guns to native logic.
	bool CanFire()
	{
		CWeaponCSBase *weapon = bot.GetActiveCSWeapon();
		if ( !weapon || bot.IsReloading() )
			return false;
		int type = weapon->GetWeaponType();
		if ( type < WEAPONTYPE_PISTOL || type > WEAPONTYPE_MACHINEGUN )
			return true;
		if ( ( now >= state.burstEnd && now < state.resume ) || now < state.nextShot )
			return false;
		char path[32];
		V_snprintf( path, sizeof( path ), "attack/%d", type );
		KeyValues *row = skill->FindKey( path );
		if ( !row )
			return true;
		if ( now >= state.burstEnd )
		{
			const float jitter = fabsf( row->GetFloat( "1" ) );
			state.burstEnd = now + MAX( 0.0f, row->GetFloat( "0" ) + RandomFloat( -jitter, jitter ) );
			// Decide cooldown at burst start, even if aim is lost on the last tick.
			const float cooldownJitter = fabsf( row->GetFloat( "4" ) );
			state.resume = state.burstEnd + MAX( 0.0f, row->GetFloat( "3" ) + RandomFloat( -cooldownJitter, cooldownJitter ) );
		}
		state.nextShot = now + row->GetFloat( "2" );
		return true;
	}

	Result Run( int id )
	{
		const Node &n = tree.nodes[id];
		KeyValues *kv = n.values;
		const bool continuing = state.tick > 1 && state.visited[id] == state.tick - 1;
		state.visited[id] = state.tick;
		Records &in = n.input >= 0 ? state.board[n.input] : empty;
		Records &out = n.output >= 0 ? state.board[n.output] : in;
		switch ( n.kind )
		{
		case parallel:
		case selector:
		case sequencer:
		{
			// Keep a chosen patrol waypoint until the native path ends.
			// Avoid scanning every spawn in the world on each AI tick.
			if ( n.kind == sequencer && continuing && state.moveNode >= 0 && bot.IsMovingTo() )
			{
				const Node &move = tree.nodes[state.moveNode];
				if ( FStrEq( move.values->GetString( "destination" ), "TargetHuntArea" ) )
					for ( int i = n.child; i >= 0; i = tree.nodes[i].next )
						if ( i == state.moveNode )
							return Running;
			}
			// Recheck priority from the left on every tick. A lost branch
			// cannot resume a stale action_wait after an interruption.
			Result result = Success;
			for ( int i = n.child; i >= 0; i = tree.nodes[i].next )
			{
				Result child = Run( i );
				if ( n.kind == selector && child != Failure )
					return child;
				if ( n.kind == sequencer && child != Success )
					return child;
				if ( child == Running )
					result = Running;
			}
			return n.kind == selector ? Failure : result;
		}
		case decorator_repeat:
			if ( n.child >= 0 )
				Run( n.child );
			return Running;
		case decorator_succeed:
			return n.child >= 0 && Run( n.child ) == Running ? Running : Success;
		case subtree:
		case decorator_bot_service:
			break;
		case decorator_buy_service:
			// Native Spawn already enters Buy. Request another buy only
			// when the initial loadout has not been delivered.
			if ( !state.bought && ( bot.IsBuying() || !bot.GetActiveCSWeapon() ) )
				out.AddToTail( Record( origin, now ) );
			break;
		case decorator_sensor:
			Sense( kv, out );
			break;
		case decorator_picker_dedup:
		case decorator_picker_nearby:
		case decorator_picker_random_by_distance:
		case decorator_picker_reaction_time:
		case decorator_picker_visible:
			if ( &in != &out )
				out.CopyArray( in.Base(), in.Count() );
			for ( int i = out.Count() - 1; i >= 0; --i )
				if ( !Accept( n, out[i] ) )
					out.FastRemove( i );
			break;
		case decorator_picker_weight_as_distance:
		case decorator_ranker_dist:
			for ( int i = 0; i < in.Count(); ++i )
				in[i].score = origin.DistTo( in[i].point ) * ( n.kind == decorator_ranker_dist ? -1 : 1 );
			break;
		case decorator_picker_max_score:
			if ( in.Count() > 1 )
			{
				for ( int i = 1; i < in.Count(); ++i )
					if ( in[i].score > in[0].score )
						in[0] = in[i];
				in.RemoveMultipleFromTail( in.Count() - 1 );
			}
			break;
		case decorator_set_reaction_time:
			for ( int i = 0; i < in.Count(); ++i )
				in[i].ready = now + skill->GetFloat( "reaction_time", 0.4f );
			break;
		case decorator_memory:
			if ( &in != &out )
				for ( int i = 0; i < in.Count(); ++i )
					Remember( out, in[i] );
			break;
		case decorator_tag_entity:
			if ( in.Count() )
			{
				out.RemoveAll();
				out.AddToTail( in[0] );
				out[0].observed = now;
			}
			break;
		case decorator_remove_key:
			in.RemoveAll();
			break;
		case decorator_random_int:
		{
			int lo = kv->GetInt( "min" ), hi = kv->GetInt( "max" );
			if ( lo < 0 || hi < lo || hi > 255 )
				return Failure;
			Record number( origin, now );
			number.score = RandomInt( lo, hi );
			out.AddToTail( number );
			break;
		}
		case condition_is_empty:
			if ( ( in.Count() == 0 ) == kv->GetBool( "negated" ) )
				return Failure;
			break;
		case condition_out_of_ammo:
			if ( !bot.IsActiveWeaponOutOfAmmo() )
				return Failure;
			break;
		case condition_is_weapon_equipped:
			if ( !bot.IsUsingKnife() || !FStrEq( kv->GetString( "weapon" ), "weapon_knife" ) )
				return Failure;
			break;
		case decorator_need_healing:
			if ( bot.GetHealth() >= kv->GetInt( "health_threshold" ) || bot.IsAttacking() ||
				bot.IsEnemyVisible() || bot.IsUsingGrenade() || bot.IsReloading() )
				return Failure;
			break;
		case action_buy:
			if ( !bot.IsBuying() && !bot.GetActiveCSWeapon() )
				bot.Buy();
			state.bought = true;
			++stats.buy;
			break;
		case action_equip_weapon:
			if ( !bot.IsBuying() && !bot.IsReloading() && !bot.IsUsingGrenade() )
				bot.EquipBestWeapon();
			break;
		case action_equip_item:
		{
			CWeaponCSBase *shot = dynamic_cast<CWeaponCSBase *>( bot.Weapon_OwnsThisType( kv->GetString( "item" ) ) );
			if ( !shot || !shot->HasAnyAmmo() )
				return Failure;
			decision.shot = shot;
			if ( bot.GetActiveCSWeapon() != shot )
				return Running;
			break;
		}
		case action_wait:
			if ( !continuing )
				state.deadline[id] = now + RandomFloat( kv->GetFloat( "wait_time_min" ), kv->GetFloat( "wait_time_max" ) );
			return now < state.deadline[id] ? Running : Success;
		case action_pull_trigger:
			if ( !decision.shot )
				return Failure;
			decision.trigger = true;
			++stats.heal;
			break;
		case action_aim:
		case action_look_at:
			if ( !in.Count() )
				return Failure;
			bot.SetLookAt( "DM target", in[0].point, PRIORITY_HIGH, 0.3f );
			if ( n.ready >= 0 && n.ready != n.input && !kv->GetBool( "acquire_only" )
				&& bot.IsLookingAtPosition( in[0].point, skill->GetFloat( "aim_ready_angle_tolerance", 3 ) ) )
				state.board[n.ready].AddToTail( in[0] );
			break;
		case action_combat_positioning:
			// AttackState handles dodging and cover for this target.
			if ( !in.Count() || !in[0].player )
				return Failure;
			decision.enemy = in[0].player;
			break;
		case action_attack:
			if ( !in.Count() || !in[0].player )
				return Failure;
			decision.enemy = in[0].player;
			decision.fire = state.board[n.ready].Count() && state.board[n.ready][0].player == decision.enemy && CanFire();
			++stats.attack;
			if ( decision.fire )
			{
				out.AddToTail( in[0] );
				++stats.ready;
			}
			break;
		case action_choose_bomb_site_area:
			if ( in.Count() )
			{
				const CCSBotManager::Zone *zone = TheCSBots()->GetZone( (int)in[0].score );
				if ( zone )
					if ( CNavArea *area = TheCSBots()->GetRandomAreaInZone( zone ) )
						out.AddToTail( Record( area->GetCenter(), now ) );
			}
			break;
		case action_choose_team_spawn_area:
			if ( CBaseEntity *spawn = TheCSBots()->GetRandomSpawn( bot.GetTeamNumber() ) )
				out.AddToTail( Record( spawn->GetAbsOrigin(), now ) );
			break;
		case action_choose_random_waypoint:
			if ( !in.Count() )
				return Failure;
			out.AddToTail( in[RandomInt( 0, in.Count() - 1 )] );
			break;
		case action_flee_area_damage:
			if ( const Vector *safe = FindNearbyRetreatSpot( &bot, kv->GetFloat( "max_search_range" ) ) )
				out.AddToTail( Record( *safe, now ) );
			else if ( !bot.IsEscapingFromFlames() )
				bot.EscapeFromFlames();
			break;
		case action_move_to:
			return in.Count() ? Move( id, in[0] ) : Failure;
		default:
			return Failure;
		}
		return n.child < 0 ? Success : Run( n.child );
	}

	const Tree &tree;
	Life &state;
	CCSBot &bot;
	Decision &decision;
	Stats &stats;
	KeyValues *skill;
	float now;
	Vector origin;
	Records empty;
};
}
