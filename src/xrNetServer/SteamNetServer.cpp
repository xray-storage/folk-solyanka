#include "stdafx.h"
#include "SteamNetServer.h"
#include "mutex"
#include "optick/optick.h"
 


// -----------------------------------------------------------------------------
extern SteamNetServer* s_pCallbackInstance = nullptr;
XRNETSERVER_API int	simulate_netwark_ping = 0;		// FPS

void SvSteamNetConnectionStatusChangedCallback(SteamNetConnectionStatusChangedCallback_t *pInfo)
{
	if (s_pCallbackInstance)
	{
		s_pCallbackInstance->OnSteamNetConnectionStatusChanged(pInfo);
	}
}

void ThreadProcessMessages(SteamNetServer* SteamSV)
{
	SteamSV->UpdatingMessages();
}

 
// -----------------------------------------------------------------------------

extern bool ServerHost = false;

SteamNetServer::SteamNetServer(CTimer* timer, BOOL	dedicated)	: BaseServer(timer, dedicated)
{
	m_players.reserve((dedicated) ? GetMaxPlayers() + 1 : GetMaxPlayers()); // 
 	m_pending_clients.clear();
}

// -----------------------------------------------------------------------------

SteamNetServer::~SteamNetServer()
{
}
// -----------------------------------------------------------------------------

void SteamNetServer::_SendTo_LL(ClientID ID, void * data, u32 size, u32 dwFlags, u32 dwTimeout)
{
	EResult result = m_pInterface->SendMessageToConnection(ID.value(), data, size, convert_flags_for_steam(dwFlags), nullptr);
	if (result != k_EResultOK)
	{
		Msg("! [SteamNetServer] ERROR: Failed to send net-packet, reason: %d", result);
	}
}

// -----------------------------------------------------------------------------
			  
bool SteamNetServer::CreateConnection(GameDescriptionData & game_descr, ServerConnectionOptions & connectOpt)
{
 	psNET_Port = START_PORT_LAN_SV;
	m_game_description = game_descr;

	SteamDatagramErrMsg errMsg;
	SteamNetworkingIdentity identity;
	identity.Clear();
	if (strstr(Core.LocalIP, "localhost") != 0)	
		identity.SetLocalHost();

	if (!GameNetworkingSockets_Init(&identity, errMsg))
	{
		Msg("! [SteamNetServer] GameNetworkingSockets_Init failed.  %s", errMsg);
		return false;
	}

	m_pInterface = SteamNetworkingSockets();

	if (m_pInterface == NULL)
	{
		Msg("! [SteamNetServer] Server interface is NULL");
		return false;
	}

	// SETUP SERVER PORT
	SteamNetworkingIPAddr bindServerAddress;
	bindServerAddress.Clear();

	if (strstr(Core.LocalIP, "localhost") != 0)
	{
		bindServerAddress.m_port = (uint16) START_PORT_LAN_SV;
	}
	else
	{
		bindServerAddress.ParseString(Core.LocalIP);
		bindServerAddress.m_port = (uint16) START_PORT_LAN_SV;
	}

	string128 tmp;
	bindServerAddress.ToString(tmp, 128, true);
	Msg("~~~ [SteamNetServer] ServerIP: %s", tmp);

	// SETUP CALLBACK
	SteamNetworkingConfigValue_t opt;
	opt.SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged, (void*)SvSteamNetConnectionStatusChangedCallback);

 	SteamNetworkingUtils()->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_SendBufferSize, 1024 * 1024 * 10); // 10MB Buffer
	SteamNetworkingUtils()->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_TimeoutInitial, 30000);
	SteamNetworkingUtils()->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_TimeoutConnected, 30000);

	// CREATE LISTENER
	m_hListenSock = m_pInterface->CreateListenSocketIP(bindServerAddress, 1, &opt);
	if (m_hListenSock == k_HSteamListenSocket_Invalid)
	{
		Msg("! [SteamNetServer] Failed to listen on port %d", bindServerAddress.m_port);
		return false;
	}

	m_hPollGroup = m_pInterface->CreatePollGroup();
	if (m_hPollGroup == k_HSteamNetPollGroup_Invalid)
	{
		Msg("! [SteamNetServer] Failed to create poll group");
		return false;
	}
 
 	PollConnectionStateChanges();	
	std::thread	(ThreadProcessMessages, this).detach();
	return true;
}

void SteamNetServer::DestroyConnection()
{
 	if (m_pInterface != nullptr)
	{
		/// DisconnectAll();
 		m_hPollGroup = k_HSteamNetPollGroup_Invalid;
		m_hListenSock = k_HSteamListenSocket_Invalid;
	
		m_pInterface = nullptr;
		GameNetworkingSockets_Kill();
	} 
}

// -----------------------------------------------------------------------------
void SteamNetServer::UpdatingMessages()
{
	while (true)
	{
		if (!IsConnectionCreated())	return;

		OPTICK_EVENT("UpdatingMessages");
		PollIncomingMessages();
		PollConnectionStateChanges();

		Sleep(1);
	}	
}

void SteamNetServer::PollConnectionStateChanges()
{
	s_pCallbackInstance = this;
	m_pInterface->RunCallbacks();
}

void SteamNetServer::PollIncomingMessages()
{
	auto Interface = m_pInterface;
	if (!m_pInterface)																			return;

	// Reciving Game Messages

	while (true)
	{
		if (!IsConnectionCreated())	break;
		if (!m_pInterface) break;

 		ISteamNetworkingMessage* pIncomingMsg = nullptr;
 		int numMsgs = m_pInterface->ReceiveMessagesOnPollGroup(m_hPollGroup, &pIncomingMsg, 1);
		if (numMsgs <= 0) break;

		void*	m_data					= pIncomingMsg->m_pData;
		u32	m_size						= pIncomingMsg->m_cbSize;
		HSteamNetConnection m_sender	= pIncomingMsg->m_conn;

		SteamNetConnectionRealTimeStatus_t status;
		EResult res = SteamNetworkingSockets()->GetConnectionRealTimeStatus(m_sender, &status, 0, nullptr);
		MSYS_PING* m_ping = (MSYS_PING*)m_data;

		if (m_size == sizeof(MSYS_PING) && m_ping->sign1 == SIGN1 && m_ping->sign2 == SIGN2)
		{
			// ping - save server time and reply
			m_ping->dwTime_Server = TimerAsync(device_timer);
			ClientID ID; ID.set(m_sender);
			BaseServer::SendTo_LL(ID, m_data, m_size, net_flags(FALSE, FALSE, TRUE, TRUE));
		}
		else
		if (res == k_EResultOK)
		{
			if (status.m_eState == k_ESteamNetworkingConnectionState_Connected)
			{
 				_BaseSV_Recive(m_data, m_size, m_sender);
			}
		} 
 		pIncomingMsg->Release();
	}
 
}
 
// Accepting Connections
void SteamNetServer::ProcessConnection(SteamNetConnectionStatusChangedCallback_t * pInfo)
{
	if (std::find(m_players.begin(), m_players.end(), pInfo->m_hConn) != m_players.end())
	{
		Msg("[SteamNetServer] Connection already exist");
		return;
	}

	// Check to max players
	if (m_players.size() >= m_max_players)
	{
 		m_pInterface->CloseConnection(pInfo->m_hConn, ESessionFull, nullptr, false);
		return;
 	}

	// Add to connection list
	m_players.push_back(pInfo->m_hConn);

	if (!m_pInterface->AcceptConnection(pInfo->m_hConn))
	{
		Msg("! [SteamNetServer] Can't AcceptConnection -> Close connection. ");
		CloseConnection(pInfo->m_hConn, EUnknownReason);
		return;
	}

	if (!m_pInterface->SetConnectionPollGroup(pInfo->m_hConn, m_hPollGroup))
	{
		Msg("! [SteamNetServer] Can't Set PoolGroup -> Close connection. ");
		CloseConnection(pInfo->m_hConn, EUnknownReason);
 	}
}
 
void SteamNetServer::FinishConnection(SClientConnectData &cl_data, HSteamNetConnection connection)
{
	// register client
   	Msg("Finish Connection : %s ", cl_data.name);
	new_client(&cl_data);

 	// send game description to client
	MSYS_GAME_DESCRIPTION sys_gd;
	sys_gd.sign1 = SIGN1;
	sys_gd.sign2 = SIGN2;
	CopyMemory(&sys_gd.data, &m_game_description, sizeof(m_game_description));

	_SendTo_LL(cl_data.clientID, &sys_gd, sizeof(sys_gd), net_flags(TRUE, TRUE, FALSE, FALSE));	
}

void SteamNetServer::OnSteamNetConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t * pInfo)
{
	SteamNetConnectionInfo_t info;
	m_pInterface->GetConnectionInfo(pInfo->m_hConn, &info);
	Msg("! [SteamNetServer] State connection state %u", pInfo->m_info.m_eState);

	// либо через опции, либо через ReceiveMessagesOnConnection
	switch (pInfo->m_info.m_eState)
	{
		case k_ESteamNetworkingConnectionState_Connecting:
		{
			if (!SV_Client)
			{
				CloseConnection(pInfo->m_hConn, EServerShutdown);
				break;
			}

			ProcessConnection(pInfo);	

			SClientConnectData cl_data;
			cl_data.clientID.set(pInfo->m_hConn); // set clientId
 			FinishConnection(cl_data, pInfo->m_hConn);
		}break;
		
		// Ignore if they were not previously connected.  (If they disconnected
		// before we accepted the connection.)
		case k_ESteamNetworkingConnectionState_ClosedByPeer:
		case k_ESteamNetworkingConnectionState_ProblemDetectedLocally:
		{
			if (pInfo->m_eOldState == k_ESteamNetworkingConnectionState_Connected)
			{
				if (pInfo->m_info.m_eState == k_ESteamNetworkingConnectionState_ProblemDetectedLocally)
				{
					Msg("[SteamNetServer] Connection %s problem detected locally, reason %d: %s\n",
						pInfo->m_info.m_szConnectionDescription,
						pInfo->m_info.m_eEndReason,
						pInfo->m_info.m_szEndDebug
					);
				}
				else
				{
					Msg("[SteamNetServer] Connection %s closed by peer, reason %d: %s\n",
						pInfo->m_info.m_szConnectionDescription,
						pInfo->m_info.m_eEndReason,
						pInfo->m_info.m_szEndDebug
					);
				}

				CloseConnection(pInfo->m_hConn, EUnknownReason);
				DestroyClient(pInfo->m_hConn);
			}
		}break;

		case k_ESteamNetworkingConnectionState_None:
			// NOTE: We will get callbacks here when we destroy connections.  You can ignore these.
			break;

		case k_ESteamNetworkingConnectionState_Connected:
			// NOTE: We will get a callback immediately after accepting the connection.
			// Since we are the server, we can ignore this, it's not news to us.
			break;

		default:
			Msg("! [SteamNetServer] unknown steam connection state %d", pInfo->m_info.m_eState);
			break;
	}
}

// -----------------------------------------------------------------------------

void SteamNetServer::DisconnectAll()
{
	if (!m_pInterface)		return; 

 	for (auto connection : m_players)
	{
		if (connection == SV_Client->ID.value())
		{
			DestroyClient(connection);
			continue;
		}
 		m_pInterface->CloseConnection((HSteamNetConnection)connection, EServerShutdown, "server shutdown", false);
 		DestroyClient(connection);
	}
	m_players.clear();

	for (auto &cl_data : m_pending_clients)
	{
		m_pInterface->CloseConnection(cl_data.clientID.value(), EServerShutdown, nullptr, false);
	}
	m_pending_clients.clear();
}
 
bool SteamNetServer::DisconnectClient(IClient * C, LPCSTR Reason)
{
	if (!C) return false;

	CloseConnection(C->ID.value(), EDetailedReason, Reason);
	DestroyClient(C->ID.value());
	return true;
}

void SteamNetServer::CloseConnection(HSteamNetConnection connection, enmDisconnectReason nReason, LPCSTR sReason)
{
	auto player_it = std::find(m_players.cbegin(), m_players.cend(), connection);
	if (player_it != m_players.cend())
	{
		m_players.erase(player_it);
		m_pInterface->CloseConnection(connection, nReason, sReason, false);
	}

	if (!m_pending_clients.empty())
	{
		auto pending_client_it = std::find_if(m_pending_clients.cbegin(), m_pending_clients.cend(),
			[&](const auto &cl_data) {
				return cl_data.clientID == connection;
			}
		);
		if (pending_client_it != m_pending_clients.cend())
		{
			m_pending_clients.erase(pending_client_it);
			m_pInterface->CloseConnection(connection, nReason, sReason, false);
		}
	}
}

void SteamNetServer::DestroyClient(ClientID clientId)
{
	IClient* tmp_client = net_players.GetFoundClient( ClientIdSearchPredicate(clientId) );

	if (tmp_client)
	{
		tmp_client->flags.bConnected = FALSE;
		tmp_client->flags.bReconnect = FALSE;
		OnCL_Disconnected(tmp_client);
		// real destroy
		client_Destroy(tmp_client);
	}
}

// -----------------------------------------------------------------------------

void SteamNetServer::GetIpAddress(SteamNetConnectionInfo_t & info, ip_address & out)
{
	string64 ip_str;
	info.m_addrRemote.ToString(ip_str, sizeof(string64), false);
	out.set(ip_str);
}

bool SteamNetServer::GetClientAddress(ClientID ID, ip_address& address, DWORD* pPort)
{
	SteamNetConnectionInfo_t info;
	if (!m_pInterface->GetConnectionInfo(ID.value(), &info)) return false;
 

	if (pPort != NULL)
 		*pPort = info.m_addrRemote.m_port;
 
	GetIpAddress(info, address);

	return true;
}

// -----------------------------------------------------------------------------

bool SteamNetServer::GetClientPendingMessagesCount(ClientID ID, DWORD & dwPending)
{
	R_ASSERT(m_pInterface);

	SteamNetConnectionRealTimeStatus_t status;
	if (m_pInterface->GetConnectionRealTimeStatus(ID.value(), &status, 0, 0))
	{
		dwPending = status.m_cbPendingReliable + status.m_cbPendingUnreliable;
		return true;
	}

	return false;
}

// -----------------------------------------------------------------------------
void SteamNetServer::UpdateClientStatistic(IClient* C)
{
 	if (C->flags.bLocal) 																return;

	SteamNetConnectionRealTimeStatus_t status;
	if (!m_pInterface->GetConnectionRealTimeStatus(C->ID.value(), &status, 0, 0)) 		return;
 	C->stats.Update(status);
}
