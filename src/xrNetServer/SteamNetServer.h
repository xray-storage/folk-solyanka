#pragma once
#include "BaseServer.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include "GameNetworkingSockets/steam/steamnetworkingsockets.h"
#include "GameNetworkingSockets/steam/isteamnetworkingutils.h"
#pragma warning(pop)

enum enmDisconnectReason
{
	EUnknownReason = k_ESteamNetConnectionEnd_App_Min + 1,
	EDetailedReason = k_ESteamNetConnectionEnd_App_Min + 2,
	EInvalidPassword = k_ESteamNetConnectionEnd_App_Min + 3,
	ESessionFull = k_ESteamNetConnectionEnd_App_Min + 4,
	EPlayerBanned = k_ESteamNetConnectionEnd_App_Min + 5,
	EServerShutdown = k_ESteamNetConnectionEnd_App_Min + 6
};
 
class XRNETSERVER_API SteamNetServer : public BaseServer
{
 	friend void SvSteamNetConnectionStatusChangedCallback(SteamNetConnectionStatusChangedCallback_t* pInfo);
private:
	ISteamNetworkingSockets*	  m_pInterface = nullptr;
	HSteamListenSocket            m_hListenSock = k_HSteamListenSocket_Invalid;
	HSteamNetPollGroup            m_hPollGroup = k_HSteamListenSocket_Invalid;
	HSteamNetPollGroup            m_hPollGroupAutorize = k_HSteamListenSocket_Invalid;

	GameDescriptionData           m_game_description;

 	bool						  m_bServerClientConnected = false;
	u32							  m_socket_connections		= 0;
 	u32							  m_max_players				= 64;
  
 
	// Using in update thread!
	xr_vector<HSteamNetConnection> m_players;
	xr_vector<SClientConnectData>  m_pending_clients;
public:
	SteamNetServer(CTimer* timer, BOOL	dedicated);
	virtual ~SteamNetServer();

private:	
	// Проверяем авторизацию
	void					FinishConnection(SClientConnectData& cl_data, HSteamNetConnection connection);
	void					ProcessConnection(SteamNetConnectionStatusChangedCallback_t* pInfo);
 	void					OnSteamNetConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t* pInfo);
 


	// update thread
	
	// xrServer-> ProcessMessages calls ! Thread Safe !
public:
	virtual void			UpdatingMessages();

private:
	void			        PollConnectionStateChanges();
	void			        PollIncomingMessages();

	// Разрыв соеденения
	void			        DisconnectAll();
	void			        CloseConnection(HSteamNetConnection connection, enmDisconnectReason nReason = EUnknownReason, LPCSTR sReason = nullptr);
	void			        DestroyClient(ClientID clientId);
 	void			        GetIpAddress(SteamNetConnectionInfo_t& info, ip_address& out);

protected:
	virtual bool			CreateConnection(GameDescriptionData& game_descr, ServerConnectionOptions& opt) override;
	virtual void			DestroyConnection() override;

	virtual bool			GetClientPendingMessagesCount(ClientID ID, DWORD& dwPending) override;
	virtual void			_SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags = DPNSEND_GUARANTEED, u32 dwTimeout = 0) override;

public:
	virtual void			UpdateClientStatistic(IClient* C) override;

	virtual bool			GetClientAddress(ClientID ID, ip_address& Address, DWORD* pPort = NULL) override;
	virtual bool			DisconnectClient(IClient* C, LPCSTR Reason) override;	 

	// Остальное
	bool					IsConnectionCreated() { return m_hListenSock != k_HSteamListenSocket_Invalid; }

};
