#include "stdafx.h"
#include "entity.h"
#include "xrserver_objects.h"
#include "level.h"
#include "xrmessages.h"
#include "game_cl_base.h"
#include "net_queue.h" 

#include "xrServer.h"
#include "Actor.h"
#include "Artefact.h"

#include "ai_space.h"
#include "saved_game_wrapper.h"
#include "level_graph.h"
#include "../xrphysics/iphworld.h"

#include "game_cl_freemp.h"

extern LPCSTR map_ver_string;
LPSTR remove_version_option(LPCSTR opt_str, LPSTR new_opt_str, u32 new_opt_str_size)
{
	LPCSTR temp_substr = strstr(opt_str, map_ver_string);
	if (!temp_substr)
	{
		xr_strcpy(new_opt_str, new_opt_str_size, opt_str);
		return new_opt_str;
	}
	strncpy_s(new_opt_str, new_opt_str_size, opt_str, static_cast<size_t>(temp_substr - opt_str - 1));
	temp_substr = strchr(temp_substr, '/');
	if (!temp_substr)
		return new_opt_str;

	xr_strcat(new_opt_str, new_opt_str_size, temp_substr);
	return new_opt_str;
}
 
void CLevel::ClientReceive()
{
	auto UpdatePHSteps = [&](NET_Packet* P)
	{
		if (OnClient()) UpdateDeltaUpd(timeServer());
		IClientStatistic pStat = Level().GetStatistic();
		u32 dTime = 0;

		if ((Level().timeServer() + pStat.getPing()) < P->timeReceive)
		{
			dTime = pStat.getPing();
		}
		else
			dTime = Level().timeServer() - P->timeReceive + pStat.getPing();

		u32 NumSteps = physics_world()->CalcNumSteps(dTime);
		SetNumCrSteps(NumSteps);
	};

	// Steam Socket Messages Garbager
 	StartProcessQueue();

	for (NET_Packet* P = net_msg_Retreive(); P; P=net_msg_Retreive())
	{
		//-----------------------------------------------------
		u16			m_type;
		u16			ID;
		P->r_begin	(m_type);
		switch (m_type)
		{
			case M_MESSAGE_TEXT:
			{
				shared_str text;
				P->r_stringZ(text);
				Msg("~~~ [SV] Recived Message: %s", text.c_str());
			}break;

			case M_SPAWN:			
				{
					if (!bReady)  
					{
						Msg ("! Unconventional M_SPAWN received : map_data[%s] | bReady[%s] | deny_m_spawn[%s]",
							(map_data.m_map_sync_received) ? "true" : "false",
							(bReady) ? "true" : "false",
							deny_m_spawn ? "true" : "false");
						break;
					}

					game_events->insert		(*P);
					if (g_bDebugEvents)	
						ProcessGameEvents();
 				}
				break;
			case M_EVENT:
				//Msg("Client received M_EVENT message...");
				game_events->insert		(*P);
				if (g_bDebugEvents)		ProcessGameEvents();
				break;
			case M_EVENT_PACK:
				{
					NET_Packet	tmpP;
					while (!P->r_eof())
					{
						u8 size = P->r_u8();
  						tmpP._read_other(*P, size);   // copy new
 						tmpP.timeReceive = P->timeReceive;

						game_events->insert		(tmpP);
						if (g_bDebugEvents)		ProcessGameEvents();
					};			
				}break;
			case M_UPDATE:
				{
					game->net_import_update	(*P);
				}break;
			
			case M_UPDATE_OBJECTS:
			case M_COMPRESSED_UPDATE_OBJECTS:
			{
 				ProcessCompressedUpdate(*P, m_type);
				UpdatePHSteps(P);
			}break;

			// SERVER UPDATE ACTOR SLOT (and Actor)
			case M_CL_UPDATE_ACTIVE_SLOT:
			{
				u16 ActorID;
				P->r_u16(ActorID);
				CActor* actor = smart_cast<CActor*> (Level().Objects.net_Find(ActorID));
 				if (actor)
					actor->SyncActiveSlot(*P);
			}break;

			case M_CL_UPDATE:
				{
 					if (OnClient()) break;
					P->r_u16		(ID);
					u32 Ping = P->r_u32();
					CGameObject*	O	= smart_cast<CGameObject*>(Objects.net_Find		(ID));
					if (0 == O)		break;
					O->net_Import(*P);
		 
					UpdatePHSteps(P);

				}break;
			case M_MOVE_PLAYERS:
				{
					/*if (!game_configured)
					{
						Msg("! WARNING: ignoring game event [%d] - game not configured...", m_type);
						break;
					}*/
					game_events->insert		(*P);
					if (g_bDebugEvents)		ProcessGameEvents();
				}break;
			// [08.11.07] Alexander Maniluk: added new message handler for moving artefacts.
			case M_MOVE_ARTEFACTS:
				{
					/*if (!game_configured)
					{
						Msg("! WARNING: ignoring game event [%d] - game not configured...", m_type);
						break;
					}*/
					u8 Count = P->r_u8();
					for (u8 i=0; i<Count; ++i)
					{
						u16 ID = P->r_u16();					
						Fvector NewPos;
						P->r_vec3(NewPos);
						CArtefact * OArtefact = smart_cast<CArtefact*>(Objects.net_Find(ID));
						if (!OArtefact)		break;
						OArtefact->MoveTo(NewPos);
						//destroy_physics_shell(OArtefact->PPhysicsShell());
					};

				}break;
			//------------------------------------------------
			case M_CL_INPUT:
				{
 					P->r_u16		(ID);
					CObject*	O	= Objects.net_Find		(ID);
					if (0 == O)		break;
					O->net_ImportInput(*P);
				}break;
			//---------------------------------------------------
			case M_SV_CONFIG_NEW_CLIENT:
				InitializeClientGame	(*P);
				break;
			case M_SV_CONFIG_GAME:
				game->net_import_state(*P);
				break;
			case M_SV_CONFIG_FINISHED:
				{
					game_configured			= TRUE;
		#ifdef DEBUG
					Msg("- Game configuring : Finished ");
		#endif // #ifdef DEBUG
				}break;
			case M_MIGRATE_DEACTIVATE:	// TO:   Changing server, just deactivate
				{
					NODEFAULT;
				}
				break;
			case M_MIGRATE_ACTIVATE:	// TO:   Changing server, full state
				{
					NODEFAULT;
				}
				break;
			case M_CHAT:
				{
					/*if (!game_configured)
					{
						Msg("! WARNING: ignoring game event [%d] - game not configured...", m_type);
						break;
					}*/
					char	buffer[256];
					P->r_stringZ(buffer);
					Msg		("- %s",buffer);
				}
				break;
			case M_GAMEMESSAGE:
				{
					/*if (!game_configured)
					{
						Msg("! WARNING: ignoring game event [%d] - game not configured...", m_type);
						break;
					}*/
					if (!game) break;
					game_events->insert		(*P);
					if (g_bDebugEvents)		ProcessGameEvents();
				}break;
			case M_RELOAD_GAME:
			case M_LOAD_GAME:
			case M_CHANGE_LEVEL:
				{
					Msg("--- Changing level message received...");
				
					if(m_type==M_LOAD_GAME)
					{
						string256						saved_name;
						P->r_stringZ_s					(saved_name,sizeof(saved_name));
					
					 
						if(xr_strlen(saved_name) && ai().get_alife())
						{
							CSavedGameWrapper			wrapper(saved_name);
							if (wrapper.level_id() == ai().level_graph().level_id()) 
							{
								Engine.Event.Defer	("Game:QuickLoad", size_t(xr_strdup(saved_name)), 0); 
								break;
							}
						
						} 					
					}
 					if (OnClient())
						MakeReconnect();
				 
				}break;
			case M_SAVE_GAME:
				{
					ClientSave			();
				}break;
	 
			case M_AUTH_CHALLENGE:
				{
					ClientSendProfileData		();
					OnBuildVersionChallenge		();
				}break;

			case M_CLIENT_CONNECT_RESULT:
				{
					OnConnectResult(P);
				}break;

			case M_CHAT_MESSAGE:
				{
					if (!game) break;
					Game().OnChatMessage(P);
				}break;
			case M_CLIENT_WARN:
				{
					if (!game) break;
					Game().OnWarnMessage(P);
				}break;
			case M_REMOTE_CONTROL_AUTH:
			case M_REMOTE_CONTROL_CMD:
				{
					Game().OnRadminMessage(m_type, P);
				}break;
			case M_SV_MAP_NAME:
				{
					map_data.ReceiveServerMapSync(*P);
				}break;
			
			case M_CHANGE_LEVEL_GAME:
				{
					Msg("- M_CHANGE_LEVEL_GAME Received");

					if (OnClient())
					{
						MakeReconnect();
					}
					else
					{
						const char* m_SO = m_caServerOptions.c_str();
 
						m_SO = strchr(m_SO, '/'); if (m_SO) m_SO++;
						m_SO = strchr(m_SO, '/'); 

						shared_str LevelName;
						shared_str LevelVersion;
						shared_str GameType;

						P->r_stringZ(LevelName);
						P->r_stringZ(LevelVersion);
						P->r_stringZ(GameType);
   
						string4096 NewServerOptions = "";
						xr_sprintf(NewServerOptions, "%s/%s/%s%s",
							LevelName.c_str(),
							GameType.c_str(),
							map_ver_string,
							LevelVersion.c_str()
						);

						if (m_SO)
						{
							string4096 additional_options;
							xr_strcat(NewServerOptions, sizeof(NewServerOptions),
								remove_version_option(m_SO, additional_options, sizeof(additional_options))
							);
						}
						m_caServerOptions = NewServerOptions;
						MakeReconnect();
					};
				}break;
			case M_CHANGE_SELF_NAME:
				{
					net_OnChangeSelfName(P);
				}break;
					
			case M_SCRIPT_EVENT:
				{
					if (OnClient())
					{
						script_client_events.emplace_back()._copy(*P);;
 					}
				}break;

			case M_VOICE_MESSAGE:
			{
				if (!game) break;
				Game().OnVoiceMessage(P);
			}break;
 
			case M_IMGUI_EVENT:
			{
				extern void ImGUIReciveMessages(NET_Packet& P);
				ImGUIReciveMessages(*P);
			};
 		}

		net_msg_Release();
	}	
	EndProcessQueue();

	if (g_bDebugEvents) ProcessGameSpawns();
}

void				CLevel::OnMessage				(void* data, u32 size)
{	
	NET_CLIENT_CLASS::OnMessage(data, size);
};

NET_Packet* CLevel::GetLastClientScriptEvent()
{
	R_ASSERT2(script_client_events.size() > 0, "empty script client events");
	return &(script_client_events.back());
}

void CLevel::PopLastClientScriptEvent()
{
	script_client_events.pop_back();
}

u32 CLevel::GetSizeClientScriptEvent()
{
	return script_client_events.size();
}
