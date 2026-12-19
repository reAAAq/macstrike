// Compare the exported Source codec to Xiph's native custom-mode API.
// Use a synthetic signal. This test neither opens a mic nor loads a map.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include "celt.h"
#include "ivoicecodec.h"

#define CHECK(expr) do { if ( !(expr) ) { \
	fprintf( stderr, "line %d failed: %s\n", __LINE__, #expr ); exit(1); } } while (0)

static void CheckMode( IVoiceCodec *codec, int version, int rate, int count, int bytes )
{
	CHECK( codec->Init( version ) );
	int err;
	CELTMode *mode = celt_mode_create( rate, count, &err );
	CHECK( mode && err == CELT_OK );
	CELTEncoder *encoder = celt_encoder_create_custom( mode, 1, &err );
	CHECK( encoder && err == CELT_OK );
	CELTDecoder *decoder = celt_decoder_create_custom( mode, 1, &err );
	CHECK( decoder && err == CELT_OK );
	// Source resets at stream start. Xiph resets its tonal average to a
	// different value than the constructor in floating point builds.
	CHECK( celt_encoder_ctl( encoder, CELT_RESET_STATE_REQUEST ) == CELT_OK );
	CHECK( celt_decoder_ctl( decoder, CELT_RESET_STATE_REQUEST ) == CELT_OK );

	celt_int16 pcm[1024], decoded[512];
	const char *input = (const char *)pcm;
	for ( int i = 0; i < count * 2; ++i )
		pcm[i] = (celt_int16)(14000 * sin( i * 0.18 ) + 3500 * cos( i * 0.055 ));
	const int raw = count * sizeof(celt_int16);
	unsigned char reference[240];
	char wire[241] = {}, output[2050] = {};
	wire[bytes * 2] = output[raw * 2 + 1] = 42;
	CHECK( codec->Compress( NULL, 1, wire, bytes, false ) == 0 );
	CHECK( codec->Compress( input, -1, wire, bytes, false ) == 0 );
	CHECK( codec->Compress( input, 1, wire, bytes, false ) == 0 );
	CHECK( codec->ResetState() ); // Must discard queued samples.
	CHECK( codec->Compress( input, count - 1, wire, bytes, false ) == 0 );
	CHECK( codec->Compress( input + raw - 2, count + 1, wire, 2 * bytes, false ) == 2 * bytes );
	CHECK( wire[2 * bytes] == 42 );
	for ( int n = 0; n < 2; ++n )
		CHECK( celt_encode( encoder, pcm + n * count, count, reference + n * bytes, bytes ) == bytes );
	CHECK( !memcmp( reference, wire, bytes * 2 ) );
	CHECK( codec->Decompress( wire, bytes - 1, output, raw ) == 0 );
	CHECK( codec->Decompress( wire, bytes, output, raw - 1 ) == 0 );
	CHECK( codec->Decompress( wire, bytes, NULL, raw ) == 0 );
	CHECK( codec->Decompress( (const char *)reference, 2 * bytes, output + 1, raw * 2 ) == 2 * count );
	CHECK( output[0] == 0 && output[2 * raw + 1] == 42 );
	for ( int n = 0; n < 2; ++n )
	{
		CHECK( celt_decode( decoder, reference + n * bytes, bytes, decoded, count ) >= 0 );
		CHECK( !memcmp( decoded, output + 1 + n * raw, raw ) );
	}
	CHECK( codec->Decompress( NULL, bytes, output, raw ) == count );
	float lost[512] = {};
	CHECK( celt_decode_float( decoder, NULL, 0, lost, count ) >= 0 );
	bool audible = false;
	for ( int i = 0; i < count; ++i )
	{
		decoded[i] = (celt_int16)lrintf( fminf( 32767.f, fmaxf( -32768.f, lost[i] * 32768.f ) ) );
		audible |= decoded[i] != 0;
	}
	CHECK( audible && !memcmp( decoded, output, raw ) );

	CHECK( codec->ResetState() );
	CHECK( codec->Compress( input, count, wire, bytes - 1, false ) == 0 );
	CHECK( codec->Compress( NULL, 0, wire, bytes, true ) == bytes );
	CHECK( !memcmp( wire, reference, bytes ) );
	memset( pcm + 13, 0, raw - 26 );
	// Test padding with fresh state on both sides.
	CHECK( codec->ResetState() );
	CHECK( celt_encoder_ctl( encoder, CELT_RESET_STATE_REQUEST ) == CELT_OK );
	CHECK( codec->Compress( input, 13, wire, bytes, true ) == bytes );
	CHECK( celt_encode( encoder, pcm, count, reference, bytes ) == bytes );
	CHECK( !memcmp( wire, reference, bytes ) );
	CHECK( codec->Compress( NULL, 0, wire, bytes, true ) == 0 );
	celt_decoder_destroy( decoder );
	celt_encoder_destroy( encoder );
	celt_mode_destroy( mode );
	printf( "v%d: %d Hz, %d samples, %d bytes OK\n", version, rate, count, bytes );
}

int main( int argc, char **argv )
{
	CHECK( argc == 2 );
	void *module = dlopen( argv[1], RTLD_NOW | RTLD_LOCAL );
	if ( !module )
		fprintf( stderr, "%s\n", dlerror() );
	CHECK( module );
	CreateInterfaceFn factory = (CreateInterfaceFn)dlsym( module, "CreateInterface" );
	CHECK( factory && !factory( "bogus_codec", NULL ) );
	IVoiceCodec *codec = (IVoiceCodec *)factory( "vaudio_celt", NULL );
	CHECK( codec );
	CHECK( !codec->ResetState() && !codec->Init( -1 ) );
	CheckMode( codec, 0, 44100, 256, 120 );
	CheckMode( codec, 1, 22050, 120, 60 );
	CheckMode( codec, 2, 22050, 256, 60 );
	CheckMode( codec, 3, 22050, 512, 64 );
	CHECK( !codec->Init( 4 ) );
	char buf[64] = {};
	CHECK( !codec->Decompress( buf, 64, buf, 64 ) && !codec->ResetState() );
	codec->Release();
	dlclose( module );
	return 0;
}
