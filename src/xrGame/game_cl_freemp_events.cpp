#include "StdAfx.h"
#include "game_cl_freemp.h"

#include "UIGameFMP.h"
#include "game_news.h"
#include "ui/UIPdaWnd.h"
#include "UIPda_Chat.h"
#include "ui/UIMainIngameWnd.h"
#include "ui/UITalkWnd.h"
#include "ui/UIMessagesWindow.h"
 
char* GameEvents[] =
{
	"GAME_EVENT_PLAYER_READY",
	"GAME_EVENT_PLAYER_KILL",			
	"GAME_EVENT_PLAYER_BUY_FINISHED",	
	"GAME_EVENT_PLAYER_BUYMENU_OPEN",
	"GAME_EVENT_PLAYER_BUYMENU_CLOSE",
	"GAME_EVENT_PLAYER_BUY_SPAWN",
	"GAME_EVENT_PLAYER_GAME_MENU",
	"GAME_EVENT_PLAYER_GAME_MENU_RESPOND",
	"GAME_EVENT_PLAYER_CONNECTED",
	"GAME_EVENT_PLAYER_DISCONNECTED",
	"GAME_EVENT_PLAYER_ENTERED_GAME",
	"GAME_EVENT_PLAYER_KILLED",
	"GAME_EVENT_PLAYER_HITTED",
	"GAME_EVENT_PLAYER_JOIN_TEAM",
	"GAME_EVENT_ROUND_STARTED",
	"GAME_EVENT_ROUND_END",
	"GAME_EVENT_ARTEFACT_SPAWNED",
	"GAME_EVENT_ARTEFACT_DESTROYED",
	"GAME_EVENT_ARTEFACT_TAKEN",
	"GAME_EVENT_ARTEFACT_DROPPED",
	"GAME_EVENT_ARTEFACT_ONBASE",
	"GAME_EVENT_PLAYER_ENTER_TEAM_BASE",
	"GAME_EVENT_PLAYER_LEAVE_TEAM_BASE",
	"GAME_EVENT_BUY_MENU_CLOSED",
	"GAME_EVENT_TEAM_MENU_CLOSED",
	"GAME_EVENT_SKIN_MENU_CLOSED",
	"GAME_EVENT_CREATE_CLIENT",
	"GAME_EVENT_ON_HIT",
	"GAME_EVENT_ON_TOUCH",
	"GAME_EVENT_VOTE_START",
	"GAME_EVENT_VOTE_YES",
	"GAME_EVENT_VOTE_NO",
	"GAME_EVENT_VOTE_STOP",
	"GAME_EVENT_VOTE_END",
	"GAME_EVENT_GET_ACTIVE_VOTE",
	"GAME_EVENT_PLAYER_AUTH",
	"GAME_EVENT_PLAYER_NAME",
	"GAME_EVENT_SPEECH_MESSAGE",
	"GAME_EVENT_PLAYERS_MONEY_CHANGED",
	"GAME_EVENT_SERVER_STRING_MESSAGE",
	"GAME_EVENT_SERVER_DIALOG_MESSAGE",
	"GAME_EVENT_PLAYER_STARTED",
	"GAME_EVENT_RECEIVE_SERVER_LOGO",
	"GAME_EVENT_CREATE_PLAYER_STATE",
	"GAME_EVENT_MP_TRADE",
	"GAME_EVENT_TRANSFER_MONEY",
	"GAME_EVENT_PLAYER_NAME_ACCAUNT",
	"GAME_EVENT_UI_PDA",
	"GAME_EVENT_PDA_CHAT",
	"GAME_EVENT_SPAWNER_SPAWN_ITEM",
	"GAME_EVENT_CHANGE_VISUAL_FROM_SKIN_SELECTOR",
	"GAME_EVENT_SPEEAKING",
	"GAME_EVENT_ADMIN_RIGHTS",
	"GAME_EVENT_WEATHER",
	"GAME_EVENT_SPAWN",
	"GAME_EVENT_CRAFT",
	"GAME_EVENT_OBJECTS_SPAWN",
	"GAME_EVENT_OBJECTS_UPDATE",
	"GAME_EVENT_CHANGE_LEVEL",
	"GAME_EVENT_INVENTORY_OWNER_RANK",
	"GAME_EVENT_CHECK_PROMO",
	"GAME_EVENT_LEADER_CHANGE_MEMBER",
	"GAME_EVENT_SEND_LEADERS_DATA",
	"GAME_EVENT_PDA_SQUAD_SEND_INVITE",
	"GAME_EVENT_PDA_SQUAD_CANCEL_INVITE",
	"GAME_EVENT_PDA_SQUAD_RESPOND_INVITE",
	"GAME_EVENT_PDA_SQUAD_KICK_PLAYER",
	"GAME_EVENT_PDA_SQUAD_MAKE_LEADER",
	"GAME_EVENT_UI_PDA_CHAT_SERVER",
	"GAME_EVENT_NEWS_MESSAGE",
	"GAME_EVENT_PDA_SQUADS_CONTROLL",
	"GAME_EVENT_PLACE_OBJECT",
	"GAME_EVENT_PLACE_SAVE"
};


void game_cl_freemp::TranslateGameMessage(u32 msg, NET_Packet& P)
{
	if (OnEventPda(P, msg))	return;

	switch (msg)
	{
		case (GAME_EVENT_PDA_CHAT):
		{
			m_game_ui->PdaMenu().pUIChatWnd->RecivePacket(P);
		}break;

		case (GAME_EVENT_OBJECTS_SPAWN):
		{
			ReadSpawnAlife(&P);
		}break;

		case (GAME_EVENT_OBJECTS_UPDATE):
		{
			ReadUpdateAlife(&P);
		}break;

		case (GAME_EVENT_NEWS_MESSAGE):
		{
			shared_str name, text, icon;
			P.r_stringZ(name);
			P.r_stringZ(text);
			P.r_stringZ(icon);
			
			GAME_NEWS_DATA data;
			data.m_type = data.eNews;
			data.news_caption = name;
			data.news_text = text;
			data.texture_name = icon;
			data.receive_time = Level().GetGameTime();

			if (CurrentGameUI())
			{
				bool talk = CurrentGameUI()->TalkMenu && CurrentGameUI()->TalkMenu->IsShown();

				if (CurrentGameUI()->UIMainIngameWnd && !talk)
					CurrentGameUI()->m_pMessagesWnd->AddIconedPdaMessage(&data);
				else
					if (talk)
						CurrentGameUI()->TalkMenu->AddIconedMessage(name.c_str(), text.c_str(), icon.c_str(), "iconed_answer_item");
			}

		}break;

		case GAME_EVENT_INVENTORY_OWNER_RANK:
		{
			u32 id, rank;
			P.r_u32(id);
			P.r_u32(rank);

			CObject* o = Level().Objects.net_Find(id);
			CInventoryOwner* owner = smart_cast<CInventoryOwner*>(o);
			if (owner)
				owner->SetRankClient(rank);
		}break;


		case GAME_EVENT_PDA_SQUADS_CONTROLL:
		{
			squads.Syncronize_client(P);
		}break;
 
		default:
		inherited::TranslateGameMessage(msg, P);
		break;
	}

}

