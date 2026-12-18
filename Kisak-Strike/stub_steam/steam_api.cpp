// Clean-room open-source offline/LAN Steamworks SDK stub for macOS arm64 / POSIX
#define _CRT_SECURE_NO_WARNINGS
#define STEAM_API_EXPORTS
#include <cstring>
#include "steam/steam_api.h"
#include "steam/isteamgamecoordinator.h"
#include "steam/isteamgameserver.h"
#include "steam/isteamgameserverstats.h"
#include "steam/isteamcontentserver.h"

class CStub_ISteamUser : public ISteamUser
{
public:
    virtual HSteamUser GetHSteamUser() { return 1; }
    virtual bool BLoggedOn() { return true; }
    virtual CSteamID GetSteamID() { return CSteamID( 1, k_EUniversePublic, k_EAccountTypeIndividual ); }
    virtual int InitiateGameConnection( void *pAuthBlob, int cbMaxAuthBlob, CSteamID steamIDGameServer, uint32 unIPServer, uint16 usPortServer, bool bSecure ) { return (int)0; }
    virtual void TerminateGameConnection( uint32 unIPServer, uint16 usPortServer ) {  }
    virtual void TrackAppUsageEvent( CGameID gameID, int eAppUsageEvent, const char *pchExtraInfo = "" ) {  }
    virtual bool GetUserDataFolder( char *pchBuffer, int cubBuffer ) { return false; }
    virtual void StartVoiceRecording( ) {  }
    virtual void StopVoiceRecording( ) {  }
    virtual EVoiceResult GetAvailableVoice( uint32 *pcbCompressed, uint32 *pcbUncompressed, uint32 nUncompressedVoiceDesiredSampleRate ) { return (EVoiceResult)0; }
    virtual EVoiceResult GetVoice( bool bWantCompressed, void *pDestBuffer, uint32 cbDestBufferSize, uint32 *nBytesWritten, bool bWantUncompressed, void *pUncompressedDestBuffer, uint32 cbUncompressedDestBufferSize, uint32 *nUncompressBytesWritten, uint32 nUncompressedVoiceDesiredSampleRate ) { return (EVoiceResult)0; }
    virtual EVoiceResult DecompressVoice( const void *pCompressed, uint32 cbCompressed, void *pDestBuffer, uint32 cbDestBufferSize, uint32 *nBytesWritten, uint32 nDesiredSampleRate ) { return (EVoiceResult)0; }
    virtual uint32 GetVoiceOptimalSampleRate() { return (uint32)0; }
    virtual HAuthTicket GetAuthSessionTicket( void *pTicket, int cbMaxTicket, uint32 *pcbTicket ) { return (HAuthTicket)0; }
    virtual EBeginAuthSessionResult BeginAuthSession( const void *pAuthTicket, int cbAuthTicket, CSteamID steamID ) { return (EBeginAuthSessionResult)0; }
    virtual void EndAuthSession( CSteamID steamID ) {  }
    virtual void CancelAuthTicket( HAuthTicket hAuthTicket ) {  }
    virtual EUserHasLicenseForAppResult UserHasLicenseForApp( CSteamID steamID, AppId_t appID ) { return (EUserHasLicenseForAppResult)0; }
    virtual bool BIsBehindNAT() { return (bool)0; }
    virtual void AdvertiseGame( CSteamID steamIDGameServer, uint32 unIPServer, uint16 usPortServer ) {  }
    virtual SteamAPICall_t RequestEncryptedAppTicket( void *pDataToInclude, int cbDataToInclude ) { return (SteamAPICall_t)0; }
    virtual bool GetEncryptedAppTicket( void *pTicket, int cbMaxTicket, uint32 *pcbTicket ) { return (bool)0; }
    virtual int GetGameBadgeLevel( int nSeries, bool bFoil ) { return (int)0; }
    virtual int GetPlayerSteamLevel() { return (int)0; }
    virtual SteamAPICall_t RequestStoreAuthURL( const char *pchRedirectURL ) { return (SteamAPICall_t)0; }
    virtual bool BIsPhoneVerified() { return (bool)0; }
    virtual bool BIsTwoFactorEnabled() { return (bool)0; }
};
static CStub_ISteamUser g_Stub_ISteamUser;

class CStub_ISteamFriends : public ISteamFriends
{
public:
    virtual const char *GetPersonaName() { return "KisakMacARM64"; }
    virtual SteamAPICall_t SetPersonaName( const char *pchPersonaName ) { return (SteamAPICall_t)0; }
    virtual EPersonaState GetPersonaState() { return k_EPersonaStateOnline; }
    virtual int GetFriendCount( int iFriendFlags ) { return (int)0; }
    virtual CSteamID GetFriendByIndex( int iFriend, int iFriendFlags ) { return CSteamID(); }
    virtual EFriendRelationship GetFriendRelationship( CSteamID steamIDFriend ) { return (EFriendRelationship)0; }
    virtual EPersonaState GetFriendPersonaState( CSteamID steamIDFriend ) { return (EPersonaState)0; }
    virtual const char *GetFriendPersonaName( CSteamID steamIDFriend ) { return ""; }
    virtual bool GetFriendGamePlayed( CSteamID steamIDFriend, OUT_STRUCT() FriendGameInfo_t *pFriendGameInfo ) { return (bool)0; }
    virtual const char *GetFriendPersonaNameHistory( CSteamID steamIDFriend, int iPersonaName ) { return ""; }
    virtual int GetFriendSteamLevel( CSteamID steamIDFriend ) { return (int)0; }
    virtual const char *GetPlayerNickname( CSteamID steamIDPlayer ) { return ""; }
    virtual int GetFriendsGroupCount() { return (int)0; }
    virtual FriendsGroupID_t GetFriendsGroupIDByIndex( int iFG ) { return (FriendsGroupID_t)0; }
    virtual const char *GetFriendsGroupName( FriendsGroupID_t friendsGroupID ) { return ""; }
    virtual int GetFriendsGroupMembersCount( FriendsGroupID_t friendsGroupID ) { return (int)0; }
    virtual void GetFriendsGroupMembersList( FriendsGroupID_t friendsGroupID, OUT_ARRAY_CALL(nMembersCount, GetFriendsGroupMembersCount, friendsGroupID ) CSteamID *pOutSteamIDMembers, int nMembersCount ) {  }
    virtual bool HasFriend( CSteamID steamIDFriend, int iFriendFlags ) { return (bool)0; }
    virtual int GetClanCount() { return (int)0; }
    virtual CSteamID GetClanByIndex( int iClan ) { return CSteamID(); }
    virtual const char *GetClanName( CSteamID steamIDClan ) { return ""; }
    virtual const char *GetClanTag( CSteamID steamIDClan ) { return ""; }
    virtual bool GetClanActivityCounts( CSteamID steamIDClan, int *pnOnline, int *pnInGame, int *pnChatting ) { return (bool)0; }
    virtual SteamAPICall_t DownloadClanActivityCounts( ARRAY_COUNT(cClansToRequest) CSteamID *psteamIDClans, int cClansToRequest ) { return (SteamAPICall_t)0; }
    virtual int GetFriendCountFromSource( CSteamID steamIDSource ) { return (int)0; }
    virtual CSteamID GetFriendFromSourceByIndex( CSteamID steamIDSource, int iFriend ) { return CSteamID(); }
    virtual bool IsUserInSource( CSteamID steamIDUser, CSteamID steamIDSource ) { return (bool)0; }
    virtual void SetInGameVoiceSpeaking( CSteamID steamIDUser, bool bSpeaking ) {  }
    virtual void ActivateGameOverlay( const char *pchDialog ) {  }
    virtual void ActivateGameOverlayToUser( const char *pchDialog, CSteamID steamID ) {  }
    virtual void ActivateGameOverlayToWebPage( const char *pchURL ) {  }
    virtual void ActivateGameOverlayToStore( AppId_t nAppID, EOverlayToStoreFlag eFlag ) {  }
    virtual void SetPlayedWith( CSteamID steamIDUserPlayedWith ) {  }
    virtual void ActivateGameOverlayInviteDialog( CSteamID steamIDLobby ) {  }
    virtual int GetSmallFriendAvatar( CSteamID steamIDFriend ) { return (int)0; }
    virtual int GetMediumFriendAvatar( CSteamID steamIDFriend ) { return (int)0; }
    virtual int GetLargeFriendAvatar( CSteamID steamIDFriend ) { return (int)0; }
    virtual bool RequestUserInformation( CSteamID steamIDUser, bool bRequireNameOnly ) { return (bool)0; }
    virtual SteamAPICall_t RequestClanOfficerList( CSteamID steamIDClan ) { return (SteamAPICall_t)0; }
    virtual CSteamID GetClanOwner( CSteamID steamIDClan ) { return CSteamID(); }
    virtual int GetClanOfficerCount( CSteamID steamIDClan ) { return (int)0; }
    virtual CSteamID GetClanOfficerByIndex( CSteamID steamIDClan, int iOfficer ) { return CSteamID(); }
    virtual uint32 GetUserRestrictions() { return (uint32)0; }
    virtual bool SetRichPresence( const char *pchKey, const char *pchValue ) { return (bool)0; }
    virtual void ClearRichPresence() {  }
    virtual const char *GetFriendRichPresence( CSteamID steamIDFriend, const char *pchKey ) { return ""; }
    virtual int GetFriendRichPresenceKeyCount( CSteamID steamIDFriend ) { return (int)0; }
    virtual const char *GetFriendRichPresenceKeyByIndex( CSteamID steamIDFriend, int iKey ) { return ""; }
    virtual void RequestFriendRichPresence( CSteamID steamIDFriend ) {  }
    virtual bool InviteUserToGame( CSteamID steamIDFriend, const char *pchConnectString ) { return (bool)0; }
    virtual int GetCoplayFriendCount() { return (int)0; }
    virtual CSteamID GetCoplayFriend( int iCoplayFriend ) { return CSteamID(); }
    virtual int GetFriendCoplayTime( CSteamID steamIDFriend ) { return (int)0; }
    virtual AppId_t GetFriendCoplayGame( CSteamID steamIDFriend ) { return (AppId_t)0; }
    virtual SteamAPICall_t JoinClanChatRoom( CSteamID steamIDClan ) { return (SteamAPICall_t)0; }
    virtual bool LeaveClanChatRoom( CSteamID steamIDClan ) { return (bool)0; }
    virtual int GetClanChatMemberCount( CSteamID steamIDClan ) { return (int)0; }
    virtual CSteamID GetChatMemberByIndex( CSteamID steamIDClan, int iUser ) { return CSteamID(); }
    virtual bool SendClanChatMessage( CSteamID steamIDClanChat, const char *pchText ) { return (bool)0; }
    virtual int GetClanChatMessage( CSteamID steamIDClanChat, int iMessage, void *prgchText, int cchTextMax, EChatEntryType *peChatEntryType, OUT_STRUCT() CSteamID *psteamidChatter ) { return (int)0; }
    virtual bool IsClanChatAdmin( CSteamID steamIDClanChat, CSteamID steamIDUser ) { return (bool)0; }
    virtual bool IsClanChatWindowOpenInSteam( CSteamID steamIDClanChat ) { return (bool)0; }
    virtual bool OpenClanChatWindowInSteam( CSteamID steamIDClanChat ) { return (bool)0; }
    virtual bool CloseClanChatWindowInSteam( CSteamID steamIDClanChat ) { return (bool)0; }
    virtual bool SetListenForFriendsMessages( bool bInterceptEnabled ) { return (bool)0; }
    virtual bool ReplyToFriendMessage( CSteamID steamIDFriend, const char *pchMsgToSend ) { return (bool)0; }
    virtual int GetFriendMessage( CSteamID steamIDFriend, int iMessageID, void *pvData, int cubData, EChatEntryType *peChatEntryType ) { return (int)0; }
    virtual SteamAPICall_t GetFollowerCount( CSteamID steamID ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t IsFollowing( CSteamID steamID ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t EnumerateFollowingList( uint32 unStartIndex ) { return (SteamAPICall_t)0; }
};
static CStub_ISteamFriends g_Stub_ISteamFriends;

class CStub_ISteamUtils : public ISteamUtils
{
public:
    virtual uint32 GetSecondsSinceAppActive() { return (uint32)0; }
    virtual uint32 GetSecondsSinceComputerActive() { return (uint32)0; }
    virtual EUniverse GetConnectedUniverse() { return (EUniverse)0; }
    virtual uint32 GetServerRealTime() { return (uint32)0; }
    virtual const char *GetIPCountry() { return "US"; }
    virtual bool GetImageSize( int iImage, uint32 *pnWidth, uint32 *pnHeight ) { return (bool)0; }
    virtual bool GetImageRGBA( int iImage, uint8 *pubDest, int nDestBufferSize ) { return (bool)0; }
    virtual bool GetCSERIPPort( uint32 *unIP, uint16 *usPort ) { return (bool)0; }
    virtual uint8 GetCurrentBatteryPower() { return (uint8)0; }
    virtual uint32 GetAppID() { return 730; }
    virtual void SetOverlayNotificationPosition( ENotificationPosition eNotificationPosition ) {  }
    virtual bool IsAPICallCompleted( SteamAPICall_t hSteamAPICall, bool *pbFailed ) { return (bool)0; }
    virtual ESteamAPICallFailure GetAPICallFailureReason( SteamAPICall_t hSteamAPICall ) { return (ESteamAPICallFailure)0; }
    virtual bool GetAPICallResult( SteamAPICall_t hSteamAPICall, void *pCallback, int cubCallback, int iCallbackExpected, bool *pbFailed ) { return (bool)0; }
    virtual void RunFrame() {  }
    virtual uint32 GetIPCCallCount() { return (uint32)0; }
    virtual void SetWarningMessageHook( SteamAPIWarningMessageHook_t pFunction ) {  }
    virtual bool IsOverlayEnabled() { return (bool)0; }
    virtual bool BOverlayNeedsPresent() { return (bool)0; }
    virtual SteamAPICall_t CheckFileSignature( const char *szFileName ) { return (SteamAPICall_t)0; }
    virtual bool ShowGamepadTextInput( EGamepadTextInputMode eInputMode, EGamepadTextInputLineMode eLineInputMode, const char *pchDescription, uint32 unCharMax, const char *pchExistingText ) { return (bool)0; }
    virtual uint32 GetEnteredGamepadTextLength() { return (uint32)0; }
    virtual bool GetEnteredGamepadTextInput( char *pchText, uint32 cchText ) { return (bool)0; }
    virtual const char *GetSteamUILanguage() { return ""; }
    virtual bool IsSteamRunningInVR() { return (bool)0; }
    virtual void SetOverlayNotificationInset( int nHorizontalInset, int nVerticalInset ) {  }
    virtual bool IsSteamInBigPictureMode() { return (bool)0; }
    virtual void StartVRDashboard() {  }
};
static CStub_ISteamUtils g_Stub_ISteamUtils;

class CStub_ISteamMatchmaking : public ISteamMatchmaking
{
public:
    virtual int GetFavoriteGameCount() { return (int)0; }
    virtual bool GetFavoriteGame( int iGame, AppId_t *pnAppID, uint32 *pnIP, uint16 *pnConnPort, uint16 *pnQueryPort, uint32 *punFlags, uint32 *pRTime32LastPlayedOnServer ) { return (bool)0; }
    virtual int AddFavoriteGame( AppId_t nAppID, uint32 nIP, uint16 nConnPort, uint16 nQueryPort, uint32 unFlags, uint32 rTime32LastPlayedOnServer ) { return (int)0; }
    virtual bool RemoveFavoriteGame( AppId_t nAppID, uint32 nIP, uint16 nConnPort, uint16 nQueryPort, uint32 unFlags ) { return (bool)0; }
    virtual SteamAPICall_t RequestLobbyList() { return (SteamAPICall_t)0; }
    virtual void AddRequestLobbyListStringFilter( const char *pchKeyToMatch, const char *pchValueToMatch, ELobbyComparison eComparisonType ) {  }
    virtual void AddRequestLobbyListNumericalFilter( const char *pchKeyToMatch, int nValueToMatch, ELobbyComparison eComparisonType ) {  }
    virtual void AddRequestLobbyListNearValueFilter( const char *pchKeyToMatch, int nValueToBeCloseTo ) {  }
    virtual void AddRequestLobbyListFilterSlotsAvailable( int nSlotsAvailable ) {  }
    virtual void AddRequestLobbyListDistanceFilter( ELobbyDistanceFilter eLobbyDistanceFilter ) {  }
    virtual void AddRequestLobbyListResultCountFilter( int cMaxResults ) {  }
    virtual void AddRequestLobbyListCompatibleMembersFilter( CSteamID steamIDLobby ) {  }
    virtual CSteamID GetLobbyByIndex( int iLobby ) { return CSteamID(); }
    virtual SteamAPICall_t CreateLobby( ELobbyType eLobbyType, int cMaxMembers ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t JoinLobby( CSteamID steamIDLobby ) { return (SteamAPICall_t)0; }
    virtual void LeaveLobby( CSteamID steamIDLobby ) {  }
    virtual bool InviteUserToLobby( CSteamID steamIDLobby, CSteamID steamIDInvitee ) { return (bool)0; }
    virtual int GetNumLobbyMembers( CSteamID steamIDLobby ) { return (int)0; }
    virtual CSteamID GetLobbyMemberByIndex( CSteamID steamIDLobby, int iMember ) { return CSteamID(); }
    virtual const char *GetLobbyData( CSteamID steamIDLobby, const char *pchKey ) { return ""; }
    virtual bool SetLobbyData( CSteamID steamIDLobby, const char *pchKey, const char *pchValue ) { return (bool)0; }
    virtual int GetLobbyDataCount( CSteamID steamIDLobby ) { return (int)0; }
    virtual bool GetLobbyDataByIndex( CSteamID steamIDLobby, int iLobbyData, char *pchKey, int cchKeyBufferSize, char *pchValue, int cchValueBufferSize ) { return (bool)0; }
    virtual bool DeleteLobbyData( CSteamID steamIDLobby, const char *pchKey ) { return (bool)0; }
    virtual const char *GetLobbyMemberData( CSteamID steamIDLobby, CSteamID steamIDUser, const char *pchKey ) { return ""; }
    virtual void SetLobbyMemberData( CSteamID steamIDLobby, const char *pchKey, const char *pchValue ) {  }
    virtual bool SendLobbyChatMsg( CSteamID steamIDLobby, const void *pvMsgBody, int cubMsgBody ) { return (bool)0; }
    virtual int GetLobbyChatEntry( CSteamID steamIDLobby, int iChatID, OUT_STRUCT() CSteamID *pSteamIDUser, void *pvData, int cubData, EChatEntryType *peChatEntryType ) { return (int)0; }
    virtual bool RequestLobbyData( CSteamID steamIDLobby ) { return (bool)0; }
    virtual void SetLobbyGameServer( CSteamID steamIDLobby, uint32 unGameServerIP, uint16 unGameServerPort, CSteamID steamIDGameServer ) {  }
    virtual bool GetLobbyGameServer( CSteamID steamIDLobby, uint32 *punGameServerIP, uint16 *punGameServerPort, OUT_STRUCT() CSteamID *psteamIDGameServer ) { return (bool)0; }
    virtual bool SetLobbyMemberLimit( CSteamID steamIDLobby, int cMaxMembers ) { return (bool)0; }
    virtual int GetLobbyMemberLimit( CSteamID steamIDLobby ) { return (int)0; }
    virtual bool SetLobbyType( CSteamID steamIDLobby, ELobbyType eLobbyType ) { return (bool)0; }
    virtual bool SetLobbyJoinable( CSteamID steamIDLobby, bool bLobbyJoinable ) { return (bool)0; }
    virtual CSteamID GetLobbyOwner( CSteamID steamIDLobby ) { return CSteamID(); }
    virtual bool SetLobbyOwner( CSteamID steamIDLobby, CSteamID steamIDNewOwner ) { return (bool)0; }
    virtual bool SetLinkedLobby( CSteamID steamIDLobby, CSteamID steamIDLobbyDependent ) { return (bool)0; }
    virtual void CheckForPSNGameBootInvite( unsigned int iGameBootAttributes ) {  }
};
static CStub_ISteamMatchmaking g_Stub_ISteamMatchmaking;

class CStub_ISteamMatchmakingServers : public ISteamMatchmakingServers
{
public:
    virtual HServerListRequest RequestInternetServerList( AppId_t iApp, ARRAY_COUNT(nFilters) MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse *pRequestServersResponse ) { return (HServerListRequest)0; }
    virtual HServerListRequest RequestLANServerList( AppId_t iApp, ISteamMatchmakingServerListResponse *pRequestServersResponse ) { return (HServerListRequest)0; }
    virtual HServerListRequest RequestFriendsServerList( AppId_t iApp, ARRAY_COUNT(nFilters) MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse *pRequestServersResponse ) { return (HServerListRequest)0; }
    virtual HServerListRequest RequestFavoritesServerList( AppId_t iApp, ARRAY_COUNT(nFilters) MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse *pRequestServersResponse ) { return (HServerListRequest)0; }
    virtual HServerListRequest RequestHistoryServerList( AppId_t iApp, ARRAY_COUNT(nFilters) MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse *pRequestServersResponse ) { return (HServerListRequest)0; }
    virtual HServerListRequest RequestSpectatorServerList( AppId_t iApp, ARRAY_COUNT(nFilters) MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters, ISteamMatchmakingServerListResponse *pRequestServersResponse ) { return (HServerListRequest)0; }
    virtual void ReleaseRequest( HServerListRequest hServerListRequest ) {  }
    virtual gameserveritem_t *GetServerDetails( HServerListRequest hRequest, int iServer ) { return nullptr; }
    virtual void CancelQuery( HServerListRequest hRequest ) {  }
    virtual void RefreshQuery( HServerListRequest hRequest ) {  }
    virtual bool IsRefreshing( HServerListRequest hRequest ) { return (bool)0; }
    virtual int GetServerCount( HServerListRequest hRequest ) { return (int)0; }
    virtual void RefreshServer( HServerListRequest hRequest, int iServer ) {  }
    virtual HServerQuery PingServer( uint32 unIP, uint16 usPort, ISteamMatchmakingPingResponse *pRequestServersResponse ) { return (HServerQuery)0; }
    virtual HServerQuery PlayerDetails( uint32 unIP, uint16 usPort, ISteamMatchmakingPlayersResponse *pRequestServersResponse ) { return (HServerQuery)0; }
    virtual HServerQuery ServerRules( uint32 unIP, uint16 usPort, ISteamMatchmakingRulesResponse *pRequestServersResponse ) { return (HServerQuery)0; }
    virtual void CancelServerQuery( HServerQuery hServerQuery ) {  }
};
static CStub_ISteamMatchmakingServers g_Stub_ISteamMatchmakingServers;

class CStub_ISteamUserStats : public ISteamUserStats
{
public:
    virtual bool RequestCurrentStats() { return (bool)0; }
    virtual bool GetStat( const char *pchName, int32 *pData ) { return (bool)0; }
    virtual bool GetStat( const char *pchName, float *pData ) { return (bool)0; }
    virtual bool SetStat( const char *pchName, int32 nData ) { return (bool)0; }
    virtual bool SetStat( const char *pchName, float fData ) { return (bool)0; }
    virtual bool UpdateAvgRateStat( const char *pchName, float flCountThisSession, double dSessionLength ) { return (bool)0; }
    virtual bool GetAchievement( const char *pchName, bool *pbAchieved ) { return (bool)0; }
    virtual bool SetAchievement( const char *pchName ) { return (bool)0; }
    virtual bool ClearAchievement( const char *pchName ) { return (bool)0; }
    virtual bool GetAchievementAndUnlockTime( const char *pchName, bool *pbAchieved, uint32 *punUnlockTime ) { return (bool)0; }
    virtual bool StoreStats() { return (bool)0; }
    virtual int GetAchievementIcon( const char *pchName ) { return (int)0; }
    virtual const char *GetAchievementDisplayAttribute( const char *pchName, const char *pchKey ) { return ""; }
    virtual bool IndicateAchievementProgress( const char *pchName, uint32 nCurProgress, uint32 nMaxProgress ) { return (bool)0; }
    virtual uint32 GetNumAchievements() { return (uint32)0; }
    virtual const char *GetAchievementName( uint32 iAchievement ) { return ""; }
    virtual SteamAPICall_t RequestUserStats( CSteamID steamIDUser ) { return (SteamAPICall_t)0; }
    virtual bool GetUserStat( CSteamID steamIDUser, const char *pchName, int32 *pData ) { return (bool)0; }
    virtual bool GetUserStat( CSteamID steamIDUser, const char *pchName, float *pData ) { return (bool)0; }
    virtual bool GetUserAchievement( CSteamID steamIDUser, const char *pchName, bool *pbAchieved ) { return (bool)0; }
    virtual bool GetUserAchievementAndUnlockTime( CSteamID steamIDUser, const char *pchName, bool *pbAchieved, uint32 *punUnlockTime ) { return (bool)0; }
    virtual bool ResetAllStats( bool bAchievementsToo ) { return (bool)0; }
    virtual SteamAPICall_t FindOrCreateLeaderboard( const char *pchLeaderboardName, ELeaderboardSortMethod eLeaderboardSortMethod, ELeaderboardDisplayType eLeaderboardDisplayType ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t FindLeaderboard( const char *pchLeaderboardName ) { return (SteamAPICall_t)0; }
    virtual const char *GetLeaderboardName( SteamLeaderboard_t hSteamLeaderboard ) { return ""; }
    virtual int GetLeaderboardEntryCount( SteamLeaderboard_t hSteamLeaderboard ) { return (int)0; }
    virtual ELeaderboardSortMethod GetLeaderboardSortMethod( SteamLeaderboard_t hSteamLeaderboard ) { return (ELeaderboardSortMethod)0; }
    virtual ELeaderboardDisplayType GetLeaderboardDisplayType( SteamLeaderboard_t hSteamLeaderboard ) { return (ELeaderboardDisplayType)0; }
    virtual SteamAPICall_t DownloadLeaderboardEntries( SteamLeaderboard_t hSteamLeaderboard, ELeaderboardDataRequest eLeaderboardDataRequest, int nRangeStart, int nRangeEnd ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t DownloadLeaderboardEntriesForUsers( SteamLeaderboard_t hSteamLeaderboard, ARRAY_COUNT_D(cUsers, Array of users to retrieve) CSteamID *prgUsers, int cUsers ) { return (SteamAPICall_t)0; }
    virtual bool GetDownloadedLeaderboardEntry( SteamLeaderboardEntries_t hSteamLeaderboardEntries, int index, LeaderboardEntry_t *pLeaderboardEntry, int32 *pDetails, int cDetailsMax ) { return (bool)0; }
    virtual SteamAPICall_t UploadLeaderboardScore( SteamLeaderboard_t hSteamLeaderboard, ELeaderboardUploadScoreMethod eLeaderboardUploadScoreMethod, int32 nScore, const int32 *pScoreDetails, int cScoreDetailsCount ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t AttachLeaderboardUGC( SteamLeaderboard_t hSteamLeaderboard, UGCHandle_t hUGC ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t GetNumberOfCurrentPlayers() { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t RequestGlobalAchievementPercentages() { return (SteamAPICall_t)0; }
    virtual int GetMostAchievedAchievementInfo( char *pchName, uint32 unNameBufLen, float *pflPercent, bool *pbAchieved ) { return (int)0; }
    virtual int GetNextMostAchievedAchievementInfo( int iIteratorPrevious, char *pchName, uint32 unNameBufLen, float *pflPercent, bool *pbAchieved ) { return (int)0; }
    virtual bool GetAchievementAchievedPercent( const char *pchName, float *pflPercent ) { return (bool)0; }
    virtual SteamAPICall_t RequestGlobalStats( int nHistoryDays ) { return (SteamAPICall_t)0; }
    virtual bool GetGlobalStat( const char *pchStatName, int64 *pData ) { return (bool)0; }
    virtual bool GetGlobalStat( const char *pchStatName, double *pData ) { return (bool)0; }
    virtual int32 GetGlobalStatHistory( const char *pchStatName, ARRAY_COUNT(cubData) int64 *pData, uint32 cubData ) { return (int32)0; }
    virtual int32 GetGlobalStatHistory( const char *pchStatName, ARRAY_COUNT(cubData) double *pData, uint32 cubData ) { return (int32)0; }
    virtual bool InstallPS3Trophies() { return (bool)0; }
    virtual uint64 GetTrophySpaceRequiredBeforeInstall() { return (uint64)0; }
    virtual bool SetUserStatsData( const void *pvData, uint32 cubData ) { return (bool)0; }
    virtual bool GetUserStatsData( void *pvData, uint32 cubData, uint32 *pcubWritten ) { return (bool)0; }
};
static CStub_ISteamUserStats g_Stub_ISteamUserStats;

class CStub_ISteamApps : public ISteamApps
{
public:
    virtual bool BIsSubscribed() { return true; }
    virtual bool BIsLowViolence() { return (bool)0; }
    virtual bool BIsCybercafe() { return (bool)0; }
    virtual bool BIsVACBanned() { return (bool)0; }
    virtual const char *GetCurrentGameLanguage() { return "english"; }
    virtual const char *GetAvailableGameLanguages() { return "english"; }
    virtual bool BIsSubscribedApp( AppId_t appID ) { return (bool)0; }
    virtual bool BIsDlcInstalled( AppId_t appID ) { return (bool)0; }
    virtual uint32 GetEarliestPurchaseUnixTime( AppId_t nAppID ) { return (uint32)0; }
    virtual bool BIsSubscribedFromFreeWeekend() { return (bool)0; }
    virtual int GetDLCCount() { return (int)0; }
    virtual bool BGetDLCDataByIndex( int iDLC, AppId_t *pAppID, bool *pbAvailable, char *pchName, int cchNameBufferSize ) { return (bool)0; }
    virtual void InstallDLC( AppId_t nAppID ) {  }
    virtual void UninstallDLC( AppId_t nAppID ) {  }
    virtual void RequestAppProofOfPurchaseKey( AppId_t nAppID ) {  }
    virtual bool GetCurrentBetaName( char *pchName, int cchNameBufferSize ) { return (bool)0; }
    virtual bool MarkContentCorrupt( bool bMissingFilesOnly ) { return (bool)0; }
    virtual uint32 GetInstalledDepots( AppId_t appID, DepotId_t *pvecDepots, uint32 cMaxDepots ) { return (uint32)0; }
    virtual uint32 GetAppInstallDir( AppId_t appID, char *pchFolder, uint32 cchFolderBufferSize ) { return (uint32)0; }
    virtual bool BIsAppInstalled( AppId_t appID ) { return (bool)0; }
    virtual CSteamID GetAppOwner() { return CSteamID(); }
    virtual const char *GetLaunchQueryParam( const char *pchKey ) { return ""; }
    virtual bool GetDlcDownloadProgress( AppId_t nAppID, uint64 *punBytesDownloaded, uint64 *punBytesTotal ) { return (bool)0; }
    virtual int GetAppBuildId() { return (int)0; }
    virtual void RequestAllProofOfPurchaseKeys() {  }
};
static CStub_ISteamApps g_Stub_ISteamApps;

class CStub_ISteamNetworking : public ISteamNetworking
{
public:
    virtual bool SendP2PPacket( CSteamID steamIDRemote, const void *pubData, uint32 cubData, EP2PSend eP2PSendType, int nChannel = 0 ) { return (bool)0; }
    virtual bool IsP2PPacketAvailable( uint32 *pcubMsgSize, int nChannel = 0 ) { return (bool)0; }
    virtual bool ReadP2PPacket( void *pubDest, uint32 cubDest, uint32 *pcubMsgSize, CSteamID *psteamIDRemote, int nChannel = 0 ) { return (bool)0; }
    virtual bool AcceptP2PSessionWithUser( CSteamID steamIDRemote ) { return (bool)0; }
    virtual bool CloseP2PSessionWithUser( CSteamID steamIDRemote ) { return (bool)0; }
    virtual bool CloseP2PChannelWithUser( CSteamID steamIDRemote, int nChannel ) { return (bool)0; }
    virtual bool GetP2PSessionState( CSteamID steamIDRemote, P2PSessionState_t *pConnectionState ) { return (bool)0; }
    virtual bool AllowP2PPacketRelay( bool bAllow ) { return (bool)0; }
    virtual SNetListenSocket_t CreateListenSocket( int nVirtualP2PPort, uint32 nIP, uint16 nPort, bool bAllowUseOfPacketRelay ) { return (SNetListenSocket_t)0; }
    virtual SNetSocket_t CreateP2PConnectionSocket( CSteamID steamIDTarget, int nVirtualPort, int nTimeoutSec, bool bAllowUseOfPacketRelay ) { return (SNetSocket_t)0; }
    virtual SNetSocket_t CreateConnectionSocket( uint32 nIP, uint16 nPort, int nTimeoutSec ) { return (SNetSocket_t)0; }
    virtual bool DestroySocket( SNetSocket_t hSocket, bool bNotifyRemoteEnd ) { return (bool)0; }
    virtual bool DestroyListenSocket( SNetListenSocket_t hSocket, bool bNotifyRemoteEnd ) { return (bool)0; }
    virtual bool SendDataOnSocket( SNetSocket_t hSocket, void *pubData, uint32 cubData, bool bReliable ) { return (bool)0; }
    virtual bool IsDataAvailableOnSocket( SNetSocket_t hSocket, uint32 *pcubMsgSize ) { return (bool)0; }
    virtual bool RetrieveDataFromSocket( SNetSocket_t hSocket, void *pubDest, uint32 cubDest, uint32 *pcubMsgSize ) { return (bool)0; }
    virtual bool IsDataAvailable( SNetListenSocket_t hListenSocket, uint32 *pcubMsgSize, SNetSocket_t *phSocket ) { return (bool)0; }
    virtual bool RetrieveData( SNetListenSocket_t hListenSocket, void *pubDest, uint32 cubDest, uint32 *pcubMsgSize, SNetSocket_t *phSocket ) { return (bool)0; }
    virtual bool GetSocketInfo( SNetSocket_t hSocket, CSteamID *pSteamIDRemote, int *peSocketStatus, uint32 *punIPRemote, uint16 *punPortRemote ) { return (bool)0; }
    virtual bool GetListenSocketInfo( SNetListenSocket_t hListenSocket, uint32 *pnIP, uint16 *pnPort ) { return (bool)0; }
    virtual ESNetSocketConnectionType GetSocketConnectionType( SNetSocket_t hSocket ) { return (ESNetSocketConnectionType)0; }
    virtual int GetMaxPacketSize( SNetSocket_t hSocket ) { return (int)0; }
};
static CStub_ISteamNetworking g_Stub_ISteamNetworking;

class CStub_ISteamRemoteStorage : public ISteamRemoteStorage
{
public:
    virtual bool FileWrite( const char *pchFile, const void *pvData, int32 cubData ) { return (bool)0; }
    virtual int32 FileRead( const char *pchFile, void *pvData, int32 cubDataToRead ) { return (int32)0; }
    virtual SteamAPICall_t FileWriteAsync( const char *pchFile, const void *pvData, uint32 cubData ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t FileReadAsync( const char *pchFile, uint32 nOffset, uint32 cubToRead ) { return (SteamAPICall_t)0; }
    virtual bool FileReadAsyncComplete( SteamAPICall_t hReadCall, void *pvBuffer, uint32 cubToRead ) { return (bool)0; }
    virtual bool FileForget( const char *pchFile ) { return (bool)0; }
    virtual bool FileDelete( const char *pchFile ) { return (bool)0; }
    virtual SteamAPICall_t FileShare( const char *pchFile ) { return (SteamAPICall_t)0; }
    virtual bool SetSyncPlatforms( const char *pchFile, ERemoteStoragePlatform eRemoteStoragePlatform ) { return (bool)0; }
    virtual UGCFileWriteStreamHandle_t FileWriteStreamOpen( const char *pchFile ) { return (UGCFileWriteStreamHandle_t)0; }
    virtual bool FileWriteStreamWriteChunk( UGCFileWriteStreamHandle_t writeHandle, const void *pvData, int32 cubData ) { return (bool)0; }
    virtual bool FileWriteStreamClose( UGCFileWriteStreamHandle_t writeHandle ) { return (bool)0; }
    virtual bool FileWriteStreamCancel( UGCFileWriteStreamHandle_t writeHandle ) { return (bool)0; }
    virtual bool FileExists( const char *pchFile ) { return (bool)0; }
    virtual bool FilePersisted( const char *pchFile ) { return (bool)0; }
    virtual int32 GetFileSize( const char *pchFile ) { return (int32)0; }
    virtual int64 GetFileTimestamp( const char *pchFile ) { return (int64)0; }
    virtual ERemoteStoragePlatform GetSyncPlatforms( const char *pchFile ) { return (ERemoteStoragePlatform)0; }
    virtual int32 GetFileCount() { return (int32)0; }
    virtual const char *GetFileNameAndSize( int iFile, int32 *pnFileSizeInBytes ) { return ""; }
    virtual bool GetQuota( int32 *pnTotalBytes, int32 *puAvailableBytes ) { return (bool)0; }
    virtual bool IsCloudEnabledForAccount() { return (bool)0; }
    virtual bool IsCloudEnabledForApp() { return (bool)0; }
    virtual void SetCloudEnabledForApp( bool bEnabled ) {  }
    virtual SteamAPICall_t UGCDownload( UGCHandle_t hContent, uint32 unPriority ) { return (SteamAPICall_t)0; }
    virtual bool GetUGCDownloadProgress( UGCHandle_t hContent, int32 *pnBytesDownloaded, int32 *pnBytesExpected ) { return (bool)0; }
    virtual bool GetUGCDetails( UGCHandle_t hContent, AppId_t *pnAppID, OUT_STRING() char **ppchName, int32 *pnFileSizeInBytes, OUT_STRUCT() CSteamID *pSteamIDOwner ) { return (bool)0; }
    virtual int32 UGCRead( UGCHandle_t hContent, void *pvData, int32 cubDataToRead, uint32 cOffset, EUGCReadAction eAction ) { return (int32)0; }
    virtual int32 GetCachedUGCCount() { return (int32)0; }
    virtual UGCHandle_t GetCachedUGCHandle( int32 iCachedContent ) { return (UGCHandle_t)0; }
    virtual void GetFileListFromServer() {  }
    virtual bool FileFetch( const char *pchFile ) { return (bool)0; }
    virtual bool FilePersist( const char *pchFile ) { return (bool)0; }
    virtual bool SynchronizeToClient() { return (bool)0; }
    virtual bool SynchronizeToServer() { return (bool)0; }
    virtual bool ResetFileRequestState() { return (bool)0; }
    virtual SteamAPICall_t PublishWorkshopFile( const char *pchFile, const char *pchPreviewFile, AppId_t nConsumerAppId, const char *pchTitle, const char *pchDescription, ERemoteStoragePublishedFileVisibility eVisibility, SteamParamStringArray_t *pTags, EWorkshopFileType eWorkshopFileType ) { return (SteamAPICall_t)0; }
    virtual PublishedFileUpdateHandle_t CreatePublishedFileUpdateRequest( PublishedFileId_t unPublishedFileId ) { return (PublishedFileUpdateHandle_t)0; }
    virtual bool UpdatePublishedFileFile( PublishedFileUpdateHandle_t updateHandle, const char *pchFile ) { return (bool)0; }
    virtual bool UpdatePublishedFilePreviewFile( PublishedFileUpdateHandle_t updateHandle, const char *pchPreviewFile ) { return (bool)0; }
    virtual bool UpdatePublishedFileTitle( PublishedFileUpdateHandle_t updateHandle, const char *pchTitle ) { return (bool)0; }
    virtual bool UpdatePublishedFileDescription( PublishedFileUpdateHandle_t updateHandle, const char *pchDescription ) { return (bool)0; }
    virtual bool UpdatePublishedFileVisibility( PublishedFileUpdateHandle_t updateHandle, ERemoteStoragePublishedFileVisibility eVisibility ) { return (bool)0; }
    virtual bool UpdatePublishedFileTags( PublishedFileUpdateHandle_t updateHandle, SteamParamStringArray_t *pTags ) { return (bool)0; }
    virtual SteamAPICall_t CommitPublishedFileUpdate( PublishedFileUpdateHandle_t updateHandle ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t GetPublishedFileDetails( PublishedFileId_t unPublishedFileId, uint32 unMaxSecondsOld ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t DeletePublishedFile( PublishedFileId_t unPublishedFileId ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t EnumerateUserPublishedFiles( uint32 unStartIndex ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t SubscribePublishedFile( PublishedFileId_t unPublishedFileId ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t EnumerateUserSubscribedFiles( uint32 unStartIndex ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t UnsubscribePublishedFile( PublishedFileId_t unPublishedFileId ) { return (SteamAPICall_t)0; }
    virtual bool UpdatePublishedFileSetChangeDescription( PublishedFileUpdateHandle_t updateHandle, const char *pchChangeDescription ) { return (bool)0; }
    virtual SteamAPICall_t GetPublishedItemVoteDetails( PublishedFileId_t unPublishedFileId ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t UpdateUserPublishedItemVote( PublishedFileId_t unPublishedFileId, bool bVoteUp ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t GetUserPublishedItemVoteDetails( PublishedFileId_t unPublishedFileId ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t EnumerateUserSharedWorkshopFiles( CSteamID steamId, uint32 unStartIndex, SteamParamStringArray_t *pRequiredTags, SteamParamStringArray_t *pExcludedTags ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t PublishVideo( EWorkshopVideoProvider eVideoProvider, const char *pchVideoAccount, const char *pchVideoIdentifier, const char *pchPreviewFile, AppId_t nConsumerAppId, const char *pchTitle, const char *pchDescription, ERemoteStoragePublishedFileVisibility eVisibility, SteamParamStringArray_t *pTags ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t SetUserPublishedFileAction( PublishedFileId_t unPublishedFileId, EWorkshopFileAction eAction ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t EnumeratePublishedFilesByUserAction( EWorkshopFileAction eAction, uint32 unStartIndex ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t EnumeratePublishedWorkshopFiles( EWorkshopEnumerationType eEnumerationType, uint32 unStartIndex, uint32 unCount, uint32 unDays, SteamParamStringArray_t *pTags, SteamParamStringArray_t *pUserTags ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t UGCDownloadToLocation( UGCHandle_t hContent, const char *pchLocation, uint32 unPriority ) { return (SteamAPICall_t)0; }
};
static CStub_ISteamRemoteStorage g_Stub_ISteamRemoteStorage;

class CStub_ISteamScreenshots : public ISteamScreenshots
{
public:
    virtual ScreenshotHandle WriteScreenshot( void *pubRGB, uint32 cubRGB, int nWidth, int nHeight ) { return (ScreenshotHandle)0; }
    virtual ScreenshotHandle AddScreenshotToLibrary( const char *pchFilename, const char *pchThumbnailFilename, int nWidth, int nHeight ) { return (ScreenshotHandle)0; }
    virtual void TriggerScreenshot() {  }
    virtual void HookScreenshots( bool bHook ) {  }
    virtual bool SetLocation( ScreenshotHandle hScreenshot, const char *pchLocation ) { return (bool)0; }
    virtual bool TagUser( ScreenshotHandle hScreenshot, CSteamID steamID ) { return (bool)0; }
    virtual bool TagPublishedFile( ScreenshotHandle hScreenshot, PublishedFileId_t unPublishedFileID ) { return (bool)0; }
};
static CStub_ISteamScreenshots g_Stub_ISteamScreenshots;

class CStub_ISteamHTTP : public ISteamHTTP
{
public:
    virtual HTTPRequestHandle CreateHTTPRequest( EHTTPMethod eHTTPRequestMethod, const char *pchAbsoluteURL ) { return (HTTPRequestHandle)0; }
    virtual bool SetHTTPRequestContextValue( HTTPRequestHandle hRequest, uint64 ulContextValue ) { return (bool)0; }
    virtual bool SetHTTPRequestNetworkActivityTimeout( HTTPRequestHandle hRequest, uint32 unTimeoutSeconds ) { return (bool)0; }
    virtual bool SetHTTPRequestHeaderValue( HTTPRequestHandle hRequest, const char *pchHeaderName, const char *pchHeaderValue ) { return (bool)0; }
    virtual bool SetHTTPRequestGetOrPostParameter( HTTPRequestHandle hRequest, const char *pchParamName, const char *pchParamValue ) { return (bool)0; }
    virtual bool SendHTTPRequest( HTTPRequestHandle hRequest, SteamAPICall_t *pCallHandle ) { return (bool)0; }
    virtual bool SendHTTPRequestAndStreamResponse( HTTPRequestHandle hRequest, SteamAPICall_t *pCallHandle ) { return (bool)0; }
    virtual bool DeferHTTPRequest( HTTPRequestHandle hRequest ) { return (bool)0; }
    virtual bool PrioritizeHTTPRequest( HTTPRequestHandle hRequest ) { return (bool)0; }
    virtual bool GetHTTPResponseHeaderSize( HTTPRequestHandle hRequest, const char *pchHeaderName, uint32 *unResponseHeaderSize ) { return (bool)0; }
    virtual bool GetHTTPResponseHeaderValue( HTTPRequestHandle hRequest, const char *pchHeaderName, uint8 *pHeaderValueBuffer, uint32 unBufferSize ) { return (bool)0; }
    virtual bool GetHTTPResponseBodySize( HTTPRequestHandle hRequest, uint32 *unBodySize ) { return (bool)0; }
    virtual bool GetHTTPResponseBodyData( HTTPRequestHandle hRequest, uint8 *pBodyDataBuffer, uint32 unBufferSize ) { return (bool)0; }
    virtual bool GetHTTPStreamingResponseBodyData( HTTPRequestHandle hRequest, uint32 cOffset, uint8 *pBodyDataBuffer, uint32 unBufferSize ) { return (bool)0; }
    virtual bool ReleaseHTTPRequest( HTTPRequestHandle hRequest ) { return (bool)0; }
    virtual bool GetHTTPDownloadProgressPct( HTTPRequestHandle hRequest, float *pflPercentOut ) { return (bool)0; }
    virtual bool SetHTTPRequestRawPostBody( HTTPRequestHandle hRequest, const char *pchContentType, uint8 *pubBody, uint32 unBodyLen ) { return (bool)0; }
    virtual HTTPCookieContainerHandle CreateCookieContainer( bool bAllowResponsesToModify ) { return (HTTPCookieContainerHandle)0; }
    virtual bool ReleaseCookieContainer( HTTPCookieContainerHandle hCookieContainer ) { return (bool)0; }
    virtual bool SetCookie( HTTPCookieContainerHandle hCookieContainer, const char *pchHost, const char *pchUrl, const char *pchCookie ) { return (bool)0; }
    virtual bool SetHTTPRequestCookieContainer( HTTPRequestHandle hRequest, HTTPCookieContainerHandle hCookieContainer ) { return (bool)0; }
    virtual bool SetHTTPRequestUserAgentInfo( HTTPRequestHandle hRequest, const char *pchUserAgentInfo ) { return (bool)0; }
    virtual bool SetHTTPRequestRequiresVerifiedCertificate( HTTPRequestHandle hRequest, bool bRequireVerifiedCertificate ) { return (bool)0; }
    virtual bool SetHTTPRequestAbsoluteTimeoutMS( HTTPRequestHandle hRequest, uint32 unMilliseconds ) { return (bool)0; }
    virtual bool GetHTTPRequestWasTimedOut( HTTPRequestHandle hRequest, bool *pbWasTimedOut ) { return (bool)0; }
};
static CStub_ISteamHTTP g_Stub_ISteamHTTP;

class CStub_ISteamUnifiedMessages : public ISteamUnifiedMessages
{
public:
    virtual ClientUnifiedMessageHandle SendMethod( const char *pchServiceMethod, const void *pRequestBuffer, uint32 unRequestBufferSize, uint64 unContext ) { return (ClientUnifiedMessageHandle)0; }
    virtual bool GetMethodResponseInfo( ClientUnifiedMessageHandle hHandle, uint32 *punResponseSize, EResult *peResult ) { return (bool)0; }
    virtual bool GetMethodResponseData( ClientUnifiedMessageHandle hHandle, void *pResponseBuffer, uint32 unResponseBufferSize, bool bAutoRelease ) { return (bool)0; }
    virtual bool ReleaseMethod( ClientUnifiedMessageHandle hHandle ) { return (bool)0; }
    virtual bool SendNotification( const char *pchServiceNotification, const void *pNotificationBuffer, uint32 unNotificationBufferSize ) { return (bool)0; }
};
static CStub_ISteamUnifiedMessages g_Stub_ISteamUnifiedMessages;

class CStub_ISteamController : public ISteamController
{
public:
    virtual bool Init() { return (bool)0; }
    virtual bool Shutdown() { return (bool)0; }
    virtual void RunFrame() {  }
    virtual int GetConnectedControllers( ControllerHandle_t *handlesOut ) { return (int)0; }
    virtual bool ShowBindingPanel( ControllerHandle_t controllerHandle ) { return (bool)0; }
    virtual ControllerActionSetHandle_t GetActionSetHandle( const char *pszActionSetName ) { return (ControllerActionSetHandle_t)0; }
    virtual void ActivateActionSet( ControllerHandle_t controllerHandle, ControllerActionSetHandle_t actionSetHandle ) {  }
    virtual ControllerActionSetHandle_t GetCurrentActionSet( ControllerHandle_t controllerHandle ) { return (ControllerActionSetHandle_t)0; }
    virtual ControllerDigitalActionHandle_t GetDigitalActionHandle( const char *pszActionName ) { return (ControllerDigitalActionHandle_t)0; }
    virtual ControllerDigitalActionData_t GetDigitalActionData( ControllerHandle_t controllerHandle, ControllerDigitalActionHandle_t digitalActionHandle ) { ControllerDigitalActionData_t d = {}; return d; }
    virtual int GetDigitalActionOrigins( ControllerHandle_t controllerHandle, ControllerActionSetHandle_t actionSetHandle, ControllerDigitalActionHandle_t digitalActionHandle, EControllerActionOrigin *originsOut ) { return (int)0; }
    virtual ControllerAnalogActionHandle_t GetAnalogActionHandle( const char *pszActionName ) { return (ControllerAnalogActionHandle_t)0; }
    virtual ControllerAnalogActionData_t GetAnalogActionData( ControllerHandle_t controllerHandle, ControllerAnalogActionHandle_t analogActionHandle ) { ControllerAnalogActionData_t d = {}; return d; }
    virtual int GetAnalogActionOrigins( ControllerHandle_t controllerHandle, ControllerActionSetHandle_t actionSetHandle, ControllerAnalogActionHandle_t analogActionHandle, EControllerActionOrigin *originsOut ) { return (int)0; }
    virtual void StopAnalogActionMomentum( ControllerHandle_t controllerHandle, ControllerAnalogActionHandle_t eAction ) {  }
    virtual void TriggerHapticPulse( ControllerHandle_t controllerHandle, ESteamControllerPad eTargetPad, unsigned short usDurationMicroSec ) {  }
    virtual void TriggerRepeatedHapticPulse( ControllerHandle_t controllerHandle, ESteamControllerPad eTargetPad, unsigned short usDurationMicroSec, unsigned short usOffMicroSec, unsigned short unRepeat, unsigned int nFlags ) {  }
};
static CStub_ISteamController g_Stub_ISteamController;

class CStub_ISteamUGC : public ISteamUGC
{
public:
    virtual UGCQueryHandle_t CreateQueryUserUGCRequest( AccountID_t unAccountID, EUserUGCList eListType, EUGCMatchingUGCType eMatchingUGCType, EUserUGCListSortOrder eSortOrder, AppId_t nCreatorAppID, AppId_t nConsumerAppID, uint32 unPage ) { return (UGCQueryHandle_t)0; }
    virtual UGCQueryHandle_t CreateQueryAllUGCRequest( EUGCQuery eQueryType, EUGCMatchingUGCType eMatchingeMatchingUGCTypeFileType, AppId_t nCreatorAppID, AppId_t nConsumerAppID, uint32 unPage ) { return (UGCQueryHandle_t)0; }
    virtual UGCQueryHandle_t CreateQueryUGCDetailsRequest( PublishedFileId_t *pvecPublishedFileID, uint32 unNumPublishedFileIDs ) { return (UGCQueryHandle_t)0; }
    virtual SteamAPICall_t SendQueryUGCRequest( UGCQueryHandle_t handle ) { return (SteamAPICall_t)0; }
    virtual bool GetQueryUGCResult( UGCQueryHandle_t handle, uint32 index, SteamUGCDetails_t *pDetails ) { return (bool)0; }
    virtual bool GetQueryUGCPreviewURL( UGCQueryHandle_t handle, uint32 index, OUT_STRING_COUNT(cchURLSize) char *pchURL, uint32 cchURLSize ) { return (bool)0; }
    virtual bool GetQueryUGCMetadata( UGCQueryHandle_t handle, uint32 index, OUT_STRING_COUNT(cchMetadatasize) char *pchMetadata, uint32 cchMetadatasize ) { return (bool)0; }
    virtual bool GetQueryUGCChildren( UGCQueryHandle_t handle, uint32 index, PublishedFileId_t* pvecPublishedFileID, uint32 cMaxEntries ) { return (bool)0; }
    virtual bool GetQueryUGCStatistic( UGCQueryHandle_t handle, uint32 index, EItemStatistic eStatType, uint32 *pStatValue ) { return (bool)0; }
    virtual uint32 GetQueryUGCNumAdditionalPreviews( UGCQueryHandle_t handle, uint32 index ) { return (uint32)0; }
    virtual bool GetQueryUGCAdditionalPreview( UGCQueryHandle_t handle, uint32 index, uint32 previewIndex, OUT_STRING_COUNT(cchURLSize) char *pchURLOrVideoID, uint32 cchURLSize, OUT_STRING_COUNT(cchURLSize) char *pchOriginalFileName, uint32 cchOriginalFileNameSize, EItemPreviewType *pPreviewType ) { return (bool)0; }
    virtual uint32 GetQueryUGCNumKeyValueTags( UGCQueryHandle_t handle, uint32 index ) { return (uint32)0; }
    virtual bool GetQueryUGCKeyValueTag( UGCQueryHandle_t handle, uint32 index, uint32 keyValueTagIndex, OUT_STRING_COUNT(cchKeySize) char *pchKey, uint32 cchKeySize, OUT_STRING_COUNT(cchValueSize) char *pchValue, uint32 cchValueSize ) { return (bool)0; }
    virtual bool ReleaseQueryUGCRequest( UGCQueryHandle_t handle ) { return (bool)0; }
    virtual bool AddRequiredTag( UGCQueryHandle_t handle, const char *pTagName ) { return (bool)0; }
    virtual bool AddExcludedTag( UGCQueryHandle_t handle, const char *pTagName ) { return (bool)0; }
    virtual bool SetReturnKeyValueTags( UGCQueryHandle_t handle, bool bReturnKeyValueTags ) { return (bool)0; }
    virtual bool SetReturnLongDescription( UGCQueryHandle_t handle, bool bReturnLongDescription ) { return (bool)0; }
    virtual bool SetReturnMetadata( UGCQueryHandle_t handle, bool bReturnMetadata ) { return (bool)0; }
    virtual bool SetReturnChildren( UGCQueryHandle_t handle, bool bReturnChildren ) { return (bool)0; }
    virtual bool SetReturnAdditionalPreviews( UGCQueryHandle_t handle, bool bReturnAdditionalPreviews ) { return (bool)0; }
    virtual bool SetReturnTotalOnly( UGCQueryHandle_t handle, bool bReturnTotalOnly ) { return (bool)0; }
    virtual bool SetLanguage( UGCQueryHandle_t handle, const char *pchLanguage ) { return (bool)0; }
    virtual bool SetAllowCachedResponse( UGCQueryHandle_t handle, uint32 unMaxAgeSeconds ) { return (bool)0; }
    virtual bool SetCloudFileNameFilter( UGCQueryHandle_t handle, const char *pMatchCloudFileName ) { return (bool)0; }
    virtual bool SetMatchAnyTag( UGCQueryHandle_t handle, bool bMatchAnyTag ) { return (bool)0; }
    virtual bool SetSearchText( UGCQueryHandle_t handle, const char *pSearchText ) { return (bool)0; }
    virtual bool SetRankedByTrendDays( UGCQueryHandle_t handle, uint32 unDays ) { return (bool)0; }
    virtual bool AddRequiredKeyValueTag( UGCQueryHandle_t handle, const char *pKey, const char *pValue ) { return (bool)0; }
    virtual SteamAPICall_t RequestUGCDetails( PublishedFileId_t nPublishedFileID, uint32 unMaxAgeSeconds ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t CreateItem( AppId_t nConsumerAppId, EWorkshopFileType eFileType ) { return (SteamAPICall_t)0; }
    virtual UGCUpdateHandle_t StartItemUpdate( AppId_t nConsumerAppId, PublishedFileId_t nPublishedFileID ) { return (UGCUpdateHandle_t)0; }
    virtual bool SetItemTitle( UGCUpdateHandle_t handle, const char *pchTitle ) { return (bool)0; }
    virtual bool SetItemDescription( UGCUpdateHandle_t handle, const char *pchDescription ) { return (bool)0; }
    virtual bool SetItemUpdateLanguage( UGCUpdateHandle_t handle, const char *pchLanguage ) { return (bool)0; }
    virtual bool SetItemMetadata( UGCUpdateHandle_t handle, const char *pchMetaData ) { return (bool)0; }
    virtual bool SetItemVisibility( UGCUpdateHandle_t handle, ERemoteStoragePublishedFileVisibility eVisibility ) { return (bool)0; }
    virtual bool SetItemTags( UGCUpdateHandle_t updateHandle, const SteamParamStringArray_t *pTags ) { return (bool)0; }
    virtual bool SetItemContent( UGCUpdateHandle_t handle, const char *pszContentFolder ) { return (bool)0; }
    virtual bool SetItemPreview( UGCUpdateHandle_t handle, const char *pszPreviewFile ) { return (bool)0; }
    virtual bool RemoveItemKeyValueTags( UGCUpdateHandle_t handle, const char *pchKey ) { return (bool)0; }
    virtual bool AddItemKeyValueTag( UGCUpdateHandle_t handle, const char *pchKey, const char *pchValue ) { return (bool)0; }
    virtual bool AddItemPreviewFile( UGCUpdateHandle_t handle, const char *pszPreviewFile, EItemPreviewType type ) { return (bool)0; }
    virtual bool AddItemPreviewVideo( UGCUpdateHandle_t handle, const char *pszVideoID ) { return (bool)0; }
    virtual bool UpdateItemPreviewFile( UGCUpdateHandle_t handle, uint32 index, const char *pszPreviewFile ) { return (bool)0; }
    virtual bool UpdateItemPreviewVideo( UGCUpdateHandle_t handle, uint32 index, const char *pszVideoID ) { return (bool)0; }
    virtual bool RemoveItemPreview( UGCUpdateHandle_t handle, uint32 index ) { return (bool)0; }
    virtual SteamAPICall_t SubmitItemUpdate( UGCUpdateHandle_t handle, const char *pchChangeNote ) { return (SteamAPICall_t)0; }
    virtual EItemUpdateStatus GetItemUpdateProgress( UGCUpdateHandle_t handle, uint64 *punBytesProcessed, uint64* punBytesTotal ) { return (EItemUpdateStatus)0; }
    virtual SteamAPICall_t SetUserItemVote( PublishedFileId_t nPublishedFileID, bool bVoteUp ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t GetUserItemVote( PublishedFileId_t nPublishedFileID ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t AddItemToFavorites( AppId_t nAppId, PublishedFileId_t nPublishedFileID ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t RemoveItemFromFavorites( AppId_t nAppId, PublishedFileId_t nPublishedFileID ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t SubscribeItem( PublishedFileId_t nPublishedFileID ) { return (SteamAPICall_t)0; }
    virtual SteamAPICall_t UnsubscribeItem( PublishedFileId_t nPublishedFileID ) { return (SteamAPICall_t)0; }
    virtual uint32 GetNumSubscribedItems() { return (uint32)0; }
    virtual uint32 GetSubscribedItems( PublishedFileId_t* pvecPublishedFileID, uint32 cMaxEntries ) { return (uint32)0; }
    virtual uint32 GetItemState( PublishedFileId_t nPublishedFileID ) { return (uint32)0; }
    virtual bool GetItemInstallInfo( PublishedFileId_t nPublishedFileID, uint64 *punSizeOnDisk, OUT_STRING_COUNT( cchFolderSize ) char *pchFolder, uint32 cchFolderSize, uint32 *punTimeStamp ) { return (bool)0; }
    virtual bool GetItemDownloadInfo( PublishedFileId_t nPublishedFileID, uint64 *punBytesDownloaded, uint64 *punBytesTotal ) { return (bool)0; }
    virtual bool DownloadItem( PublishedFileId_t nPublishedFileID, bool bHighPriority ) { return (bool)0; }
    virtual bool BInitWorkshopForGameServer( DepotId_t unWorkshopDepotID, const char *pszFolder ) { return (bool)0; }
    virtual void SuspendDownloads( bool bSuspend ) {  }
};
static CStub_ISteamUGC g_Stub_ISteamUGC;

class CStub_ISteamAppList : public ISteamAppList
{
public:
    virtual uint32 GetNumInstalledApps() { return (uint32)0; }
    virtual uint32 GetInstalledApps( AppId_t *pvecAppID, uint32 unMaxAppIDs ) { return (uint32)0; }
    virtual int GetAppName( AppId_t nAppID, OUT_STRING() char *pchName, int cchNameMax ) { return (int)0; }
    virtual int GetAppInstallDir( AppId_t nAppID, char *pchDirectory, int cchNameMax ) { return (int)0; }
    virtual int GetAppBuildId( AppId_t nAppID ) { return (int)0; }
};
static CStub_ISteamAppList g_Stub_ISteamAppList;

class CStub_ISteamMusic : public ISteamMusic
{
public:
    virtual bool BIsEnabled() { return (bool)0; }
    virtual bool BIsPlaying() { return (bool)0; }
    virtual AudioPlayback_Status GetPlaybackStatus() { return (AudioPlayback_Status)0; }
    virtual void Play() {  }
    virtual void Pause() {  }
    virtual void PlayPrevious() {  }
    virtual void PlayNext() {  }
    virtual void SetVolume( float flVolume ) {  }
    virtual float GetVolume() { return (float)0; }
};
static CStub_ISteamMusic g_Stub_ISteamMusic;

class CStub_ISteamMusicRemote : public ISteamMusicRemote
{
public:
    virtual bool RegisterSteamMusicRemote( const char *pchName ) { return (bool)0; }
    virtual bool DeregisterSteamMusicRemote() { return (bool)0; }
    virtual bool BIsCurrentMusicRemote() { return (bool)0; }
    virtual bool BActivationSuccess( bool bValue ) { return (bool)0; }
    virtual bool SetDisplayName( const char *pchDisplayName ) { return (bool)0; }
    virtual bool SetPNGIcon_64x64( void *pvBuffer, uint32 cbBufferLength ) { return (bool)0; }
    virtual bool EnablePlayPrevious(bool bValue) { return (bool)0; }
    virtual bool EnablePlayNext( bool bValue ) { return (bool)0; }
    virtual bool EnableShuffled( bool bValue ) { return (bool)0; }
    virtual bool EnableLooped( bool bValue ) { return (bool)0; }
    virtual bool EnableQueue( bool bValue ) { return (bool)0; }
    virtual bool EnablePlaylists( bool bValue ) { return (bool)0; }
    virtual bool UpdatePlaybackStatus( AudioPlayback_Status nStatus ) { return (bool)0; }
    virtual bool UpdateShuffled( bool bValue ) { return (bool)0; }
    virtual bool UpdateLooped( bool bValue ) { return (bool)0; }
    virtual bool UpdateVolume( float flValue ) { return (bool)0; }
    virtual bool CurrentEntryWillChange() { return (bool)0; }
    virtual bool CurrentEntryIsAvailable( bool bAvailable ) { return (bool)0; }
    virtual bool UpdateCurrentEntryText( const char *pchText ) { return (bool)0; }
    virtual bool UpdateCurrentEntryElapsedSeconds( int nValue ) { return (bool)0; }
    virtual bool UpdateCurrentEntryCoverArt( void *pvBuffer, uint32 cbBufferLength ) { return (bool)0; }
    virtual bool CurrentEntryDidChange() { return (bool)0; }
    virtual bool QueueWillChange() { return (bool)0; }
    virtual bool ResetQueueEntries() { return (bool)0; }
    virtual bool SetQueueEntry( int nID, int nPosition, const char *pchEntryText ) { return (bool)0; }
    virtual bool SetCurrentQueueEntry( int nID ) { return (bool)0; }
    virtual bool QueueDidChange() { return (bool)0; }
    virtual bool PlaylistWillChange() { return (bool)0; }
    virtual bool ResetPlaylistEntries() { return (bool)0; }
    virtual bool SetPlaylistEntry( int nID, int nPosition, const char *pchEntryText ) { return (bool)0; }
    virtual bool SetCurrentPlaylistEntry( int nID ) { return (bool)0; }
    virtual bool PlaylistDidChange() { return (bool)0; }
};
static CStub_ISteamMusicRemote g_Stub_ISteamMusicRemote;

class CStub_ISteamHTMLSurface : public ISteamHTMLSurface
{
public:
    virtual bool Init() { return false; }
    virtual bool Shutdown() { return (bool)0; }
    virtual SteamAPICall_t CreateBrowser( const char *pchUserAgent, const char *pchUserCSS ) { return (SteamAPICall_t)0; }
    virtual void RemoveBrowser( HHTMLBrowser unBrowserHandle ) {  }
    virtual void LoadURL( HHTMLBrowser unBrowserHandle, const char *pchURL, const char *pchPostData ) {  }
    virtual void SetSize( HHTMLBrowser unBrowserHandle, uint32 unWidth, uint32 unHeight ) {  }
    virtual void StopLoad( HHTMLBrowser unBrowserHandle ) {  }
    virtual void Reload( HHTMLBrowser unBrowserHandle ) {  }
    virtual void GoBack( HHTMLBrowser unBrowserHandle ) {  }
    virtual void GoForward( HHTMLBrowser unBrowserHandle ) {  }
    virtual void AddHeader( HHTMLBrowser unBrowserHandle, const char *pchKey, const char *pchValue ) {  }
    virtual void ExecuteJavascript( HHTMLBrowser unBrowserHandle, const char *pchScript ) {  }
    virtual void MouseUp( HHTMLBrowser unBrowserHandle, EHTMLMouseButton eMouseButton ) {  }
    virtual void MouseDown( HHTMLBrowser unBrowserHandle, EHTMLMouseButton eMouseButton ) {  }
    virtual void MouseDoubleClick( HHTMLBrowser unBrowserHandle, EHTMLMouseButton eMouseButton ) {  }
    virtual void MouseMove( HHTMLBrowser unBrowserHandle, int x, int y ) {  }
    virtual void MouseWheel( HHTMLBrowser unBrowserHandle, int32 nDelta ) {  }
    virtual void KeyDown( HHTMLBrowser unBrowserHandle, uint32 nNativeKeyCode, EHTMLKeyModifiers eHTMLKeyModifiers ) {  }
    virtual void KeyUp( HHTMLBrowser unBrowserHandle, uint32 nNativeKeyCode, EHTMLKeyModifiers eHTMLKeyModifiers ) {  }
    virtual void KeyChar( HHTMLBrowser unBrowserHandle, uint32 cUnicodeChar, EHTMLKeyModifiers eHTMLKeyModifiers ) {  }
    virtual void SetHorizontalScroll( HHTMLBrowser unBrowserHandle, uint32 nAbsolutePixelScroll ) {  }
    virtual void SetVerticalScroll( HHTMLBrowser unBrowserHandle, uint32 nAbsolutePixelScroll ) {  }
    virtual void SetKeyFocus( HHTMLBrowser unBrowserHandle, bool bHasKeyFocus ) {  }
    virtual void ViewSource( HHTMLBrowser unBrowserHandle ) {  }
    virtual void CopyToClipboard( HHTMLBrowser unBrowserHandle ) {  }
    virtual void PasteFromClipboard( HHTMLBrowser unBrowserHandle ) {  }
    virtual void Find( HHTMLBrowser unBrowserHandle, const char *pchSearchStr, bool bCurrentlyInFind, bool bReverse ) {  }
    virtual void StopFind( HHTMLBrowser unBrowserHandle ) {  }
    virtual void GetLinkAtPosition( HHTMLBrowser unBrowserHandle, int x, int y ) {  }
    virtual void SetCookie( const char *pchHostname, const char *pchKey, const char *pchValue, const char *pchPath = "/", RTime32 nExpires = 0, bool bSecure = false, bool bHTTPOnly = false ) {  }
    virtual void SetPageScaleFactor( HHTMLBrowser unBrowserHandle, float flZoom, int nPointX, int nPointY ) {  }
    virtual void SetBackgroundMode( HHTMLBrowser unBrowserHandle, bool bBackgroundMode ) {  }
    virtual void AllowStartRequest( HHTMLBrowser unBrowserHandle, bool bAllowed ) {  }
    virtual void JSDialogResponse( HHTMLBrowser unBrowserHandle, bool bResult ) {  }
    virtual void FileLoadDialogResponse( HHTMLBrowser unBrowserHandle, const char **pchSelectedFiles ) {  }
};
static CStub_ISteamHTMLSurface g_Stub_ISteamHTMLSurface;

class CStub_ISteamInventory : public ISteamInventory
{
public:
    virtual EResult GetResultStatus( SteamInventoryResult_t resultHandle ) { return (EResult)0; }
    virtual bool GetResultItems( SteamInventoryResult_t resultHandle, OUT_ARRAY_COUNT( punOutItemsArraySize,Output array) SteamItemDetails_t *pOutItemsArray, uint32 *punOutItemsArraySize ) { return (bool)0; }
    virtual uint32 GetResultTimestamp( SteamInventoryResult_t resultHandle ) { return (uint32)0; }
    virtual bool CheckResultSteamID( SteamInventoryResult_t resultHandle, CSteamID steamIDExpected ) { return (bool)0; }
    virtual void DestroyResult( SteamInventoryResult_t resultHandle ) {  }
    virtual bool GetAllItems( SteamInventoryResult_t *pResultHandle ) { return (bool)0; }
    virtual bool GetItemsByID( SteamInventoryResult_t *pResultHandle, ARRAY_COUNT( unCountInstanceIDs ) const SteamItemInstanceID_t *pInstanceIDs, uint32 unCountInstanceIDs ) { return (bool)0; }
    virtual bool SerializeResult( SteamInventoryResult_t resultHandle, OUT_BUFFER_COUNT(punOutBufferSize) void *pOutBuffer, uint32 *punOutBufferSize ) { return (bool)0; }
    virtual bool DeserializeResult( SteamInventoryResult_t *pOutResultHandle, BUFFER_COUNT(punOutBufferSize) const void *pBuffer, uint32 unBufferSize, bool bRESERVED_MUST_BE_FALSE = false ) { return (bool)0; }
    virtual bool GenerateItems( SteamInventoryResult_t *pResultHandle, ARRAY_COUNT(unArrayLength) const SteamItemDef_t *pArrayItemDefs, ARRAY_COUNT(unArrayLength) const uint32 *punArrayQuantity, uint32 unArrayLength ) { return (bool)0; }
    virtual bool GrantPromoItems( SteamInventoryResult_t *pResultHandle ) { return (bool)0; }
    virtual bool AddPromoItem( SteamInventoryResult_t *pResultHandle, SteamItemDef_t itemDef ) { return (bool)0; }
    virtual bool AddPromoItems( SteamInventoryResult_t *pResultHandle, ARRAY_COUNT(unArrayLength) const SteamItemDef_t *pArrayItemDefs, uint32 unArrayLength ) { return (bool)0; }
    virtual bool ConsumeItem( SteamInventoryResult_t *pResultHandle, SteamItemInstanceID_t itemConsume, uint32 unQuantity ) { return (bool)0; }
    virtual bool ExchangeItems( SteamInventoryResult_t *pResultHandle, ARRAY_COUNT(unArrayGenerateLength) const SteamItemDef_t *pArrayGenerate, ARRAY_COUNT(unArrayGenerateLength) const uint32 *punArrayGenerateQuantity, uint32 unArrayGenerateLength, ARRAY_COUNT(unArrayDestroyLength) const SteamItemInstanceID_t *pArrayDestroy, ARRAY_COUNT(unArrayDestroyLength) const uint32 *punArrayDestroyQuantity, uint32 unArrayDestroyLength ) { return (bool)0; }
    virtual bool TransferItemQuantity( SteamInventoryResult_t *pResultHandle, SteamItemInstanceID_t itemIdSource, uint32 unQuantity, SteamItemInstanceID_t itemIdDest ) { return (bool)0; }
    virtual void SendItemDropHeartbeat() {  }
    virtual bool TriggerItemDrop( SteamInventoryResult_t *pResultHandle, SteamItemDef_t dropListDefinition ) { return (bool)0; }
    virtual bool TradeItems( SteamInventoryResult_t *pResultHandle, CSteamID steamIDTradePartner, ARRAY_COUNT(nArrayGiveLength) const SteamItemInstanceID_t *pArrayGive, ARRAY_COUNT(nArrayGiveLength) const uint32 *pArrayGiveQuantity, uint32 nArrayGiveLength, ARRAY_COUNT(nArrayGetLength) const SteamItemInstanceID_t *pArrayGet, ARRAY_COUNT(nArrayGetLength) const uint32 *pArrayGetQuantity, uint32 nArrayGetLength ) { return (bool)0; }
    virtual bool LoadItemDefinitions() { return (bool)0; }
    virtual bool GetItemDefinitionIDs( OUT_ARRAY_COUNT(punItemDefIDsArraySize,List of item definition IDs) SteamItemDef_t *pItemDefIDs, DESC(Size of array is passed in and actual size used is returned in this param) uint32 *punItemDefIDsArraySize ) { return (bool)0; }
    virtual bool GetItemDefinitionProperty( SteamItemDef_t iDefinition, const char *pchPropertyName, OUT_STRING_COUNT(punValueBufferSize) char *pchValueBuffer, uint32 *punValueBufferSize ) { return (bool)0; }
};
static CStub_ISteamInventory g_Stub_ISteamInventory;

class CStub_ISteamVideo : public ISteamVideo
{
public:
    virtual void GetVideoURL( AppId_t unVideoAppID ) {  }
    virtual bool IsBroadcasting( int *pnNumViewers ) { return (bool)0; }
};
static CStub_ISteamVideo g_Stub_ISteamVideo;

class CStub_ISteamGameCoordinator : public ISteamGameCoordinator
{
public:
    virtual EGCResults SendMessage( uint32 unMsgType, const void *pubData, uint32 cubData ) { return k_EGCResultNotLoggedOn; }
    virtual bool IsMessageAvailable( uint32 *pcubMsgSize ) { return (bool)0; }
    virtual EGCResults RetrieveMessage( uint32 *punMsgType, void *pubDest, uint32 cubDest, uint32 *pcubMsgSize ) { return k_EGCResultNoMessage; }
};
static CStub_ISteamGameCoordinator g_Stub_ISteamGameCoordinator;

class CStub_ISteamClient : public ISteamClient
{
public:
    virtual HSteamPipe CreateSteamPipe() { return 1; }
    virtual bool BReleaseSteamPipe( HSteamPipe hSteamPipe ) { return true; }
    virtual HSteamUser ConnectToGlobalUser( HSteamPipe hSteamPipe ) { return 1; }
    virtual HSteamUser CreateLocalUser( HSteamPipe *phSteamPipe, EAccountType eAccountType ) { return 1; }
    virtual void ReleaseUser( HSteamPipe hSteamPipe, HSteamUser hUser ) {  }
    virtual ISteamUser *GetISteamUser( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamUser; }
    virtual ISteamGameServer *GetISteamGameServer( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return nullptr; }
    virtual void SetLocalIPBinding( uint32 unIP, uint16 usPort ) {  }
    virtual ISteamFriends *GetISteamFriends( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamFriends; }
    virtual ISteamUtils *GetISteamUtils( HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamUtils; }
    virtual ISteamMatchmaking *GetISteamMatchmaking( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamMatchmaking; }
    virtual ISteamMatchmakingServers *GetISteamMatchmakingServers( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamMatchmakingServers; }
    virtual void *GetISteamGenericInterface( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { if ( pchVersion && std::strstr( pchVersion, "SteamGameCoordinator" ) ) return &g_Stub_ISteamGameCoordinator; return nullptr; }
    virtual ISteamUserStats *GetISteamUserStats( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamUserStats; }
    virtual ISteamGameServerStats *GetISteamGameServerStats( HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion ) { return nullptr; }
    virtual ISteamApps *GetISteamApps( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamApps; }
    virtual ISteamNetworking *GetISteamNetworking( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamNetworking; }
    virtual ISteamRemoteStorage *GetISteamRemoteStorage( HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamRemoteStorage; }
    virtual ISteamScreenshots *GetISteamScreenshots( HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamScreenshots; }
    virtual void RunFrame() {  }
    virtual uint32 GetIPCCallCount() { return (uint32)0; }
    virtual void SetWarningMessageHook( SteamAPIWarningMessageHook_t pFunction ) {  }
    virtual bool BShutdownIfAllPipesClosed() { return (bool)0; }
    virtual ISteamHTTP *GetISteamHTTP( HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamHTTP; }
    virtual ISteamUnifiedMessages *GetISteamUnifiedMessages( HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamUnifiedMessages; }
    virtual ISteamController *GetISteamController( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamController; }
    virtual ISteamUGC *GetISteamUGC( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamUGC; }
    virtual ISteamAppList *GetISteamAppList( HSteamUser hSteamUser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamAppList; }
    virtual ISteamMusic *GetISteamMusic( HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamMusic; }
    virtual ISteamMusicRemote *GetISteamMusicRemote(HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion) { return &g_Stub_ISteamMusicRemote; }
    virtual ISteamHTMLSurface *GetISteamHTMLSurface(HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion) { return &g_Stub_ISteamHTMLSurface; }
    virtual void DEPRECATED_Set_SteamAPI_CPostAPIResultInProcess( void (*)() ) {  }
    virtual void DEPRECATED_Remove_SteamAPI_CPostAPIResultInProcess( void (*)() ) {  }
    virtual void Set_SteamAPI_CCheckCallbackRegisteredInProcess( SteamAPI_CheckCallbackRegistered_t func ) {  }
    virtual ISteamInventory *GetISteamInventory( HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamInventory; }
    virtual ISteamVideo *GetISteamVideo( HSteamUser hSteamuser, HSteamPipe hSteamPipe, const char *pchVersion ) { return &g_Stub_ISteamVideo; }
};
static CStub_ISteamClient g_Stub_ISteamClient;


extern "C" {

S_API void *g_pSteamClientGameServer = nullptr;

S_API bool S_CALLTYPE SteamAPI_Init() { return true; }
S_API bool S_CALLTYPE SteamAPI_InitSafe() { return true; }
S_API bool S_CALLTYPE SteamInternal_Init() { return true; }
S_API void S_CALLTYPE SteamAPI_Shutdown() {}
S_API bool S_CALLTYPE SteamAPI_RestartAppIfNecessary( uint32 ) { return false; }
S_API void S_CALLTYPE SteamAPI_ReleaseCurrentThreadMemory() {}
S_API void S_CALLTYPE SteamAPI_WriteMiniDump( uint32, void*, uint32 ) {}
S_API void S_CALLTYPE SteamAPI_SetMiniDumpComment( const char * ) {}
S_API void S_CALLTYPE SteamAPI_RunCallbacks() {}
S_API void S_CALLTYPE SteamAPI_RegisterCallback( class CCallbackBase *, int ) {}
S_API void S_CALLTYPE SteamAPI_UnregisterCallback( class CCallbackBase * ) {}
S_API void S_CALLTYPE SteamAPI_RegisterCallResult( class CCallbackBase *, SteamAPICall_t ) {}
S_API void S_CALLTYPE SteamAPI_UnregisterCallResult( class CCallbackBase *, SteamAPICall_t ) {}
S_API bool S_CALLTYPE SteamAPI_IsSteamRunning() { return true; }
S_API void Steam_RunCallbacks( HSteamPipe, bool ) {}
S_API void Steam_RegisterInterfaceFuncs( void * ) {}
S_API HSteamUser Steam_GetHSteamUserCurrent() { return 1; }
S_API const char *SteamAPI_GetSteamInstallPath() { return ""; }
S_API HSteamPipe SteamAPI_GetHSteamPipe() { return 1; }
S_API HSteamUser SteamAPI_GetHSteamUser() { return 1; }
S_API HSteamPipe GetHSteamPipe() { return 1; }
S_API HSteamUser GetHSteamUser() { return 1; }
S_API void SteamAPI_SetTryCatchCallbacks( bool ) {}
S_API void SteamAPI_SetBreakpadAppID( uint32 ) {}
S_API void SteamAPI_UseBreakpadCrashHandler( char const *, char const *, char const *, bool, void *, PFNPreMinidumpCallback ) {}

S_API void * S_CALLTYPE SteamInternal_ContextInit( void *pContextInitData ) {
    struct ContextInit_t { void (*pfn)(void*); uintptr_t counter; CSteamAPIContext ctx; };
    ContextInit_t *p = reinterpret_cast<ContextInit_t *>( pContextInitData );
    if ( p && p->counter != 1 ) {
        p->counter = 1;
        if ( p->pfn ) p->pfn( &p->ctx );
    }
    return p ? &p->ctx : nullptr;
}

S_API void * S_CALLTYPE SteamInternal_CreateInterface( const char *ver ) {
    if ( !ver ) return nullptr;
    if ( std::strncmp( ver, "SteamClient", 11 ) == 0 ) return &g_Stub_ISteamClient;
    if ( std::strncmp( ver, "SteamGameCoordinator", 20 ) == 0 ) return &g_Stub_ISteamGameCoordinator;
    return nullptr;
}

S_API void * S_CALLTYPE SteamGameServerInternal_CreateInterface( const char * ) {
    return nullptr;
}

S_API ISteamClient *SteamClient() { return &g_Stub_ISteamClient; }
S_API ISteamUser *SteamUser() { return &g_Stub_ISteamUser; }
S_API ISteamFriends *SteamFriends() { return &g_Stub_ISteamFriends; }
S_API ISteamUtils *SteamUtils() { return &g_Stub_ISteamUtils; }
S_API ISteamMatchmaking *SteamMatchmaking() { return &g_Stub_ISteamMatchmaking; }
S_API ISteamMatchmakingServers *SteamMatchmakingServers() { return &g_Stub_ISteamMatchmakingServers; }
S_API ISteamUserStats *SteamUserStats() { return &g_Stub_ISteamUserStats; }
S_API ISteamApps *SteamApps() { return &g_Stub_ISteamApps; }
S_API ISteamNetworking *SteamNetworking() { return &g_Stub_ISteamNetworking; }
S_API ISteamRemoteStorage *SteamRemoteStorage() { return &g_Stub_ISteamRemoteStorage; }
S_API ISteamScreenshots *SteamScreenshots() { return &g_Stub_ISteamScreenshots; }
S_API ISteamHTTP *SteamHTTP() { return &g_Stub_ISteamHTTP; }
S_API ISteamUnifiedMessages *SteamUnifiedMessages() { return &g_Stub_ISteamUnifiedMessages; }
S_API ISteamController *SteamController() { return &g_Stub_ISteamController; }
S_API ISteamUGC *SteamUGC() { return &g_Stub_ISteamUGC; }
S_API ISteamAppList *SteamAppList() { return &g_Stub_ISteamAppList; }
S_API ISteamMusic *SteamMusic() { return &g_Stub_ISteamMusic; }
S_API ISteamMusicRemote *SteamMusicRemote() { return &g_Stub_ISteamMusicRemote; }
S_API ISteamHTMLSurface *SteamHTMLSurface() { return &g_Stub_ISteamHTMLSurface; }
S_API ISteamInventory *SteamInventory() { return &g_Stub_ISteamInventory; }
S_API ISteamVideo *SteamVideo() { return &g_Stub_ISteamVideo; }

S_API HSteamPipe SteamGameServer_GetHSteamPipe() { return 0; }
S_API HSteamUser SteamGameServer_GetHSteamUser() { return 0; }
S_API uint32 SteamGameServer_GetIPCCallCount() { return 0; }
S_API bool SteamGameServer_InitSafe( uint32, uint16, uint16, uint16, int, const char * ) { return false; }
S_API bool SteamGameServer_Init( uint32, uint16, uint16, uint16, int, const char * ) { return false; }
S_API bool SteamInternal_GameServer_Init( uint32, uint16, uint16, uint16, int, const char * ) { return false; }
S_API void SteamGameServer_RunCallbacks() {}
S_API void SteamGameServer_Shutdown() {}

} // extern "C"
