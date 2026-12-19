//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#undef fopen
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "voice_wavefile.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static void WriteDWord(FILE * fp, unsigned long val) 
{
	fwrite( &val, 4, 1, fp );
}

static void WriteWord(FILE * fp, unsigned short val) 
{
	fwrite( &val, 2, 1, fp );
}



bool ReadWaveFile(
	const char *pFilename,
	char *&pData,
	int &nDataBytes,
	int &wBitsPerSample,
	int &nChannels,
	int &nSamplesPerSec)
{
	FILE * fp = fopen(pFilename, "rb");
	if(!fp)
		return false;

	// Canonical PCM WAV as written below. Both supported macOS targets
	// are little endian. Do not consume a second DWORD after dataSize.
	struct Header
	{
		char riff[4];
		uint32_t riffSize;
		char wave[4], fmt[4];
		uint32_t fmtSize;
		uint16_t format, channels;
		uint32_t sampleRate, byteRate;
		uint16_t blockAlign, bitsPerSample;
		char data[4];
		uint32_t dataSize;
	} hdr;
	static_assert( sizeof( Header ) == 44, "Unexpected WAV header padding" );
	if ( fread( &hdr, sizeof( hdr ), 1, fp ) != 1 ||
		 memcmp( hdr.riff, "RIFF", 4 ) || memcmp( hdr.wave, "WAVE", 4 ) ||
		 memcmp( hdr.fmt, "fmt ", 4 ) || memcmp( hdr.data, "data", 4 ) ||
		 hdr.fmtSize != 16 || hdr.format != 1 || hdr.channels != 1 ||
		 hdr.bitsPerSample != 16 || hdr.blockAlign != 2 ||
		 !hdr.sampleRate || hdr.sampleRate > 192000 || hdr.byteRate != 2 * hdr.sampleRate ||
		 !hdr.dataSize || hdr.dataSize % 2 || hdr.dataSize > 64 * 1024 * 1024 ||
		 hdr.riffSize != hdr.dataSize + sizeof( hdr ) - 8 ||
		 fseek( fp, 0, SEEK_END ) || ftell( fp ) != (long)(sizeof( hdr ) + hdr.dataSize) ||
		 fseek( fp, sizeof( hdr ), SEEK_SET ) )
	{
		fclose( fp );
		return false;
	}
	char *samples = new char[hdr.dataSize];
	bool ok = samples && fread( samples, hdr.dataSize, 1, fp ) == 1;
	fclose( fp );
	if ( !ok )
	{
		delete [] samples;
		return false;
	}
	pData = samples;
	nDataBytes = hdr.dataSize;
	nChannels = hdr.channels;
	nSamplesPerSec = hdr.sampleRate;
	wBitsPerSample = hdr.bitsPerSample;
	return true;
}

bool WriteWaveFile(
	const char *pFilename, 
	const char *pData, 
	int nBytes, 
	int wBitsPerSample, 
	int nChannels, 
	int nSamplesPerSec)
{
	FILE * fp = fopen(pFilename, "wb");
	if(!fp)
		return false;

	// Write the RIFF chunk.
	fwrite("RIFF", 4, 1, fp);
	WriteDWord(fp, 0);
	fwrite("WAVE", 4, 1, fp);
	

	// Write the FORMAT chunk.
	fwrite("fmt ", 4, 1, fp);
	
	WriteDWord(fp, 0x10);
	WriteWord(fp, 1);	// WAVE_FORMAT_PCM
	WriteWord(fp, (unsigned short)nChannels);	
	WriteDWord(fp, (unsigned long)nSamplesPerSec);
	WriteDWord(fp, (unsigned long)((wBitsPerSample / 8) * nChannels * nSamplesPerSec));
	WriteWord(fp, (unsigned short)((wBitsPerSample / 8) * nChannels));
	WriteWord(fp, (unsigned short)wBitsPerSample);

	// Write the DATA chunk.
	fwrite("data", 4, 1, fp);
	WriteDWord(fp, (unsigned long)nBytes);
	fwrite(pData, nBytes, 1, fp);


	// Go back and write the length of the riff file.
	unsigned long dwVal = ftell(fp) - 8;
	fseek( fp, 4, SEEK_SET );
	WriteDWord(fp, dwVal);

	fclose(fp);
	return true;
}


