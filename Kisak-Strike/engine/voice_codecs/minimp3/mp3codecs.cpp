// Clean-room native arm64 / POSIX IVAudio ("VAudio002") MP3 stream decoder
// powered by CC0 public-domain minimp3 (with ARM64 NEON SIMD acceleration).
// Replaces legacy 32-bit proprietary Miles Sound System (vaudio_miles).

#include "interface.h"

#define MINIMP3_IMPLEMENTATION
#include "minimp3_ex.h"
#include "vaudio/ivaudio.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace
{

struct AudioStreamContext
{
	IAudioStreamEvent *pEventHandler;
	int nOffset;
};

size_t MiniMP3_ReadCallback( void *pBuf, size_t nSize, void *pUserData )
{
	AudioStreamContext *pStream = static_cast< AudioStreamContext * >( pUserData );
	if ( !pStream || !pStream->pEventHandler || nSize == 0 )
		return 0;

	int nRead = pStream->pEventHandler->StreamRequestData( pBuf, static_cast< int >( nSize ), pStream->nOffset );
	if ( nRead <= 0 )
		return 0;

	pStream->nOffset += nRead;
	return static_cast< size_t >( nRead );
}

int MiniMP3_SeekCallback( uint64_t unPosition, void *pUserData )
{
	AudioStreamContext *pStream = static_cast< AudioStreamContext * >( pUserData );
	if ( !pStream )
		return -1;

	pStream->nOffset = static_cast< int >( unPosition );
	return 0;
}

class CMiniMP3AudioStream : public IAudioStream
{
public:
	CMiniMP3AudioStream() : m_bOpened( false )
	{
		m_ctx.pEventHandler = NULL;
		m_ctx.nOffset = 0;
	}

	virtual ~CMiniMP3AudioStream()
	{
		if ( m_bOpened )
		{
			mp3dec_ex_close( &m_mp3d );
			m_bOpened = false;
		}
	}

	bool Init( IAudioStreamEvent *pHandler )
	{
		if ( !pHandler )
			return false;

		m_ctx.pEventHandler = pHandler;
		m_ctx.nOffset = 0;

		m_mp3io.read = &MiniMP3_ReadCallback;
		m_mp3io.read_data = &m_ctx;
		m_mp3io.seek = &MiniMP3_SeekCallback;
		m_mp3io.seek_data = &m_ctx;

		if ( mp3dec_ex_open_cb( &m_mp3d, &m_mp3io, MP3D_SEEK_TO_SAMPLE ) != 0 )
			return false;

		m_bOpened = true;
		if ( mp3dec_ex_seek( &m_mp3d, 0 ) != 0 )
			return false;

		return m_mp3d.info.hz > 0 && m_mp3d.info.channels > 0;
	}

	virtual int Decode( void *pBuffer, unsigned int unBufferSize )
	{
		if ( !m_bOpened || !pBuffer || unBufferSize < sizeof( mp3d_sample_t ) )
			return 0;

		size_t nSamplesRead = mp3dec_ex_read( &m_mp3d, static_cast< mp3d_sample_t * >( pBuffer ), unBufferSize / sizeof( mp3d_sample_t ) );
		return static_cast< int >( nSamplesRead * sizeof( mp3d_sample_t ) );
	}

	virtual int GetOutputBits()
	{
		return 16;
	}

	virtual int GetOutputRate()
	{
		return m_bOpened ? m_mp3d.info.hz : 44100;
	}

	virtual int GetOutputChannels()
	{
		return m_bOpened ? m_mp3d.info.channels : 2;
	}

	virtual unsigned int GetPosition()
	{
		return static_cast< unsigned int >( m_ctx.nOffset );
	}

	virtual void SetPosition( unsigned int unPosition )
	{
		m_ctx.nOffset = static_cast< int >( unPosition );
		if ( m_bOpened )
		{
			mp3dec_ex_seek( &m_mp3d, unPosition );
		}
	}

private:
	mp3dec_ex_t m_mp3d;
	mp3dec_io_t m_mp3io;
	AudioStreamContext m_ctx;
	bool m_bOpened;
};

class CMiniMP3VAudio : public IVAudio
{
public:
	virtual IAudioStream *CreateMP3StreamDecoder( IAudioStreamEvent *pEventHandler )
	{
		CMiniMP3AudioStream *pStream = new CMiniMP3AudioStream();
		if ( !pStream->Init( pEventHandler ) )
		{
			delete pStream;
			return NULL;
		}
		return pStream;
	}

	virtual void DestroyMP3StreamDecoder( IAudioStream *pDecoder )
	{
		delete pDecoder;
	}

	virtual void *CreateMilesAudioEngine()
	{
		return reinterpret_cast< void * >( 1 );
	}

	virtual void DestroyMilesAudioEngine( void * /*pEngine*/ )
	{
	}
};

} // namespace

// NOTE: S_Shutdown() in engine/audio/private/snd_dma.cpp calls `delete vaudio;`
// before unloading vaudio_miles, so CreateInterface must return a heap-allocated
// instance via EXPOSE_INTERFACE rather than a static EXPOSE_SINGLE_INTERFACE singleton.
EXPOSE_INTERFACE( CMiniMP3VAudio, IVAudio, VAUDIO_INTERFACE_VERSION );
