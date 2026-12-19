//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "usermessages.h"
#include <bitbuf.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"
#include "tier0/microprofiler.h"

static ConVar cl_show_usermessage( "cl_show_usermessage", "0", 0, "Shows the incoming user messages for this client and dumps them out the type and size of the messages to the console. Setting this to 2 will display message contents as well" ); // filter incoming voice data

//-----------------------------------------------------------------------------
IUserMessageBinder::~IUserMessageBinder()
{
}


//-----------------------------------------------------------------------------
CUserMessages::CUserMessages()
{
	SetDefLessFunc( m_UserMessageBinderMap );
}

//-----------------------------------------------------------------------------
CUserMessages::~CUserMessages()
{
	m_UserMessageBinderMap.Purge();
}

static void TraceUserMessage( int type, const ::google::protobuf::Message &message )
{
	Msg( "DispatchUserMessage - %s(%d) bytes: %d\n", message.GetTypeName().c_str(), type, message.ByteSize() );
	if ( cl_show_usermessage.GetInt() > 1 )
		Msg( "%s", message.DebugString().c_str() );
}

// Older demos can carry data for panels that the offline client has not
// loaded. Decode it only for the existing console diagnostic. A bad optional
// payload must not change the success of an otherwise unhandled message.
template <typename Message>
static void TraceOptionalMessage( int type, int flags, int size, const void *data )
{
	extern int CL_GetHltvReplayDelay();
	if ( !cl_show_usermessage.GetBool() || ( flags && CL_GetHltvReplayDelay() ) )
		return;

	Message message;
	if ( size >= 0 && size <= NET_MAX_PAYLOAD && message.ParseFromArray( data, size ) )
		TraceUserMessage( type, message );
	else
		Msg( "CUserMessages: Invalid optional payload for %d\n", type );
}

static void TraceUnboundMessage( int type, int flags, int size, const void *data )
{
	switch ( type )
	{
	case CS_UM_RetakeUpdatePlayerCardList:
		return TraceOptionalMessage<CCSUsrMsg_RetakeUpdatePlayerCardList>( type, flags, size, data );
	case CS_UM_RetakeUpdatePlayerCardSelection:
		return TraceOptionalMessage<CCSUsrMsg_RetakeUpdatePlayerCardSelection>( type, flags, size, data );
	case CS_UM_RoundImpactScoreData:
		return TraceOptionalMessage<CCSUsrMsg_RoundImpactScoreData>( type, flags, size, data );
	case CS_UM_CurrentRoundOdds:
		return TraceOptionalMessage<CCSUsrMsg_CurrentRoundOdds>( type, flags, size, data );
	case CS_UM_DeepStats:
		return TraceOptionalMessage<CCSUsrMsg_DeepStats>( type, flags, size, data );
	default:
		DevMsg( "CUserMessages::DispatchUserMessage:  Unknown msg type %i\n", type );
	}
}

//-----------------------------------------------------------------------------
bool CUserMessages::DispatchUserMessage( int msg_type, int32 nPassthroughFlags, int size, const void *msg )
{
	UserMessageHandlerMap_t::IndexType_t index = m_UserMessageBinderMap.Find( msg_type );
	if ( index == UserMessageHandlerMap_t::InvalidIndex() )
	{
		TraceUnboundMessage( msg_type, nPassthroughFlags, size, msg );
		return true;
	}
		
	int nSlot = GET_ACTIVE_SPLITSCREEN_SLOT();

	if ( m_UserMessageBinderMap.Element( index )[ nSlot ].Count() == 0 )
	{
		// not hooking a usermessage is acceptable, pretend we parsed it
		return true;
	}

	IUserMessageBinder *pHandler = m_UserMessageBinderMap.Element( index )[ nSlot ][0];
	if ( !pHandler )
	{
		// not hooking a usermessage is acceptable, pretend we parsed it
		return true;
	}

	bool bSilentIgnore = false;
	::google::protobuf::Message *pMsg = pHandler->Parse( nPassthroughFlags, msg, size, bSilentIgnore );

	if ( bSilentIgnore )
	{
		if ( pMsg )
			delete pMsg;
		//DevMsg( "CUserMessages::DispatchUserMessage: Silently ignoring alt-timeline msg type %i\n", msg_type );
		return true;
	}

	if ( !pMsg )
	{
		DevMsg( "CUserMessages::DispatchUserMessage:  Parse error msg type=%i\n", msg_type );
		Assert( 0 );
		return false;
	}

	if ( cl_show_usermessage.GetBool() )
		TraceUserMessage( msg_type, *pMsg );

	bool result = true;
	FOR_EACH_VEC( m_UserMessageBinderMap.Element( index )[ nSlot ], i )
	{
		IUserMessageBinder *h = m_UserMessageBinderMap.Element( index )[ nSlot ][i];
		if ( h )
		{
			result = h->Invoke( pMsg );
		}

		if ( !result )
		{
			break;
		}
	}

	delete pMsg;

	return result;
}

//-----------------------------------------------------------------------------
void CUserMessages::BindMessage( IUserMessageBinder *pMessageBinder )
{
	if ( !pMessageBinder )
	{
		return;
	}

	int message = pMessageBinder->GetType();

	UserMessageHandlerMap_t::IndexType_t index = m_UserMessageBinderMap.Find( message );
	if ( index == UserMessageHandlerMap_t::InvalidIndex() )
	{
		index = m_UserMessageBinderMap.Insert( message );
		m_UserMessageBinderMap.Element( index ).SetCount( MAX_SPLITSCREEN_PLAYERS );
	}

	ASSERT_LOCAL_PLAYER_RESOLVABLE();

#ifdef DEBUG
	FOR_EACH_VEC( m_UserMessageBinderMap.Element( index )[ GET_ACTIVE_SPLITSCREEN_SLOT() ], j )
	{
		if( m_UserMessageBinderMap.Element( index )[ GET_ACTIVE_SPLITSCREEN_SLOT() ][ j ]->GetAbstractDelegate().IsEqual( pMessageBinder->GetAbstractDelegate() ) )
		{
			DevMsg( "CUserMessages::BindMessage called duplicate %d!!!\n", pMessageBinder->GetType() );
		}
	}
#endif

	m_UserMessageBinderMap.Element( index )[ GET_ACTIVE_SPLITSCREEN_SLOT() ].AddToTail( pMessageBinder );
}

//-----------------------------------------------------------------------------
bool CUserMessages::UnbindMessage( IUserMessageBinder *pMessageBinder )
{
	if ( !pMessageBinder )
	{
		return true;
	}

	int message = pMessageBinder->GetType();

	UserMessageHandlerMap_t::IndexType_t index = m_UserMessageBinderMap.Find( message );
	
	if ( index == UserMessageHandlerMap_t::InvalidIndex() )
	{
		return false;
	}

	for ( int split = 0; split < MAX_SPLITSCREEN_PLAYERS; ++split )
	{
		FOR_EACH_VEC( m_UserMessageBinderMap.Element( index )[ split ], i )
		{
			if ( m_UserMessageBinderMap.Element( index )[ split ][i] == pMessageBinder )
			{
				m_UserMessageBinderMap.Element( index )[ split ].Remove(i);
				return true;
			}
		}
	}
	return false;
}


//-----------------------------------------------------------------------------
// Singleton
CUserMessages *UserMessages()
{
	static CUserMessages g_UserMessages;
	return &g_UserMessages;
}

