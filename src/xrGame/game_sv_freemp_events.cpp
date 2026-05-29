#include "stdafx.h"
#include "game_sv_freemp.h"

#include "Actor.h"
#include "actor_mp_client.h"
#include "UILeaderPanel.h"

/* base class accessors
* 
	// Main accessors
	// PLAYER STATE GETTERS
	virtual		game_PlayerState*	get_eid					(u16 id);
	virtual		game_PlayerState*	get_id					(ClientID id);

	// PLAYER CLIENT GETTER
	virtual		void* get_client(u16 id); //if exist

	// PLAYER NAME
	virtual		LPCSTR				get_name_id				(ClientID id);
				LPCSTR				get_player_name_id		(ClientID id);

	// ID TO GAMEID
	virtual		u16					get_id_2_eid			(ClientID id);
	virtual		u32					get_players_count		();

	// CSE ENTITY FROM ID
	CSE_Abstract*		get_entity_from_eid		(u16 id);
*/


// player disconnect
void game_sv_freemp::OnPlayerDisconnect(ClientID id_who, LPSTR Name, u16 GameID)
{
	delete_player_from_squad(GameID);


	game_PlayerState* ps = get_eid(GameID);
	
	if (ps != nullptr)
	{
 		delete_player_from_player_list( find_squad_by_squadid(ps->MPSquadID), ps);
		Msg("Remove Player[%d] By PlayerState from Squad[%d]", ps->GameID, ps->MPSquadID);
	}


 	inherited::OnPlayerDisconnect(id_who, Name, GameID);
	CActorMP* pActor = smart_cast<CActorMP*>(Level().Objects.net_Find(GameID));

	if (pActor)
		pActor->DestroyObject();
}

void game_sv_freemp::OnPlayerKillPlayer(game_PlayerState* ps_killer, game_PlayerState* ps_killed, KILL_TYPE KillType, SPECIAL_KILL_TYPE SpecialKillType, CSE_Abstract* pWeaponA)
{
	if (ps_killed)
	{
		ps_killed->setFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD);
		ps_killed->DeathTime = Device.dwTimeGlobal;
	}

	signal_Syncronize();
}


// player connect #1
void game_sv_freemp::OnPlayerConnect(ClientID id_who)
{
	Msg("* OnPlayerConnect: %u", id_who);

	inherited::OnPlayerConnect(id_who);

	xrClientData* xrCData = m_server->ID_to_client(id_who);
	game_PlayerState* ps_who = get_id(id_who);

	if (!xrCData->flags.bReconnect)
	{
		ps_who->clear();
		ps_who->team = 0;
		ps_who->skin = -1;
	};

	ps_who->setFlag(GAME_PLAYER_FLAG_SPECTATOR);

	ps_who->resetFlag(GAME_PLAYER_FLAG_SKIP);

	if (g_dedicated_server && (xrCData == m_server->GetServerClient()))
	{
		ps_who->setFlag(GAME_PLAYER_FLAG_SKIP);
		return;
	}

	if (id_who != server().GetServerClient()->ID)
		map_alife_sended[id_who] = Device.dwTimeGlobal;
}

// player connect #2
void game_sv_freemp::OnPlayerConnectFinished(ClientID id_who)
{
	Msg("*[xrConnectFinished] Client Loading: %u", id_who);

	xrClientData* xrCData = m_server->ID_to_client(id_who);
 
	SpawnPlayer(id_who, "spectator");

	if (xrCData)
	{
		R_ASSERT2(xrCData->ps, "Player state not created yet");
	
		NET_Packet					P;
		GenerateGameMessage(P);
		P.w_u32(GAME_EVENT_PLAYER_CONNECTED);
		P.w_clientID(id_who);

		bool leader = false; u8 leading_team = u8(-1);
		int team = get_account_data(xrCData->ps->getPlayerLogin(), xrCData->ps->m_player_password.c_str(), leader, leading_team);

		const bool ps_is_leader = leader && leading_team != u8(-1);

		if (ps_is_leader)
		{
			xrCData->ps->is_leader = true;
			xrCData->ps->team_leading = leading_team;
		}
		
		if (team > 0)
		{
			xrCData->ps->setFlag(GAME_PLAYER_MP_SAVETEAM);
			xrCData->ps->team = team;
		}
		else
		{
			xrCData->ps->team = 0;
		}

		xrCData->ps->setFlag(GAME_PLAYER_FLAG_SPECTATOR);
		xrCData->ps->setFlag(GAME_PLAYER_FLAG_READY);
		xrCData->ps->setFlag(GAME_PLAYER_MP_ON_CONNECTED);

		if (xrCData->m_admin_rights.m_has_admin_rights)
			xrCData->ps->setFlag(GAME_PLAYER_HAS_ADMIN_RIGHTS);

		xrCData->ps->net_Export(P, TRUE);
  		server().SendBroadcast(BroadcastCID, P, net_flags(true, true));
  
		Msg("*[xrConnectFinished] Sending PlayerState Brodcast all xrClientID(%u) Connected(%u)", xrCData->ID.value(), xrCData->flags.bConnected);

		if (ps_is_leader)
		{
			NET_Packet NP;
			GenerateGameMessage(NP);
			NP.w_u32(GAME_EVENT_SEND_LEADERS_DATA);
			NP.w_u8(leading_team);
			if (leading_team >= std::size(sv_community_cache_members))
			{
				Msg("! Invalid leading_team index [%u], max = %zu", leading_team, std::size(sv_community_cache_members) - 1);
				NP.w_u32(0);
			}
			else
			{
				NP.w_u32(sv_community_cache_members[leading_team].size());
				for (auto& rd : sv_community_cache_members[leading_team]) 
				{
					NP.w_stringZ(rd);
				}
			}
			m_server->SendTo(xrCData->ID, NP);
		}

		xrCData->net_Ready = TRUE;
	};
}

#include "ai_space.h"
#include "alife_time_manager.h"
#include "alife_simulator.h"
#include "alife_graph_registry.h"
#include "level_graph.h"

void game_sv_freemp::OnEvent(NET_Packet& P, u16 type, u32 time, ClientID sender)
{
	if (OnPdaEvent(P, type, time, sender)) return;

 	switch (type)
	{
		case GAME_EVENT_PLACE_OBJECT:
		{
			shared_str section;
			P.r_stringZ(section);

			Msg("Recived Event Place Object: %s", *section);


			Fvector Pos, Angle;
			P.r_vec3(Pos);
			P.r_vec3(Angle);
 
			PlaceObject(*section, Pos, Angle); // Freezing Physic if need !

		}break;


		case GAME_EVENT_WEATHER:
		{
			xrClientData* data = (xrClientData*)server().GetClientByID(sender);
			game_PlayerState* ps = data ? data->ps : nullptr;

			if (!ps)												return;
 			if (ps && !ps->testFlag(GAME_PLAYER_HAS_ADMIN_RIGHTS))	return;

			int TYPE = P.r_u8();
 
			if (TYPE == 0)
			{
				float timefactor;
				P.r_float(timefactor);
				SetGameTimeFactor(timefactor);
			}

			if (TYPE == 1)
			{
				shared_str name;
				P.r_stringZ(name);
 				if (g_pGamePersistent)
				{
					CEnvironment& env = g_pGamePersistent->Environment();
					env.SetWeather(name, true);
				}
			}

			if (TYPE == 2)
			{
				shared_str sel;
				P.r_stringZ(sel);

				float tf;
				P.r_float(tf);

				if (!g_pGamePersistent)					return;

				CEnvironment& env = g_pGamePersistent->Environment();
				u64 gametime = alife().time_manager().game_time() / 1000;
				u64 DAYS = gametime / (24 * 3600);
				CEnvDescriptor* descriptor = 0;
				for (int i = 0; i != env.CurrentWeather->size(); i++)
					if (sel == env.CurrentWeather->at(i)->m_identifier)
						descriptor = env.CurrentWeather->at(i);

				if (descriptor != 0)
				{
					u64 new_time_exec = u64(descriptor->exec_time + 0.5f);
					u64 calculated_time = u64(DAYS * 86400 * 1000) + u64(new_time_exec * 1000);
					alife().time_manager().change_game_time_current(calculated_time);
				}
			}
		}break;

		case GAME_EVENT_SPAWN:
		{
			u8 type = P.r_u8();

			xrClientData* data = (xrClientData*) server().GetClientByID(sender);
			game_PlayerState* ps = data ? data->ps : nullptr;

  			if (ps)
			{
 				Fvector pos;
				if (type == 1)
					pos = P.r_vec3();
				shared_str name;
				P.r_stringZ(name);
				u32 count = P.r_u32();


				if (ps->testFlag(GAME_PLAYER_HAS_ADMIN_RIGHTS))
				{
					u32   GameID_Send = get_id(sender)->GameID;
					// Msg("Player[%s] [GSpawn] %s : %u", ps->getName(), *name, count);

					if (type == 2)
						SpawnItem(name.c_str(), GameID_Send);
					else if (type == 1)
						SpawnItemToPos(name.c_str(), pos, Fvector().set(0,0,0) );
				}
				else
				{
					Msg("!!! Player no has Admin [%s] try spawn [GSpawn] %s : %u", ps->getName(), *name, count);
				}
			}
			else
			{
				Msg("!!! Player no has Admin [%u] try spawn", sender);
			}

		}break;
	
		case GAME_EVENT_CHECK_PROMO:
		{
			ClientID pID;
			P.r_clientID(pID);

			shared_str promo_str;
			P.r_stringZ(promo_str);

			const u16 eid = get_id_2_eid(pID);

			for (const auto& promo : promocodes)
			{
				if (!promo.str.equal(promo_str))
					continue;

				auto it = registered_promo_vec.find(pID);

				bool already_authorized = false;

				if (it != registered_promo_vec.end())
				{
					for (const auto& authorized : it->second)
					{
						if (authorized == promo.id)
						{
							already_authorized = true;
							break;
						}
					}
				}

				if (already_authorized)
					break;

				registered_promo_vec[pID].push_back(promo.id);

				for (const auto& map_spawn : promo.items_to_spawn)
				{
					for (u8 cnt = 0; cnt < map_spawn.second; cnt++)
					{
						//Msg("spawn: [%s][%d]", map_spawn.first.c_str(), map_spawn.second);
						SpawnItem(map_spawn.first.c_str(), eid);
					}
				}
				break;
			}
		}break;
		
		case GAME_EVENT_CRAFT:
		{
			if (get_id(sender))
			{
				u32   GameID_Send = get_id(sender)->GameID;
				u8 status = P.r_u8();

				if (status == 1)
				{
					shared_str sect;
					P.r_stringZ(sect);
					SpawnItem(sect.c_str(), GameID_Send);
				}
				else if (status == 0)
				{
					shared_str first;
					P.r_stringZ(first);

					shared_str second;
					P.r_stringZ(second);
				}

				server().SendTo(sender, P, net_flags(TRUE, TRUE));
			}
		}break;

		case GAME_EVENT_PLAYER_KILL: // (g_kill)
		{
			u16 ID = P.r_u16();
			xrClientData* l_pC = (xrClientData*)get_client(ID);
			if (!l_pC) break;
			KillPlayer(l_pC->ID, l_pC->ps->GameID);
		}
		break;

		case GAME_EVENT_MP_TRADE:
		{
			OnPlayerTrade(P, sender);
		}
		break;

		case GAME_EVENT_TRANSFER_MONEY:
		{
			OnTransferMoney(P, sender);
		}
		break;

		case GAME_EVENT_CHANGE_LEVEL:
		{
			if (change_level(P, sender))
			{
				server().SendBroadcast(BroadcastCID, P, net_flags(TRUE, TRUE));
			}
		}break;

		case GAME_EVENT_PLAYER_NAME_ACCAUNT:
		{
		shared_str nick;  P.r_stringZ(nick);
		u32 team;		  P.r_u32(team);

		xrClientData* data = server().ID_to_client(sender);
		if (data && data->ps)
		{
			data->name = nick.c_str();
			data->ps->setPlayerName(nick.c_str());
			data->owner->set_name_replace(data->name.c_str());

			set_account_nickname
			(
				data->ps->getPlayerLogin(),
				*data->ps->m_player_password,
				nick.c_str(),
				team
			);

			signal_Syncronize();
		}

	}break;

		// GAME SPAWNER, SKIN SELECTOR
		case GAME_EVENT_SPAWNER_SPAWN_ITEM:
		{
			xrClientData* CL = m_server->ID_to_client(sender);
			CActor* pActor = smart_cast<CActor*>(Level().Objects.net_Find(CL->ps->GameID)); R_ASSERT(pActor);

			if (CL && CL->owner)
			{
				shared_str sect;
				P.r_stringZ(sect);

				SpawnItem(sect.c_str(), CL->owner->ID);
			}
			else
				Msg("! Can't spawn item to player: %s", pActor->Name());
		}break;

		case GAME_EVENT_CHANGE_VISUAL_FROM_SKIN_SELECTOR:
		{
			xrClientData* CL = m_server->ID_to_client(sender);
			if (!CL) return;

			CActor* pActor = smart_cast<CActor*>(Level().Objects.net_Find(CL->ps->GameID)); R_ASSERT(pActor);

			string256 visual_name;
			P.r_stringZ(visual_name);

			pActor->u_EventGen(P, GE_CHANGE_VISUAL_SS, pActor->ID());
			P.w_stringZ(visual_name);
			pActor->u_EventSend(P);

			pActor->u_EventGen(P, GE_CHANGE_VISUAL, pActor->ID());
			P.w_stringZ(visual_name);
			pActor->u_EventSend(P);
		}break;

		case GAME_EVENT_SPEEAKING:
		{
			ClientID client;
			P.r_clientID(client);
			
			u8 isActive =P.r_u8();
			game_PlayerState* PS = get_id(client);
			if (PS)
 				PS->is_speaking = isActive;
 			signal_Syncronize();
		}break;

		case GAME_EVENT_LEADER_CHANGE_MEMBER:
		{
			u8 mode = P.r_u8();
			u8 team = P.r_u8();
			shared_str member_name;
			P.r_stringZ(member_name);

			string_path cur_path;
			FS.update_path(cur_path, "$mp_saves$", "leaders_used_logins.ltx");

			if (!FS.exist(cur_path))
			{
				IWriter* W = FS.w_open(cur_path);
				if (W)
				{
					W->w_string("[sect]");
					FS.w_close(W);
				}
			}

			CInifile* leaders_file = xr_new<CInifile>(cur_path, false, true);

			if (mode == u8(CUILeaderPanel::EVENT_VALUE::ADD_MEMBER))
			{
				auto it = std::find(sv_community_cache_members[team].begin(), sv_community_cache_members[team].end(), member_name);

				if (it == sv_community_cache_members[team].end())
					sv_community_cache_members[team].push_back(member_name.c_str());

				leaders_file->w_string("sect", member_name.c_str(), std::to_string(team).c_str());
			}
			else if (mode == u8(CUILeaderPanel::EVENT_VALUE::REMOVE_MEMBER))
			{
				auto it = std::find(sv_community_cache_members[team].begin(), sv_community_cache_members[team].end(), member_name);

				if (it != sv_community_cache_members[team].end())
					sv_community_cache_members[team].erase(it);

				leaders_file->remove_line("sect", member_name.c_str());
			}
			
			xr_delete(leaders_file);
		}break;

	default:
		inherited::OnEvent(P, type, time, sender);
	};
}

u16 game_sv_freemp::getReciverID(ClientID& ID)
{
	xrClientData* data = (xrClientData*)server().GetClientByID(ID);

	u16 ReciverID = -1;
	if (data && data->ps)
		ReciverID = data->ps->GameID;
	return ReciverID;
}

bool game_sv_freemp::OnPdaEvent(NET_Packet& P, u16 type, u32 time, ClientID sender)
{
	switch (type)
	{

		case GAME_EVENT_PDA_SQUAD_SEND_INVITE:
		{
			ClientID client;
			P.r_clientID(client);
			u16 Reciver = getReciverID(client);
 
			u16 id = P.r_u16();
			CSE_Abstract* e_src = get_entity_from_eid(id);
			if (!e_src) break;
			 
			string128 tmp;
			sprintf(tmp, "Send Invite TO: %llu", e_src->owner->ID);
			SvSendChatMessage(tmp);
 
			NET_Packet tmp_packet;
			tmp_packet.w_begin(M_GAMEMESSAGE);
			tmp_packet.w_u32(GAME_EVENT_PDA_SQUAD_SEND_INVITE);
  			tmp_packet.w_u16(Reciver);
 
			server().SendTo(e_src->owner->ID, tmp_packet, net_flags(TRUE, TRUE));
			return true;
		}break;

		case GAME_EVENT_PDA_SQUAD_CANCEL_INVITE:
		{
			// reciver
			ClientID client;
			P.r_clientID(client);
			u16 Reciver = getReciverID(client);

			u16 id = P.r_u16();
			CSE_Abstract* e_src = get_entity_from_eid(id);
			if (!e_src) break;

 			string128 tmp;
			sprintf(tmp, "Send CancelInvite TO: %llu", e_src->owner->ID);
			SvSendChatMessage(tmp);
 

			NET_Packet tmp_packet;
			tmp_packet.w_begin(M_GAMEMESSAGE);
			tmp_packet.w_u32(GAME_EVENT_PDA_SQUAD_CANCEL_INVITE);
 			tmp_packet.w_u16(Reciver);
 
			server().SendTo(e_src->owner->ID, tmp_packet, net_flags(TRUE, TRUE));
			return true;
		}break;
		case GAME_EVENT_PDA_SQUAD_RESPOND_INVITE:
		{
			ClientID client;
			P.r_clientID(client);
			u16 Reciver = getReciverID(client);
			join_player_in_squad(P, Reciver);
			return true;
		}break;
		case GAME_EVENT_PDA_SQUAD_KICK_PLAYER:
		{
			ClientID client;
			P.r_clientID(client);
			u16 Reciver = getReciverID(client);
			delete_player_from_squad(P, Reciver);
			return true;
		}break;
		case GAME_EVENT_PDA_SQUAD_MAKE_LEADER:
		{
			ClientID client;
			P.r_clientID(client);
			u16 Reciver = getReciverID(client);
			make_player_squad_leader(P, Reciver);
			return true;
		}break;

		case GAME_EVENT_UI_PDA_CHAT_SERVER:
		{
			RecivePdaChatMSG(P, sender);
			return true;
		}break;
	}


	return false;
}