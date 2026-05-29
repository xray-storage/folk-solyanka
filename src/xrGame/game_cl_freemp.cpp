#include "stdafx.h"
#include "game_cl_freemp.h"
#include "clsid_game.h"
#include "xr_level_controller.h"
#include "UIGameFMP.h"
#include "actor_mp_client.h"

#include "VoiceChat.h"
#include "ui/UIMainIngameWnd.h"

#include "ui/UIPdaWnd.h"
#include "UIPda_Chat.h"	  
	
//NEWS
#include "game_news.h"
#include "ui/UIMessagesWindow.h"
#include "ui/UITalkWnd.h"


// game_tasks
#include "GameTask.h"
#include "GametaskManager.h"
#include "script_engine.h"

u32 old_task_save_update = 0;
extern bool caps_lock = false;

#include "PlacingManager.h"

game_cl_freemp::game_cl_freemp()
{
	l_events = xr_new<level_events>();

	LPCSTR sec_name = "freemp_team_indicator";
	Indicator_render1 = pSettings->r_float(sec_name, "indicator_1");
	Indicator_render2 = pSettings->r_float(sec_name, "indicator_2");

	IndicatorPosition.x = pSettings->r_float(sec_name, "indicator_x");
	IndicatorPosition.y = pSettings->r_float(sec_name, "indicator_y");
	IndicatorPosition.z = pSettings->r_float(sec_name, "indicator_z");

	IndicatorPositionText.y = pSettings->r_float(sec_name, "indicator_y_text");


	LPCSTR		ShaderType = pSettings->r_string(sec_name, "indicator_shader");
	LPCSTR		ShaderTexture = pSettings->r_string(sec_name, "indicator_texture");
	IndicatorShaderFreemp->create(ShaderType, ShaderTexture);

	LPCSTR		ShaderTypeLeader = pSettings->r_string(sec_name, "leader_shader");
	LPCSTR		ShaderTextureLeader = pSettings->r_string(sec_name, "leader_texture");
	IndicatorShaderFreempLeader->create(ShaderTypeLeader, ShaderTextureLeader);

	if (!g_dedicated_server)
		m_pVoiceChat = xr_new<CVoiceChat>();
	else
		m_pVoiceChat = NULL;

	load_game_tasks = false;

	alife_objects_synchronized = false;

	m_SquadLeaderShader->create("hud\\default", "ui\\ui_squad_leader");
	m_SquadMemberShader->create("hud\\default", "ui\\ui_squad_member");

	local_squad = xr_new<MP_SquadCL>();
	local_squad->need_update = false;

 	place_manager = xr_new<CPlacingManager>();
}

game_cl_freemp::~game_cl_freemp() 
{
	xr_delete(l_events);
	xr_delete(m_pVoiceChat);
	alife_objects_synchronized = false;		 
 	
	for (auto obj : alife_objects)
	{
 		alife_objects[obj.first] = 0;
	}
}

CUIGameCustom* game_cl_freemp::createGameUI()
{
	if (g_dedicated_server)
		return NULL;

	CLASS_ID clsid = CLSID_GAME_UI_FREEMP;
	m_game_ui = smart_cast<CUIGameFMP*> (NEW_INSTANCE(clsid));
	R_ASSERT(m_game_ui);
	m_game_ui->Load();
	m_game_ui->SetClGame(this);
	return					m_game_ui;
}

void game_cl_freemp::SetGameUI(CUIGameCustom* uigame)
{
	inherited::SetGameUI(uigame);
	m_game_ui = smart_cast<CUIGameFMP*>(uigame);
	R_ASSERT(m_game_ui);
	
	if (m_pVoiceChat)
	{
		m_game_ui->UIMainIngameWnd->SetVoiceDistance(m_pVoiceChat->GetDistance());
	}
}
  
// Ускорил до макс
float game_cl_freemp::shedule_Scale()
{
	return 0.01f;
} 

void game_cl_freemp::shedule_Update(u32 dt)
{
	game_cl_GameState::shedule_Update(dt);

	if (!local_player) return;

	// Update Войса
	shedule_voice();
	// синхронизация имени и денег игроков для InventoryOwner
	shedule_InventoryOwner();
	// Shedule Save QUESTS
	shedule_Quests();

	if (Device.dwFrame % 200 == 0)
		FillMyTeamMapLocation();
}

void game_cl_freemp::shedule_voice()
{
	if (!g_dedicated_server && m_pVoiceChat)
	{
		const bool started = m_pVoiceChat->IsStarted();
		const bool is_dead = !local_player || local_player->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD);
		const bool has_shown_dialogs = CurrentGameUI()->HasShownDialogs();
		if (started && (is_dead || has_shown_dialogs))
		{
			m_pVoiceChat->Stop();
			CurrentGameUI()->UIMainIngameWnd->SetActiveVoiceIcon(false);
		}
		m_pVoiceChat->Update();
	}
}

void game_cl_freemp::shedule_InventoryOwner()
{
	for (auto& cl : players)
	{
		game_PlayerState* ps = cl.second;
		if (!ps || ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD)) continue;

		CActor* pActor = smart_cast<CActor*>(Level().Objects.net_Find(ps->GameID));
		if (!pActor || !pActor->g_Alive()) continue;

		pActor->SetName(ps->getName());
		pActor->cName_set(ps->getName());

		if (ps->team != pActor->Community())
		{
			CHARACTER_COMMUNITY	community;
			community.set(ps->team);
			pActor->SetCommunity(community.index());
			pActor->ChangeTeam(community.team(), 0, 0);
		}

		// if (local_player->GameID == ps->GameID)
		if (pActor->get_money() != ps->money_for_round) 
		{
			pActor->set_money((u32)ps->money_for_round, false);
		}

		if (ps->rank != pActor->Rank())
		{
			pActor->SetRankClient(ps->rank);
		}
	}
}

void game_cl_freemp::shedule_Quests()
{	   
	if (old_task_save_update < Device.dwTimeGlobal)
		return;

	old_task_save_update = Device.dwTimeGlobal + 1000;
   
	json_ex.reset();

	for (auto task : Level().GameTaskManager().GetGameTasks())
		this->save_task(task.game_task);  

	json_ex.save("tasks.save", "$mp_client_player$");

}
 
bool game_cl_freemp::OnKeyboardPress(int key)
{
	switch (key)
	{
		case kVOICE_CHAT:
		{
			if (local_player && !local_player->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD))
			{
				if (!m_pVoiceChat->IsStarted())
				{
					m_pVoiceChat->Start();
					CurrentGameUI()->UIMainIngameWnd->SetActiveVoiceIcon(true);
				}
			}
			return true;
		}break;
 
		case kJUMP:
		{
			bool b_need_to_send_ready = false;

			CObject* curr = Level().CurrentControlEntity();
			if (!curr) return(false);

			bool is_actor = !!smart_cast<CActor*>(curr);
			bool is_spectator = !!smart_cast<CSpectator*>(curr);

			game_PlayerState* ps = local_player;
				
			if (is_spectator || (is_actor && ps && ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD)))
			{
				b_need_to_send_ready = true;
			}

			if (b_need_to_send_ready)
			{
				CGameObject* GO = smart_cast<CGameObject*>(curr);
				NET_Packet			P;
				GO->u_EventGen(P, GE_GAME_EVENT, GO->ID());
				P.w_u16(GAME_EVENT_PLAYER_READY);
				GO->u_EventSend(P);
				return				true;
			}
			else
			{
				return false;
			}
		}break;

		default:
			break;
	}

	return inherited::OnKeyboardPress(key);

}
  
bool game_cl_freemp::OnKeyboardRelease(int key)
{
	switch (key)
	{
		case kVOICE_CHAT:
		{
			m_pVoiceChat->Stop();
			CurrentGameUI()->UIMainIngameWnd->SetActiveVoiceIcon(false);
			return true;
		}break;

		default:
			break;
	}

	return inherited::OnKeyboardRelease(key);
}

// Новые вызова для действий (Выше приоритет над UI)
bool game_cl_freemp::OnKeybordActionKey(int key, bool Released)
{
 	return place_manager->OnControlsAction(key, Released);
}

bool game_cl_freemp::OnMouseMoved(int dx, int dy)
{
	return place_manager->OnMouseMoved(dx, dy);
}
 
// game_cl_freemp

LPCSTR game_cl_freemp::GetGameScore(string32&	score_dest)
{
	s32 frags = local_player ? local_player->frags() : 0;
	xr_sprintf(score_dest, "[%d]", frags);
	return score_dest;
}
 
void game_cl_freemp::OnConnected()
{
	inherited::OnConnected();
	
	if (m_game_ui)
	{
		R_ASSERT(!g_dedicated_server);
		m_game_ui = smart_cast<CUIGameFMP*>	(CurrentGameUI());
		m_game_ui->SetClGame(this);
	}
	 
	SafeFunctor<void>	funct;
	R_ASSERT(ai().script_engine().functor("mp_game_cl.on_connected", funct));
	funct();

	if (m_game_ui)
		Game().OnScreenResolutionChanged();
}
 
void game_cl_freemp::OnRender()
{
	// Обновление установки для обьекта !
	place_manager->UpdatePlaceble();
 
	inherited::OnRender();
 
	if (m_pVoiceChat)
		m_pVoiceChat->OnRender();
 
	if (caps_lock && local_player->testFlag(GAME_PLAYER_HAS_ADMIN_RIGHTS))
	{
		for (auto pl : players)
		{
			game_PlayerState* ps = GetPlayerByGameID(pl.second->GameID);

			if (!ps)
				continue;

 			if (ps == local_player) continue;

			CActor* pActor = smart_cast<CActor*>(Level().Objects.net_Find(ps->GameID));
			if (!pActor) continue;
			if (!pActor->cast_actor_mp()) continue;

			float pos = 0.0f;
			Fvector posPOINT = IndicatorPositionText;
			posPOINT.y -= 0.5f;

			string256 str = { 0 };
			xr_strcpy(str, pActor->Name());
			xr_strcat(str, "(");
			xr_strcat(str, ps->getPlayerLogin());
			xr_strcat(str, ")");

			pActor->RenderText(str, posPOINT, &pos, color_rgba(255, 255, 0, 255));
		}

	}
 
 	if (local_squad)
	{
 		for (u32 o_it = 0; o_it < local_squad->players.size(); o_it++)
		{
			game_PlayerState* player	= local_squad->players[o_it];
			game_PlayerState* leader_ps = players[local_squad->squad_leader_cid];
		
			if (!player || !leader_ps || local_player == player)	continue;
 
			u16 GameID		= player->GameID;
			u16 SquadID		= player->MPSquadID;
			if (SquadID != local_player->MPSquadID)  				continue;
 
 			CActor* pActor = smart_cast<CActor*> (Level().Objects.net_Find(GameID));
  			if (!pActor || pActor && !pActor->g_Alive())			continue;
   
 			if (leader_ps->GameID == player->GameID)
				pActor->RenderSquadIndicator(
					player->getName(), color_argb(225, 255, 241, 150),
					Fvector().set(0.0f, 0.35f, 0.0f), 32.0f, 32.0f, 
					m_SquadLeaderShader);
			else
				pActor->RenderSquadIndicator(
					player->getName(), color_argb(225, 255, 241, 150), 
					Fvector().set(0.0f, 0.35f, 0.0f), 32.0f, 32.0f,
					m_SquadMemberShader);
		}
	} 


	if (GRAPS_VERTEX.size())
	{
		int INDEX = 0;
		for (auto& PS : GRAPS_VERTEX)
		{
			INDEX++;

			string128 tmp;
			sprintf(tmp, "GRAPH_%u", INDEX);
			Device.Statistic->AddToListRendering(PS, color_argb(255, 128, 0, 0), tmp);
		}
	}
}

void game_cl_freemp::OnScreenResolutionChanged()
{
	if (m_game_ui && m_pVoiceChat)
	{
		m_game_ui->UIMainIngameWnd->SetVoiceDistance(m_pVoiceChat->GetDistance());
	}
}

void game_cl_freemp::CreateParticle(LPCSTR name, Fvector3 pos)
{
	pobjec = Particles::Details::Create(name);
	pobjec->play_at_pos(pos);
}
 
void game_cl_freemp::OnVoiceMessage(NET_Packet* P)
{
	m_pVoiceChat->ReceiveMessage(P);
}
 
