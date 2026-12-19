// Compile the shipped classic DM graph once. Bots hold only per-life state.
#pragma once

#include "cs_bot_deathmatch.h"
#include "tier1/utlstring.h"

namespace DeathmatchAI
{
enum { MaxSlots = 32, MaxNodes = 128, MaxMemories = 8 };
// Keep the text names and dispatch IDs in a single table.
#define DM_NODE_LIST(X) \
	X( action_aim ) \
	X( action_attack ) \
	X( action_buy ) \
	X( action_choose_bomb_site_area ) \
	X( action_choose_random_waypoint ) \
	X( action_choose_team_spawn_area ) \
	X( action_combat_positioning ) \
	X( action_equip_item ) \
	X( action_equip_weapon ) \
	X( action_flee_area_damage ) \
	X( action_look_at ) \
	X( action_move_to ) \
	X( action_pull_trigger ) \
	X( action_wait ) \
	X( condition_is_empty ) \
	X( condition_is_weapon_equipped ) \
	X( condition_out_of_ammo ) \
	X( decorator_bot_service ) \
	X( decorator_buy_service ) \
	X( decorator_memory ) \
	X( decorator_need_healing ) \
	X( decorator_picker_dedup ) \
	X( decorator_picker_max_score ) \
	X( decorator_picker_nearby ) \
	X( decorator_picker_random_by_distance ) \
	X( decorator_picker_reaction_time ) \
	X( decorator_picker_visible ) \
	X( decorator_picker_weight_as_distance ) \
	X( decorator_random_int ) \
	X( decorator_ranker_dist ) \
	X( decorator_remove_key ) \
	X( decorator_repeat ) \
	X( decorator_sensor ) \
	X( decorator_set_reaction_time ) \
	X( decorator_succeed ) \
	X( decorator_tag_entity ) \
	X( parallel ) \
	X( selector ) \
	X( sensor_shape_fov ) \
	X( sensor_shape_sphere ) \
	X( sequencer ) \
	X( subtree )
#define DM_ID( name ) name,
enum Kind { DM_NODE_LIST( DM_ID ) Invalid };
#undef DM_ID

inline Kind ParseKind( const char *name )
{
#define DM_NAME( id ) #id,
	static const char *names[] = { DM_NODE_LIST( DM_NAME ) };
#undef DM_NAME
#undef DM_NODE_LIST
	for ( int i = 0; i < Invalid; ++i )
		if ( FStrEq( names[i], name ) )
			return (Kind)i;
	return Invalid;
}

struct Node
{
	Kind kind;
	int child, next, input, output, against, ready;
	KeyValues *values;
};

struct Memory
{
	int slot;
	float duration, distance;
};

class Tree
{
public:
	Tree() : root( NULL ) {}
	~Tree() { Clear(); }

	void Clear()
	{
		if ( root )
			root->deleteThis();
		root = NULL;
	}

	bool Load( const char *path )
	{
		Clear();
		count = slots = memories = types = 0;
		Q_memset( known, 0, sizeof( known ) );
		root = new KeyValues( "tree" );
		TextTree reader;
		if ( !reader.Load( path, root ) )
			return false;
		KeyValues *config = root->FindKey( "_skills", true );
		if ( !reader.Load( root->GetString( "config" ), config ) || !config->FindKey( "default" ) )
			return false;
		static const char *levels[] = { "low", "fair", "normal", "tough", "hard", "very_hard", "expert", "elite" };
		for ( int i = 0; i < ARRAYSIZE( levels ); ++i )
		{
			profiles[i] = config->FindKey( levels[i] );
			if ( !profiles[i] )
				profiles[i] = config->FindKey( "default" );
		}
		damage = Slot( "ShortTermAreaDamageMemory" );
		if ( Add( root->FindKey( "root" ), 0 ) != 0 )
			return false;
		for ( int i = 0; i < Invalid; ++i )
			types += known[i];
		return true;
	}

	KeyValues *Profile( float skill ) const
	{
		return profiles[clamp( (int)( skill * ARRAYSIZE( profiles ) ), 0, (int)ARRAYSIZE( profiles ) - 1 )];
	}

	Node nodes[MaxNodes];
	Memory expiry[MaxMemories];
	int count, slots, memories, types, damage;

private:
	int Slot( const char *name )
	{
		if ( !*name )
			return -1;
		for ( int i = 0; i < slots; ++i )
			if ( FStrEq( names[i].Get(), name ) )
				return i;
		if ( slots == MaxSlots )
			return -1;
		names[slots] = name;
		return slots++;
	}

	// Limit both recursion and total expansion, including cyclic BSP includes.
	int Add( KeyValues *kv, int depth )
	{
		if ( !kv || depth >= 32 || count >= MaxNodes )
			return -1;
		const int index = count++;
		Node &node = nodes[index];
		node.kind = ParseKind( kv->GetString( "type" ) );
		if ( node.kind == Invalid || node.kind == sensor_shape_sphere || node.kind == sensor_shape_fov )
			return -1;
		known[node.kind] = true;
		node.next = node.child = -1;
		node.values = kv;
		node.input = Slot( kv->GetString( "input", kv->GetString( "destination", kv->GetString( "input_location" ) ) ) );
		node.output = Slot( kv->GetString( "output" ) );
		node.against = Slot( kv->GetString( "against" ) );
		node.ready = Slot( kv->GetString( "ready" ) );
		// A named output must never alias a list being iterated. In-place
		// filters in the installed scripts omit the output field entirely.
		if ( node.input >= 0 && node.input == node.output )
			return -1;
		switch ( node.kind )
		{
		case action_attack:
			if ( node.ready < 0 )
				return -1;
			// fall through
		case action_choose_bomb_site_area:
		case action_choose_random_waypoint:
		case action_flee_area_damage:
		case decorator_picker_reaction_time:
		case decorator_memory:
		case decorator_tag_entity:
			if ( node.input < 0 || node.output < 0 )
				return -1;
			break;
		case action_aim:
		case action_combat_positioning:
		case action_look_at:
		case action_move_to:
		case condition_is_empty:
		case decorator_picker_dedup:
		case decorator_picker_max_score:
		case decorator_picker_nearby:
		case decorator_picker_random_by_distance:
		case decorator_picker_visible:
		case decorator_picker_weight_as_distance:
		case decorator_ranker_dist:
		case decorator_remove_key:
		case decorator_set_reaction_time:
			if ( node.input < 0 )
				return -1;
			break;
		case action_choose_team_spawn_area:
		case decorator_sensor:
		case decorator_buy_service:
		case decorator_random_int:
			if ( node.output < 0 )
				return -1;
			break;
		default:
			break;
		}

		if ( node.kind == parallel || node.kind == selector || node.kind == sequencer )
		{
			KeyValues *children = kv->FindKey( "children" );
			if ( !children )
				return -1;
			int *link = &node.child;
			for ( KeyValues *it = children->GetFirstTrueSubKey(); it; it = it->GetNextTrueSubKey() )
			{
				*link = Add( it, depth + 1 );
				if ( *link < 0 )
					return -1;
				link = &nodes[*link].next;
			}
			return node.child < 0 ? -1 : index;
		}

		KeyValues *child = kv->FindKey( "child" );
		switch ( node.kind )
		{
		case subtree:
		{
			TextTree reader;
			child = kv->FindKey( "_module", true );
			if ( !reader.Load( kv->GetString( "file" ), child ) )
				return -1;
			break;
		}
		case decorator_bot_service:
		{
			KeyValues *list = kv->FindKey( "memory_to_expire" );
			if ( !list )
				return -1;
			for ( KeyValues *it = list->GetFirstTrueSubKey(); it; it = it->GetNextTrueSubKey() )
			{
				if ( memories == MaxMemories )
					return -1;
				Memory &m = expiry[memories++];
				m.slot = Slot( it->GetString( "key" ) );
				m.duration = it->GetFloat( "time" );
				m.distance = it->GetFloat( "distance" );
				if ( m.slot < 0 || m.duration <= 0 || m.distance < 0 )
					return -1;
			}
			break;
		}
		case decorator_sensor:
		{
			const char *sensor = kv->GetString( "entity_type_filter" );
			Kind shape = ParseKind( kv->GetString( "shape/type" ) );
			if ( ( FStrEq( sensor, "PLAYERS" ) && shape == sensor_shape_fov && FStrEq( kv->GetString( "team_filter" ), "ENEMY" ) )
				|| ( FStrEq( sensor, "NOISE" ) && shape == sensor_shape_sphere ) )
				known[shape] = true;
			else if ( !FStrEq( sensor, "DAMAGE" ) )
				return -1;
			break;
		}
		case decorator_tag_entity:
			if ( !FStrEq( kv->GetString( "operation_type" ), "BT_DECORATOR_TAG_ENTITY_SET" )
				|| kv->GetFloat( "expiration_time" ) <= 0 || memories == MaxMemories )
				return -1;
			expiry[memories++] = Memory{ node.output, kv->GetFloat( "expiration_time" ), 0 };
			break;
		case decorator_picker_dedup:
			if ( node.against < 0 )
				return -1;
			break;
		case action_wait:
			if ( kv->GetFloat( "wait_time_min", -1 ) < 0 || kv->GetFloat( "wait_time_max", -1 ) < kv->GetFloat( "wait_time_min" ) )
				return -1;
			break;
		case action_equip_item:
			if ( !FStrEq( kv->GetString( "item" ), "weapon_healthshot" ) )
				return -1;
			break;
		case action_pull_trigger:
			if ( kv->GetFloat( "ratio" ) != 1.0f )
				return -1;
			break;
		default:
			break;
		}
		if ( ( kv->FindKey( "input" ) || kv->FindKey( "destination" ) || kv->FindKey( "input_location" ) )
			&& node.input < 0 )
			return -1;
		if ( ( kv->FindKey( "output" ) && node.output < 0 ) || ( kv->FindKey( "ready" ) && node.ready < 0 ) )
			return -1;
		if ( child )
		{
			node.child = Add( child, depth + 1 );
			if ( node.child < 0 )
				return -1;
		}
		return index;
	}

	KeyValues *root, *profiles[8];
	bool known[Invalid];
	CUtlString names[MaxSlots];
};
}
