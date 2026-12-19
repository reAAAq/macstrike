#pragma once

// Local game integrations also work when SteamHTTP is unavailable. Drive one
// transfer per listener from the frame loop, without a thread or blocking wait.
#include <curl/curl.h>
#include <cstring>
#include <cstdlib>

class CLoopbackPost
{
public:
	CLoopbackPost() = default;
	CLoopbackPost( const CLoopbackPost & ) = delete;
	CLoopbackPost &operator=( const CLoopbackPost & ) = delete;
	~CLoopbackPost() { Reset(); }

	static bool Supports( const char *url )
	{
		const char prefix[] = "http://127.0.0.1:";
		if ( !url || strncmp( url, prefix, sizeof( prefix ) - 1 ) )
			return false;
		const char *port = url + sizeof( prefix ) - 1;
		size_t count = strspn( port, "0123456789" );
		if ( !count || count > 5 || ( port[count] && port[count] != '/' ) )
			return false;
		int value = atoi( port );
		return value > 0 && value <= 65535 && !strpbrk( url, " \t\r\n" );
	}

	bool Pending() const { return m_multi != nullptr; }

	void Reset()
	{
		if ( m_multi && m_easy )
			curl_multi_remove_handle( m_multi, m_easy );
		if ( m_easy )
			curl_easy_cleanup( m_easy );
		if ( m_multi )
			curl_multi_cleanup( m_multi );
		curl_slist_free_all( m_headers );
		m_headers = nullptr;
		m_multi = nullptr;
		m_easy = nullptr;
	}

	bool Start( const char *url, const char *body, long timeoutMs, const char *const *headers, long length = -1 )
	{
		if ( Pending() || !Supports( url ) )
			return false;

		m_easy = curl_easy_init();
		m_multi = curl_multi_init();
		if ( !m_easy || !m_multi )
			return Fail();

		for ( ; *headers; ++headers )
		{
			curl_slist *next = curl_slist_append( m_headers, *headers );
			if ( !next )
				return Fail();
			m_headers = next;
		}

		if ( curl_easy_setopt( m_easy, CURLOPT_URL, url ) ||
			curl_easy_setopt( m_easy, CURLOPT_PROXY, "" ) ||
			curl_easy_setopt( m_easy, CURLOPT_NOSIGNAL, 1L ) ||
			curl_easy_setopt( m_easy, CURLOPT_TIMEOUT_MS, timeoutMs ) ||
			curl_easy_setopt( m_easy, CURLOPT_HTTPHEADER, m_headers ) ||
			curl_easy_setopt( m_easy, CURLOPT_POSTFIELDSIZE, length ) ||
			curl_easy_setopt( m_easy, CURLOPT_COPYPOSTFIELDS, body ) ||
			curl_easy_setopt( m_easy, CURLOPT_WRITEFUNCTION, Discard ) ||
			curl_multi_add_handle( m_multi, m_easy ) != CURLM_OK )
			return Fail();
		return true;
	}

	// -1 while in progress, 0 on transport error, otherwise HTTP status.
	long Poll()
	{
		if ( !Pending() )
			return 0;
		int active = 0;
		long status = 0;
		if ( curl_multi_perform( m_multi, &active ) == CURLM_OK )
		{
			if ( active )
				return -1;
			int left;
			CURLMsg *result = curl_multi_info_read( m_multi, &left );
			if ( result && result->msg == CURLMSG_DONE && result->data.result == CURLE_OK )
				curl_easy_getinfo( m_easy, CURLINFO_RESPONSE_CODE, &status );
		}
		Reset();
		return status;
	}

private:
	static size_t Discard( char *, size_t size, size_t count, void * ) { return size * count; }
	bool Fail() { Reset(); return false; }
	CURL *m_easy = nullptr;
	CURLM *m_multi = nullptr;
	curl_slist *m_headers = nullptr;
};
