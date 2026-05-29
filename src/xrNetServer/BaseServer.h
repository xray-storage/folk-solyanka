#pragma once
#include "NET_Shared.h"
#include "ip_filter.h"
#include "PlayersMonitor.h"
#include "IClient.h"
#include "ServerConnectionOptions.h"

class CServerInfo;
class IBannedClient;
struct ip_address;

// -----------------------------------------------------------------------------

class XRNETSERVER_API IServerStatistic
{
public:
	void    clear()
	{
		bytes_out = bytes_out_real = 0;
		bytes_in = bytes_in_real = 0;

		dwBytesSended = 0;
		dwSendTime = 0;
		dwBytesPerSec = 0;
	}

	u32		bytes_out, bytes_out_real;
	u32		bytes_in, bytes_in_real;

	u32		dwBytesSended;
	u32		dwSendTime;
	u32		dwBytesPerSec;
};

// -----------------------------------------------------------------------------

struct ClientIdSearchPredicate
{
	ClientID clientId;
	ClientIdSearchPredicate(ClientID clientIdToSearch) :
		clientId(clientIdToSearch)
	{
	}
	inline bool operator()(IClient* client) const
	{
		return client->ID == clientId;
	}
};

// -----------------------------------------------------------------------------

class XRNETSERVER_API BaseServer
{
public:
	enum EConnect
	{
		ErrConnect,
		ErrMax,
		ErrNoError = ErrMax,
	};
 
protected:
	xr_vector<IBannedClient*>		BannedAddresses;
	ip_filter						m_ip_filter;

	IClient*						SV_Client;
	PlayersMonitor					net_players;
	shared_str						connect_options;

	// statistic
	IServerStatistic				stats;
	CTimer*							device_timer;
	u16								psNET_Port;
	bool							m_bDedicated;

public:
	BaseServer(CTimer* timer, BOOL	Dedicated);
	virtual ~BaseServer();


	// Необходимо переместить в мастер сервер ! ->

	IC const shared_str&			GetConnectOptions() const { return connect_options; }

protected:
	void							ParseConnectionOptions(LPCSTR options, ServerConnectionOptions& out);

	virtual bool					CreateConnection(GameDescriptionData& game_descr, ServerConnectionOptions& opt) = 0;
	virtual void					DestroyConnection() = 0;

	virtual bool					GetClientPendingMessagesCount(ClientID ID, DWORD& dwPending) = 0;
	virtual IClient*				new_client(SClientConnectData* cl_data) = 0;

public:
	IC int							GetPort() const { return psNET_Port; };
	IC u32							GetMaxPlayers() const { return 128; }

	EConnect						Connect(LPCSTR options, GameDescriptionData & game_descr);
	void							Disconnect();

	IClient*						ID_to_client(ClientID ID, bool ScanAll = false);
 	virtual void					OnCL_Connected(IClient* C) = 0;
	virtual void					OnCL_Disconnected(IClient* C) = 0;

	bool							HasBandwidth(IClient* C);

	// statistic
	const IServerStatistic*			GetStatistic() { return &stats; }
	void							ClearStatistic();
	virtual void					UpdateClientStatistic(IClient* C) = 0;

	// disconnect
	virtual bool					DisconnectClient(IClient* C, LPCSTR Reason) = 0;
 
	// send
	virtual void					SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags = DPNSEND_GUARANTEED, u32 dwTimeout = 0);
 	void							SendTo(ClientID ID, NET_Packet& P, u32 dwFlags = DPNSEND_GUARANTEED, u32 dwTimeout = 0);
 	virtual void					SendBroadcast(ClientID exclude, NET_Packet& P, u32 dwFlags = DPNSEND_GUARANTEED);

	IC		u32						GetClientsCount() { return net_players.ClientsCount(); };
	IC		IClient*				GetServerClient() { return SV_Client; };
	IC		IClient*				GetClientByID(ClientID clientId) { return net_players.GetFoundClient(ClientIdSearchPredicate(clientId)); };
 

	virtual bool					GetClientAddress(ClientID ID, ip_address& Address, DWORD* pPort = NULL) = 0;

	// extended functionality
 	virtual u32						OnMessage(NET_Packet& P, ClientID sender) { return 0; };	// Non-Zero means broadcasting with "flags" as returned

	virtual IClient*	  			client_Create() = 0; // create client info
 	virtual void			  		client_Destroy(IClient* C) = 0; // destroy client info
 	virtual void			 		GetServerInfo(CServerInfo* si) {};
 
	template<typename SearchPredicate>
	IClient*						FindClient(SearchPredicate const & predicate) { return net_players.GetFoundClient(predicate); }
	template<typename ActionFunctor>
	void							ForEachClientDo(ActionFunctor & action) { net_players.ForEachClientDo(action); }
	template<typename SenderFunctor>
	void					ForEachClientDoSender(SenderFunctor & action) { net_players.ForEachClientDo(action); }

	// Multipacked Sender Replaced : 
	struct ServerMessage
	{
		NET_Packet P;
		ClientID Id;

		ServerMessage(const void* data, u32 data_size, u32 id)
		{
			P.construct(data, data_size);
			Id.set(id);
		}
	};

	xrCriticalSection				csPoolLock;
	xr_vector < ServerMessage>		pool_messages;
	virtual void					ProcessMessages();
	virtual void					_BaseSV_Recive(const void* data, u32 data_size, u32 param);
	virtual void					_SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags = DPNSEND_GUARANTEED, u32 dwTimeout = 0) = 0;
};

