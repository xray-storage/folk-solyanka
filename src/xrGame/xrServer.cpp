// xrServer.cpp: implementation of the xrServer class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"

#pragma warning(disable:4995)
#include "xrServer.h"
#include "xrMessages.h"
#include "xrServer_Objects_ALife_All.h"
#include "level.h"
#include "game_cl_base.h"
#include "game_sv_mp.h"
#include "ai_space.h"
#include "../xrEngine/IGame_Persistent.h"
#include "string_table.h"
#include "object_broker.h"

#include "../xrEngine/XR_IOConsole.h"
#include "ui/UIInventoryUtilities.h"
#include <functional>
#include <malloc.h>

// --------------------------------------------------------------------
u32 g_sv_traffic_optimization_level = eto_none;

xrClientData::xrClientData	() : IClient(Device.GetTimerGlobal())
{
	ps = NULL;
	Clear		();
}

void xrClientData::SetAdminRights(bool value)
{
	if (value == true)
   		Msg("* (Give Admin Rights) for Client: %u | IP: %s", ID.value(), m_cAddress.to_string());

 	m_admin_rights.m_has_admin_rights = value;
	m_admin_rights.m_dwLoginTime	  = Device.dwTimeGlobal;
}

void xrClientData::Clear()
{
	owner									= NULL;
	net_Ready								= FALSE;
	net_Accepted							= FALSE;
	net_PassUpdates							= TRUE;
	m_ping_warn.m_maxPingWarnings			= 0;
	m_ping_warn.m_dwLastMaxPingWarningTime	= 0;
	SetAdminRights(FALSE);

};

xrClientData::~xrClientData()
{
	xr_delete(ps);
}


// -----------------------------------------------------------------------------
xrServer::xrServer() : inherited(Device.GetTimerGlobal(), g_dedicated_server)
{
 	m_aDelayedPackets.clear();

	update_30 = 0;
	update_20 = 0;
	update_10 = 0;
	update_5 = 0;
	update_1 = 0;
	update_10sec = 0;
}

xrServer::~xrServer()
{
	struct ClientDestroyer
	{
		static bool true_generator(IClient*)
		{
			return true;
		}
	};
	IClient* tmp_client = net_players.GetFoundClient(&ClientDestroyer::true_generator);
	while (tmp_client)
	{
		client_Destroy(tmp_client);
		tmp_client = net_players.GetFoundClient(&ClientDestroyer::true_generator);
	}
	m_aDelayedPackets.clear();

	csEntity.lock();
	entities.clear();
	csEntity.unlock();
}

//--------------------------------------------------------------------
CSE_Abstract*	xrServer::ID_to_entity		(u16 ID)
{
 	if (0xffff==ID)				return 0;

	std::lock_guard lock(csEntity);
 
	xrS_entities::iterator	I	= entities.find	(ID);
	if (entities.end()!=I)		
		return I->second;

	else						return 0;
}

// -- Client --
//--------------------------------------------------------------------
u32	g_sv_Client_Reconnect_Time = 3;

void xrServer::create_direct_client()
{
	SClientConnectData cl_data;
	cl_data.clientID.set(1);
	xr_strcpy(cl_data.name, "single_player");
	cl_data.process_id = GetCurrentProcessId();

	new_client(&cl_data);
}

// Регистарция серверного клиента
void		xrServer::Server_Client_Check(IClient* CL)		
{
	if (SV_Client && SV_Client->ID == CL->ID)
	{
		if (!CL->flags.bConnected)
			SV_Client = NULL;
		return;
	};

	if (SV_Client && SV_Client->ID != CL->ID)		return;
	if (!CL->flags.bConnected) 						return;

	if (CL->process_id == GetCurrentProcessId())
	{
		CL->flags.bLocal = 1;
		SV_Client = (xrClientData*)CL;
		Msg("New SV client 0x%08x", SV_Client->ID.value());
	}
	else
	{
		CL->flags.bLocal = 0;
	}
};

IClient*	xrServer::client_Create		()
{
	return xr_new<xrClientData> ();
} 

IClient*	xrServer::client_Find_Get	(ClientID ID)
{
	DWORD dwPort			= 0;
	ip_address tmp_ip_address;

	if (ID.compare(1))
		GetClientAddress(ID, tmp_ip_address, &dwPort );
	else
		tmp_ip_address.set( "127.0.0.1" );

	IClient* newCL = client_Create();
	newCL->ID = ID;
	
	if(ID.compare(1))
	{
		newCL->m_cAddress	= tmp_ip_address;	
		newCL->m_dwPort		= dwPort;
	}

	newCL->server			= this;
	net_players.AddNewClient(newCL);

#ifndef MASTER_GOLD
	Msg		("# New player created.");
#endif // #ifndef MASTER_GOLD
	return newCL;
};
 
void		xrServer::client_Destroy	(IClient* C)
{
	// Delete assosiated entity
	IClient* alife_client = net_players.FindAndEraseClient(std::bind(std::equal_to<IClient*>(), std::placeholders::_1, C));

	if (alife_client)
	{
		CSE_Abstract* pOwner	= static_cast<xrClientData*>(alife_client)->owner;
		CSE_Spectator* pS		= smart_cast<CSE_Spectator*>(pOwner);
		if (pS)
		{
			NET_Packet			P;
			P.w_begin			(M_EVENT);
			P.w_u32				(Level().timeServer());//Device.TimerAsync());
			P.w_u16				(GE_DESTROY);
			P.w_u16				(pS->ID);
			SendBroadcast		(C->ID,P,net_flags(TRUE,TRUE));
		};

		DelayedPacket pp;
		pp.SenderID = alife_client->ID;
		xr_deque<DelayedPacket>::iterator it;
		do{
			it						=std::find(m_aDelayedPackets.begin(),m_aDelayedPackets.end(), pp);
			if(it!=m_aDelayedPackets.end())
			{
				m_aDelayedPackets.erase	(it);
				Msg("removing packet from delayed event storage");
			}else
				break;
		}while(true);
		
		if (pOwner)
		{
			game->CleanDelayedEventFor(pOwner->ID);
		}
		
 		xrClientData*	xr_client = static_cast<xrClientData*>(alife_client);
		m_disconnected_clients.Add(xr_client); 				
	}
}

void		xrServer::GetPooledState(xrClientData* xrCL)
{
	xrClientData* pooled_client = m_disconnected_clients.Get(xrCL);
	if (!pooled_client)		return;

	NET_Packet	tmp_packet;
	u16			tmp_fake;
	tmp_packet.w_begin				(M_SPAWN);
	pooled_client->ps->net_Export	(tmp_packet, TRUE);
	tmp_packet.r_begin				(tmp_fake);
	xrCL->ps->net_Import			(tmp_packet);
	xrCL->ps->flags__ = 0; // reset flags
	xrCL->flags.bReconnect			= TRUE;
	xr_delete						(pooled_client);
}

/***************************/
/*** PROCESSING MESSAGES ***/
/***************************/

xr_vector<shared_str>	_tmp_log;
void console_log_cb(LPCSTR text)
{
	_tmp_log.push_back	(text);
}

u32 xrServer::OnDelayedMessage	(NET_Packet& P, ClientID sender)			// Non-Zero means broadcasting with "flags" as returned
{
	u16						type;
	P.r_begin				(type);

	xrClientData* CL				= ID_to_client(sender);

	switch (type)
	{
		case M_CLIENT_REQUEST_CONNECTION_DATA:
		{
			IClient* tmp_client = net_players.GetFoundClient(ClientIdSearchPredicate(sender));
 			OnCL_Connected(tmp_client);
		}break;

		case M_REMOTE_CONTROL_CMD:
		{
			if(CL->m_admin_rights.m_has_admin_rights)
			{
				string1024			buff;
				P.r_stringZ			(buff);
				Msg("* Radmin [%s] is running command: %s", CL->ps->getName(), buff);
				SetLogCB			(console_log_cb);
				_tmp_log.clear		();
				
				string256	result_command;
				string64	tmp_number_str;
				xr_sprintf(tmp_number_str, " raid:%u", CL->ID.value());
				xr_strconcat(result_command, buff, tmp_number_str);
				Console->Execute	(result_command);
				SetLogCB			(NULL);

				NET_Packet			P_answ;			
				for(u32 i=0; i<_tmp_log.size(); ++i)
				{
					P_answ.w_begin		(M_REMOTE_CONTROL_CMD);
					P_answ.w_stringZ	(_tmp_log[i]);
					SendTo				(sender,P_answ,net_flags(TRUE,TRUE));
				}
			}
			else
			{
				NET_Packet			P_answ;			
				P_answ.w_begin		(M_REMOTE_CONTROL_CMD);
				P_answ.w_stringZ	("you dont have admin rights");
				SendTo				(sender,P_answ,net_flags(TRUE,TRUE));
			}
		}break;
	}

	return 0;
}

u32	xrServer::OnMessageSync(NET_Packet& P, ClientID sender)
{
   	return OnMessage(P, sender);
}

u32 xrServer::OnMessage	(NET_Packet& P, ClientID sender)			// Non-Zero means broadcasting with "flags" as returned
{
	u16			type;
	P.r_begin	(type);

 	xrClientData* CL				= ID_to_client(sender);
	switch (type)
	{
		case M_IMGUI_EVENT:
		{
			SendTo(SV_Client->ID, P, net_flags(true, true));
		}break;

		case M_UPDATE:	
		{
			Process_update			(P,sender);						// No broadcast
 		}break;

		case M_SPAWN:	
		{
			if (CL->flags.bLocal)
				Process_spawn		(P,sender);	

 		}break;

		case M_EVENT:	
		{
			Process_event			(P,sender);
 		}break;

		case M_EVENT_PACK:
		{
			// Не вылазит за u8 ! 255 Byte | Базовый на 1024 !
			NET_Packet	tmpP;
			while (!P.r_eof())
			{
				u8 size = P.r_u8();
  				tmpP._read_other(P, size);
   				OnMessage			(tmpP, sender);
			};			
		}break;

		case M_CL_UPDATE:
		{
			xrClientData* CL		= ID_to_client	(sender);
			if (!CL)				break;
			CL->net_Ready			= TRUE;

			if (!CL->net_PassUpdates)
				break;
			//-------------------------------------------------------------------
			u32 ClientPing = CL->stats.getPing();
			P.w_seek(P.r_tell()+2, &ClientPing, 4);
			//-------------------------------------------------------------------
			if (SV_Client) 
				SendTo	(SV_Client->ID, P, net_flags(TRUE, TRUE));
 		}break;

		case M_MOVE_PLAYERS_RESPOND:
		{
			xrClientData* CL		= ID_to_client	(sender);
			if (!CL)				break;
			CL->net_Ready			= TRUE;
			CL->net_PassUpdates		= TRUE;
		}break;

		//-------------------------------------------------------------------
		case M_CL_INPUT:
		{
			xrClientData* CL		= ID_to_client	(sender);
			if (CL)	CL->net_Ready	= TRUE;
			if (SV_Client) SendTo	(SV_Client->ID, P, net_flags(TRUE, TRUE));
 		}break;

		case M_GAMEMESSAGE:
		{
			SendBroadcast			(BroadcastCID,P,net_flags(TRUE,TRUE));
 		}break;

		case M_CLIENTREADY:
		{
			game->OnPlayerConnectFinished(sender);
  		}break;

		case M_SWITCH_DISTANCE:
		{
			game->switch_distance	(P,sender);
 		}break;

		case M_CHANGE_LEVEL:
		{
			game->AddDelayedEvent(P, GAME_EVENT_CHANGE_LEVEL, 0, sender);
  		}break;

		case M_SAVE_GAME:
		{
			game->save_game			(P,sender);
 		}break;

		case M_LOAD_GAME:
		{
			game->load_game			(P,sender);
			SendBroadcast			(BroadcastCID,P,net_flags(TRUE,TRUE));
 		}break;

		case M_RELOAD_GAME:
		{
			SendBroadcast			(BroadcastCID,P,net_flags(TRUE,TRUE));
 		}break;
		
		case M_SAVE_PACKET:
		{
			Process_save			(P,sender);
 		}break;

		case M_CLIENT_REQUEST_CONNECTION_DATA:
		{
			AddDelayedPacket(P, sender);
		}break;

		case M_CHAT_MESSAGE:
		{
			xrClientData *l_pC			= ID_to_client(sender);
			OnChatMessage				(&P, l_pC);
		}break;

		case M_SV_MAP_NAME:
		{
			xrClientData *l_pC			= ID_to_client(sender);
			OnProcessClientMapData		(P, l_pC->ID);
		}break;


		case M_CHANGE_LEVEL_GAME:
		{
			ClientID CID; CID.set		(0xffffffff);
			SendBroadcast				(CID,P,net_flags(TRUE,TRUE));
		}break;

		case M_CL_AUTH:
		{
			game->AddDelayedEvent		(P,GAME_EVENT_PLAYER_AUTH, 0, sender);
		}break;

		case M_CREATE_PLAYER_STATE:
		{
			game->AddDelayedEvent		(P,GAME_EVENT_CREATE_PLAYER_STATE, 0, sender);
		}break;
 		
		case M_REMOTE_CONTROL_AUTH:
		{
		}break;

		case M_REMOTE_CONTROL_CMD:
		{
			AddDelayedPacket(P, sender);
		}break;
	
		case M_SCRIPT_EVENT:
		{
			OnScriptEvent(P, sender);
		}break;
		
		case M_VOICE_MESSAGE:
		{
			OnVoiceMessage(P, sender);
		}break;

		case M_CL_UPDATE_ACTIVE_SLOT:
		{
			SendBroadcast(sender, P, net_flags(true, true));
		}break;
	}

	return							inherited::OnMessage(P, sender);
}
   
/***************************/
/*** SENDING MESSAGES ******/
/***************************/

void xrServer::SendTo(ClientID ID, NET_Packet& P, u32 dwFlags, u32 dwTimeout)
{
 	SendTo_LL(ID, P.B.get_data(), P.B.count, dwFlags, dwTimeout);
}
 
void xrServer::SendTo_LL(ClientID ID, void* data, u32 size, u32 dwFlags, u32 dwTimeout)
{
	if ( SV_Client && SV_Client->ID == ID )
	{
		// optimize local traffic
		Level().OnMessage(data, size);
	}
	else
	{
		IClient* pClient = ID_to_client(ID);
		VERIFY2(pClient && pClient->flags.bConnected, "trying to send packet to disconnected client");
		if (!pClient || !pClient->flags.bConnected)
			return;

		inherited::_SendTo_LL(ID, data, size, dwFlags, dwTimeout);
	}
}
 
void xrServer::SendBroadcast(ClientID exclude, NET_Packet& P, u32 dwFlags)
{
	for (auto clID : net_players.getPlayers())
	{
		xrClientData* tmp_client = static_cast<xrClientData*>(clID);
		if ( clID->ID == exclude ||
			!clID->flags.bConnected || 
			!tmp_client || 
			!tmp_client->net_Accepted)
		{ 
			// Msg("Broadcast SkipID (%s) connected(%s) net_accepted(%s) tmp_cl(%p)",
			// 	clID->ID == exclude      ? "true" : "false", 
			// 	clID->flags.bConnected   ? "true" : "false",
			// 	tmp_client->net_Accepted ? "true" : "false",
			// 	tmp_client
			// );
			continue;
		}

		SendTo_LL(clID->ID, P.B.get_data(), P.B.count, dwFlags);
	}
}

/***************************/
/*** CREATE ENTITYS ********/
/***************************/

// --------------------------------------------------------------------
CSE_Abstract*	xrServer::entity_Create		(LPCSTR name)
{
	return F_entity_Create(name);
}

void			xrServer::entity_Destroy	(CSE_Abstract *&P)
{
 	R_ASSERT					(P);

	std::lock_guard lock(csEntity);

	entities.erase				(P->ID);
	m_tID_Generator.vfFreeID	(P->ID, Device.TimerAsync());

	if(P->owner && P->owner->owner==P)		P->owner->owner		= NULL;
 	if(P->owner)							P->owner = NULL;

	if (!ai().get_alife() || !P->m_bALifeControl)
	{
		F_entity_Destroy		(P);
	}
}

CSE_Abstract*	xrServer::GetEntity			(u32 Num)
{
	std::lock_guard lock(csEntity);

	xrS_entities::iterator	I = entities.begin(), E = entities.end();
	for (u32 C=0; I!=E; ++I,++C)
	{
		if (C == Num) 
			return I->second;
	};
	return NULL;
}

xrS_entities*	xrServer::GetEntitys()
{
	return &entities;
}

/***************************/
/*** On Events States ******/
/***************************/

void			xrServer::OnChatMessage(NET_Packet* P, xrClientData* CL)
{
	if (!CL->net_Ready)		return;

	u16 m_team = P->r_s16(); 
	auto SenderPS = CL->ps;
	for (auto clID : net_players.getPlayers())
	{
		xrClientData* xr_client = static_cast<xrClientData*>(clID);
		if (!xr_client || !xr_client->ps)					continue;

		game_PlayerState* ps = xr_client->ps;
		if (!ps)											continue;
		if (!xr_client->net_Ready)							continue;
		if (m_team != -1 && ps->team != m_team)				continue;
 
		if (SenderPS->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD)
			&&  !ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD))
		{
			continue;
		}

		SendTo(clID->ID, *P);
	}
};

void			xrServer::OnVoiceMessage(NET_Packet& P, ClientID sender)
{
	xrClientData* pClient = (xrClientData*)ID_to_client(sender);

	if (!pClient || !pClient->net_Ready) return;
	game_PlayerState* ps = pClient->ps;
	if (!ps) return;
	if (!pClient->owner) return;
  
	struct send_voice_message
	{
		xrServer* m_server;
		NET_Packet* m_packet;
		xrClientData* m_from;
		float m_voiceDistanceSqr;

		void operator()(IClient* client)
		{
			if (client == m_server->GetServerClient()) return;

			xrClientData* CL = static_cast<xrClientData*>(client);
			if (!CL || !CL->net_Ready || !CL->owner || !m_from->owner || !m_from->ps) return;
 			if (CL->ID == m_from->ID) return;

			game_PlayerState* ps = CL->ps;
			if (!ps || ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD)) return;

			// se7kills (Отправляем всем игрокам)
			//float distanceSqr = CL->owner->Position().distance_to_sqr(m_from->owner->Position());
			//
			//if (distanceSqr <= m_voiceDistanceSqr)
			//{
			//	m_server->SendTo(CL->ID, *m_packet, net_flags(FALSE, TRUE, TRUE, TRUE));
			//}
 
			m_server->SendTo(CL->ID, *m_packet, net_flags(FALSE, TRUE, TRUE, TRUE));
		}
	};

	u8 distance = P.r_u8(); // distance byte
	float voiceDistanceSqr = (float)distance * (float)distance;

	send_voice_message tmp_functor;
	tmp_functor.m_server = this;
	tmp_functor.m_packet = &P;
	tmp_functor.m_from = pClient;
	tmp_functor.m_voiceDistanceSqr = voiceDistanceSqr;

	ForEachClientDo(tmp_functor);
};

// --------------------------------------------------------------------

void xrServer::ProceedDelayedPackets()
{
	OPTICK_EVENT("ProceedDelayedPackets");
	DelayedPackestCS.lock();
	while (!m_aDelayedPackets.empty())
	{
		DelayedPacket& DPacket	= *m_aDelayedPackets.begin();
		OnDelayedMessage(DPacket.Packet, DPacket.SenderID);
 		m_aDelayedPackets.pop_front();
	}
	DelayedPackestCS.unlock();
};

void xrServer::AddDelayedPacket	(NET_Packet& Packet, ClientID Sender)
{
	DelayedPackestCS.lock();
 	m_aDelayedPackets.push_back(DelayedPacket());
	
	DelayedPacket* NewPacket = &(m_aDelayedPackets.back());
	NewPacket->SenderID = Sender;
	NewPacket->Packet._copy(Packet);

  	DelayedPackestCS.unlock();
}
   
/***************************/
/*** SCRIPT EVENTS	 *******/
/***************************/

void xrServer::OnScriptEvent(NET_Packet & P, ClientID sender)
{
	ScriptEvent& pEvent = script_server_events.emplace_back();
	pEvent.SenderID = sender.value();
	pEvent.Packet._copy(P); // правильная копия пакета !
}
 
ScriptEvent * xrServer::GetLastServerScriptEvent()
{
	R_ASSERT2(script_server_events.size() > 0, "empty script server events");
	return &(script_server_events.back());
}

void xrServer::PopLastServerScriptEvent()
{
	script_server_events.pop_back();
}

u32 xrServer::GetSizeServerScriptEvent()
{
	return script_server_events.size();
}

// --------------------------------------------------------------------

shared_str xrServer::level_name(const shared_str& server_options) const
{
	return	(game->level_name(server_options));
}

shared_str xrServer::level_version(const shared_str& server_options) const
{
	return	(game_sv_GameState::parse_level_version(server_options));
}

