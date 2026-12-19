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
}
