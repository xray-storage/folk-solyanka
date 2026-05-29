#include "stdafx.h"
#include "BaseServer.h"
#include "IBannedClient.h"
#include "IClient.h"

XRNETSERVER_API ClientID BroadcastCID(0xffffffff);
XRNETSERVER_API int psNET_ServerUpdate = 30; // FPS
XRNETSERVER_API int psNET_ServerPending = 3;

// -------------------------------------------------------------------------------------
// ---------------------------- Constructor/Destructor ---------------------------------
// -------------------------------------------------------------------------------------
BaseServer::BaseServer(CTimer* timer, BOOL	Dedicated)	: m_bDedicated(Dedicated)
{
	SV_Client = NULL;
	device_timer = timer;
	stats.clear();
	stats.dwSendTime = TimeGlobal(device_timer);
}

BaseServer::~BaseServer()
{
 	SV_Client = NULL;
}

IClient* BaseServer::ID_to_client(ClientID ID, bool ScanAll)
{
	if (0 == ID.value())			return NULL;
	IClient* ret_client = GetClientByID(ID);
	if (ret_client || !ScanAll)
		return ret_client;

	return NULL;
}

// -------------------------------------------------------------------------------------
// ---------------------------- Initialize Options  ------------------------------------
// -------------------------------------------------------------------------------------
void BaseServer::ParseConnectionOptions(LPCSTR options, ServerConnectionOptions& out)
{
	// SESSION NAME	
	xr_strcpy(out.session_name, options); //sertanly we can use game_descr structure for determinig level_name,
										  // but for backward compatibility we save next line...
	if (strchr(out.session_name, '/'))
		*strchr(out.session_name, '/') = 0;

	// SERVER PORT
  	if (strstr(options, "server_ip="))
	{
 		const char* ServerIP = strstr(options, "server_ip=") + 10;
		if (strchr(ServerIP, '/'))
			strncpy_s(Core.LocalIP, ServerIP, strchr(ServerIP, '/') - ServerIP);
		else
			xr_strcpy(Core.LocalIP, ServerIP);
  	}
}

// -------------------------------------------------------------------------------------
// -------------------------------- Connect/Dissconnect --------------------------------
// -------------------------------------------------------------------------------------
BaseServer::EConnect BaseServer::Connect(LPCSTR options, GameDescriptionData & game_descr)
{
	connect_options = options;
 
	// Parse options
	ServerConnectionOptions connectOpt;
	ParseConnectionOptions(options, connectOpt);

	bool success = CreateConnection(game_descr, connectOpt);
	if (!success)
	{
		return ErrNoError;
	}

	return EConnect::ErrNoError;
}

void BaseServer::Disconnect()
{
	DestroyConnection();
}

// -------------------------------------------------------------------------------------
// -------------------------------- Message Sending  -----------------------------------
// -------------------------------------------------------------------------------------
void BaseServer::SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags, u32 dwTimeout)
{
	_SendTo_LL(ID, data, size, dwFlags, dwTimeout);
}

void BaseServer::SendTo(ClientID ID, NET_Packet& P, u32 dwFlags, u32 dwTimeout)
{
	SendTo_LL(ID, P.B.get_data(), P.B.count, dwFlags, dwTimeout);
}
 
void BaseServer::SendBroadcast(ClientID exclude, NET_Packet& P, u32 dwFlags)
{
	// Perform broadcasting
	for (auto Client : net_players.getPlayers())
	{
		if (Client->ID == exclude || !Client->flags.bConnected)
			continue;

		SendTo(Client->ID, P, dwFlags);
	}
}

// ---------------------------------------------------------------------------------------
// -------------------------------- OnMessage Reciver  -----------------------------------
// ---------------------------------------------------------------------------------------
void BaseServer::_BaseSV_Recive(const void* data, u32 data_size, u32 param)
{
	if (data_size >= NET_PacketSizeLimit)
	{
		Msg("! too large packet size[%d] received, DoS attack?", data_size);
		return;
	}
  
	pool_messages.emplace_back(data, data_size, param);
}

void BaseServer::ProcessMessages()
{
	csPoolLock.lock();

	for (auto& message : pool_messages)
	{
		u32	result = OnMessage(message.P, message.Id);				// Специально сделал потому что есть OnMessageSync(Вызова может зависнуть поток)
		if (result)
			SendBroadcast(message.Id, message.P, result);
	}
	pool_messages.clear();

	csPoolLock.unlock();
}

// ---------------------------------------------------------------------------------------
// ----------------------------- HasBandwidth/Statistic  ---------------------------------
// ---------------------------------------------------------------------------------------

void	BaseServer::ClearStatistic()
{
	stats.clear();
	struct StatsClearFunctor
	{
		static void Clear(IClient* client)
		{
			client->stats.Clear();
		}
	};
	net_players.ForEachClientDo(StatsClearFunctor::Clear);
};
 
bool BaseServer::HasBandwidth(IClient * C)
{
	u32	dwTime = TimeGlobal(device_timer);
	u32	dwInterval = 0;

	if (C->ID.compare(1)) // is Server ID !
	{
		UpdateClientStatistic(C);
		C->dwTime_LastUpdate = dwTime;
		dwInterval = 1000;
		return true;
	}

	if (psNET_ServerUpdate != 0) 
		dwInterval = 1000 / psNET_ServerUpdate;
 
	if (psNET_ServerUpdate != 0 && (dwTime - C->dwTime_LastUpdate) > dwInterval)
	{
		//check queue for "empty" state
		DWORD dwPending;
		if (!GetClientPendingMessagesCount(C->ID.value(), dwPending))
		{
			return false;
		}

		if (dwPending > u32(psNET_ServerPending))
		{
			C->stats.dwTimesBlocked++;
			return false;
		};

		UpdateClientStatistic(C);
		// ok
		C->dwTime_LastUpdate = dwTime;
		return true;
	}

	return false;
}
// -----------------------------------------------------------------------------
