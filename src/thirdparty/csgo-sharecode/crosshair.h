#pragma once
// Legacy v1 format adapted from AkiVer's csgo-sharecode (MIT, see LICENSE).
// https://github.com/akiver/csgo-sharecode/blob/6430552dc51e62a7dd14bf85abaca7e12aa93282/src/index.ts
// Use an 18-byte array in place of JavaScript BigInt.
#include <string.h>

namespace CrosshairCode
{
static const char alphabet[] = "ABCDEFGHJKLMNOPQRSTUVWXYZabcdefhijkmnopqrstuvwxyz23456789";
enum { radix = sizeof( alphabet ) - 1 };

struct Payload
{
	unsigned char bytes[18];

	unsigned char Checksum() const
	{
		unsigned char sum = 0;
		for ( int i = 1; i < 18; ++i )
			sum += bytes[i];
		return sum;
	}

	bool Decode( const char *code )
	{
		if ( strncmp( code, "CSGO-", 5 ) || strlen( code ) != 34 )
			return false;
		memset( bytes, 0, sizeof( bytes ) );
		for ( int i = 33; i >= 5; --i )
		{
			if ( ( i - 5 ) % 6 == 5 )
			{
				if ( code[i] != '-' )
					return false;
				continue;
			}
			const char *digit = strchr( alphabet, code[i] );
			if ( !digit )
				return false;
			unsigned carry = unsigned( digit - alphabet );
			for ( int j = 17; j >= 0; --j )
			{
				carry += bytes[j] * radix;
				bytes[j] = carry & 255;
				carry >>= 8;
			}
			if ( carry )
				return false;
		}
		return bytes[0] == Checksum() && bytes[1] == 1 &&
			( bytes[10] & 7 ) <= 5 && ( bytes[13] & 15 ) <= 11;
	}

	void Encode( char (&code)[35] ) const
	{
		unsigned char value[18];
		memcpy( value, bytes, sizeof( value ) );
		value[0] = Checksum();
		memcpy( code, "CSGO", 4 );
		int offset = 4;
		for ( int i = 0; i < 25; ++i )
		{
			if ( i % 5 == 0 )
				code[offset++] = '-';
			unsigned carry = 0;
			for ( auto &byte : value )
			{
				carry = ( carry << 8 ) + byte;
				byte = carry / radix;
				carry %= radix;
			}
			code[offset++] = alphabet[carry];
		}
		code[offset] = 0;
	}
};
}
