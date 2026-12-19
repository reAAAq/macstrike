//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "audio/public/ivoicecodec.h"
#include <string.h>
#include "tier0/dbg.h"
#include "iframeencoder.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#ifndef min
	#define min(a,b) ((a) < (b) ? (a) : (b))
#endif





// VoiceCodec_Frame can be used to wrap a frame encoder for the engine. As it gets sound data, it will queue it
// until it has enough for a frame, then it will compress it. Same thing for decompression.
class VoiceCodec_Frame : public IVoiceCodec
{
public:
	enum {MAX_FRAMEBUFFER_SAMPLES=1024};

					VoiceCodec_Frame(IFrameEncoder *pEncoder)
					{
						m_nEncodeBufferSamples = 0;
						m_nRawBytes = m_nRawSamples = m_nEncodedBytes = 0;
						m_pFrameEncoder = pEncoder;
					}
		
	virtual			~VoiceCodec_Frame()
	{
		if(m_pFrameEncoder)
			m_pFrameEncoder->Release();
	}
	
	virtual bool	Init( int quality )
	{
		m_nEncodeBufferSamples = 0;
		m_nRawSamples = 0;
		if ( !m_pFrameEncoder || !m_pFrameEncoder->Init( quality, m_nRawBytes, m_nEncodedBytes ) ||
			 m_nRawBytes <= 0 || m_nRawBytes % BYTES_PER_SAMPLE != 0 ||
			 m_nRawBytes / BYTES_PER_SAMPLE > MAX_FRAMEBUFFER_SAMPLES || m_nEncodedBytes <= 0 )
			return false;

		m_nRawSamples = m_nRawBytes / BYTES_PER_SAMPLE;
		return true;
	}

	virtual void	Release()
	{
		delete this;
	}

	virtual int		Compress(const char *pUncompressedBytes, int nSamples, char *pCompressed, int maxCompressedBytes, bool bFinal)
	{
		if ( !m_nRawSamples || nSamples < 0 || maxCompressedBytes < 0 ||
			 ( nSamples && !pUncompressedBytes ) || ( maxCompressedBytes && !pCompressed ) )
			return 0;

		int nCompressedBytes = 0;
		while ( nSamples || m_nEncodeBufferSamples )
		{
			const int take = min( nSamples, m_nRawSamples - m_nEncodeBufferSamples );
			if ( take )
			{
				memcpy( m_EncodeBuffer + m_nEncodeBufferSamples, pUncompressedBytes, take * BYTES_PER_SAMPLE );
				m_nEncodeBufferSamples += take;
				pUncompressedBytes += take * BYTES_PER_SAMPLE;
				nSamples -= take;
			}
			if ( m_nEncodeBufferSamples < m_nRawSamples && !bFinal )
				break;
			if ( maxCompressedBytes - nCompressedBytes < m_nEncodedBytes )
				break; // Preserve the next frame for a subsequent call.
			if ( m_nEncodeBufferSamples < m_nRawSamples )
				memset( m_EncodeBuffer + m_nEncodeBufferSamples, 0, ( m_nRawSamples - m_nEncodeBufferSamples ) * BYTES_PER_SAMPLE );
			m_pFrameEncoder->EncodeFrame( (const char *)m_EncodeBuffer, pCompressed + nCompressedBytes );
			nCompressedBytes += m_nEncodedBytes;
			m_nEncodeBufferSamples = 0;
		}

		return nCompressedBytes;
	}

	virtual int		Decompress(const char *pCompressed, int compressedBytes, char *pUncompressed, int maxUncompressedBytes)
	{
		if ( !m_nRawSamples || !pUncompressed || compressedBytes <= 0 ||
			 compressedBytes % m_nEncodedBytes || maxUncompressedBytes < m_nRawBytes )
			return 0;

		int nDecompressedBytes = 0;
		int curCompressedByte = 0;
		while((compressedBytes - curCompressedByte)  >= m_nEncodedBytes && (maxUncompressedBytes - nDecompressedBytes) >= m_nRawBytes)
		{
			m_pFrameEncoder->DecodeFrame( pCompressed ? &pCompressed[curCompressedByte] : NULL, &pUncompressed[nDecompressedBytes]);
			curCompressedByte += m_nEncodedBytes;
			nDecompressedBytes += m_nRawBytes;
		}

		return nDecompressedBytes / BYTES_PER_SAMPLE;
	}

	virtual bool	ResetState()
	{
		m_nEncodeBufferSamples = 0;
		return m_nRawSamples && m_pFrameEncoder->ResetState();
	}


public:
	// The codec encodes and decodes samples in fixed-size blocks, so we queue up uncompressed and decompressed data 
	// until we have blocks large enough to give to the codec.
	short				m_EncodeBuffer[MAX_FRAMEBUFFER_SAMPLES];
	int					m_nEncodeBufferSamples;

	IFrameEncoder		*m_pFrameEncoder;
	int					m_nRawBytes, m_nRawSamples;
	int					m_nEncodedBytes;
};


IVoiceCodec* CreateVoiceCodec_Frame(IFrameEncoder *pEncoder)
{
	return new VoiceCodec_Frame(pEncoder);
}

