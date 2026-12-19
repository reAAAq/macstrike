// Text KV3 subset used by the classic deathmatch decision tree and skill presets.
#pragma once

#include "filesystem.h"
#include "tier1/keyvalues.h"
#include "tier1/characterset.h"
#include "tier1/utlbuffer.h"

namespace DeathmatchAI
{
class TextTree
{
public:
	bool Load( const char *path, KeyValues *out )
	{
		const char *ext = V_GetFileExtension( path );
		if ( !ext || V_strnicmp( path, "scripts/ai/", 11 ) || V_strstr( path, ".." )
			|| V_stricmp( ext, "kv3" ) )
			return false;

		CUtlBuffer buffer( 0, 0, CUtlBuffer::TEXT_BUFFER );
		if ( filesystem->Size( path, "GAME" ) > 256 * 1024 || !filesystem->ReadFile( path, "GAME", buffer ) || !buffer.TellPut() )
			return false;
		buffer.PutChar( 0 );
		m_cursor = (const char *)buffer.Base();
		if ( V_strncmp( m_cursor, "<!-- kv3 encoding:text:", 23 ) )
			return false;
		m_cursor = V_strstr( m_cursor, "-->" );
		if ( !m_cursor )
			return false;
		m_cursor += 3;
		CharacterSetBuild( &m_breaks, "{}[]=," );
		return Next() && Is( "{" ) && Read( out, false, 0 ) && !Next();
	}

private:
	// Use the engine's quoted-string and line-comment tokenizer. Only the
	// objects, nested arrays and scalars in the bot files are supported.
	bool Next()
	{
		bool overflow = false;
		m_cursor = V_ParseToken( m_cursor, m_token, sizeof( m_token ), &overflow, &m_breaks );
		return m_cursor && !overflow;
	}
	bool Is( const char *text ) const { return !V_strcmp( m_token, text ); }

	bool Read( KeyValues *parent, bool array, int depth )
	{
		if ( depth > 32 )
			return false;

		int index = 0;
		while ( Next() )
		{
			if ( Is( array ? "]" : "}" ) )
				return true;
			if ( Is( "," ) )
				continue;

			char key[128];
			if ( array )
				V_snprintf( key, sizeof( key ), "%d", index++ );
			else
			{
				if ( V_strlen( m_token ) >= sizeof( key ) || V_strstr( m_token, "/" ) )
					return false;
				V_strcpy_safe( key, m_token );
				if ( !Next() || !Is( "=" ) || !Next() )
					return false;
			}

			if ( Is( "{" ) || Is( "[" ) )
			{
				KeyValues *child = new KeyValues( key );
				parent->AddSubKey( child );
				if ( !Read( child, Is( "[" ), depth + 1 ) )
					return false;
			}
			else if ( Is( "=" ) || Is( "]" ) || Is( "}" ) )
				return false;
			else
				parent->SetString( key, m_token );
		}
		return false;
	}

	characterset_t m_breaks;
	char m_token[256];
	const char *m_cursor;
};

inline KeyValues *FindHealing( KeyValues *node )
{
	if ( FStrEq( node->GetString( "type" ), "subtree" ) && FStrEq( node->GetString( "name" ), "HealIfNeeded" ) )
		return node;

	for ( KeyValues *child = node->GetFirstTrueSubKey(); child; child = child->GetNextTrueSubKey() )
		if ( KeyValues *found = FindHealing( child ) )
			return found;
	return NULL;
}

struct HealingSequence
{
	int threshold;
	float minWait, maxWait;

	bool Load( const char *path )
	{
		KeyValues::AutoDelete root( "tree" ), heal( "heal" );
		TextTree reader;
		if ( !reader.Load( path, root ) )
			return false;

		KeyValues *ref = FindHealing( root );
		if ( !ref || !reader.Load( ref->GetString( "file" ), heal )
			|| !FStrEq( heal->GetString( "type" ), "decorator_need_healing" )
			|| !FStrEq( heal->GetString( "child/type" ), "sequencer" ) )
			return false;

		KeyValues *children = heal->FindKey( "child/children" );
		KeyValues *equip = children ? children->GetFirstTrueSubKey() : NULL;
		KeyValues *wait = equip ? equip->GetNextTrueSubKey() : NULL;
		KeyValues *trigger = wait ? wait->GetNextTrueSubKey() : NULL;
		if ( !trigger || trigger->GetNextTrueSubKey()
			|| !FStrEq( equip->GetString( "type" ), "action_equip_item" )
			|| !FStrEq( equip->GetString( "item" ), "weapon_healthshot" )
			|| !FStrEq( wait->GetString( "type" ), "action_wait" )
			|| !FStrEq( trigger->GetString( "type" ), "action_pull_trigger" )
			|| trigger->GetFloat( "ratio" ) != 1.0f )
			return false;

		threshold = heal->GetInt( "health_threshold" );
		minWait = wait->GetFloat( "wait_time_min", -1.0f );
		maxWait = wait->GetFloat( "wait_time_max", -1.0f );
		return threshold > 0 && minWait >= 0.0f && maxWait >= minWait;
	}
};
}
