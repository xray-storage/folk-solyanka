#include "stdafx.h"
#include "game_cl_freemp.h"
 
#include "ui/UIMainIngameWnd.h"

#include "Actor.h"
#include "Level.h"
#include "game_news.h"
#include "map_manager.h"
#include "UIGameFMP.h"


void game_cl_freemp::GiveNews(LPCSTR caption, LPCSTR text, LPCSTR texture_name, int delay, int show_time, int type = 0)
{
	if (!Actor()) return;

	GAME_NEWS_DATA				news_data;
	news_data.m_type = (GAME_NEWS_DATA::eNewsType)type;
	news_data.news_caption = caption;
	news_data.news_text = text;
	if (show_time != 0)
		news_data.show_time = show_time;

	VERIFY(xr_strlen(texture_name) > 0);

	news_data.texture_name = texture_name;

	if (delay == 0)
	{
		Actor()->AddGameNews(news_data);
		m_sndPDAmsg.play(NULL, sm_2D);
	}
	else
	{
		Actor()->AddGameNews_deffered(news_data, delay);
		m_sndPDAmsg.play(NULL, sm_2D, (float)delay);
	}
}

void game_cl_freemp::GiveNews(LPCSTR caption, LPCSTR text, LPCSTR texture_name, int delay, int show_time, int type, bool noSound)
{
	if (!Actor()) return;
 
	GAME_NEWS_DATA				news_data;
	news_data.m_type = (GAME_NEWS_DATA::eNewsType)type;
	news_data.news_caption = caption;
	news_data.news_text = text;
	if (show_time != 0)
		news_data.show_time = show_time;

	VERIFY(xr_strlen(texture_name) > 0);

	news_data.texture_name = texture_name;


	if (delay == 0)
	{
		Actor()->AddGameNews(news_data);
		if (!noSound)
			m_sndPDAmsg.play(NULL, sm_2D);
	}
	else
	{
		Actor()->AddGameNews_deffered(news_data, delay);
		if (!noSound)
			m_sndPDAmsg.play(NULL, sm_2D, (float)delay);
	}
}

#define SQUAD_MEMBER_LOCATION	"friend_location"
#define SQUAD_LEADER_LOCATION	"alife_presentation_squad_friend"

bool game_cl_freemp::OnEventPda(NET_Packet& P, u16 eType)
{
	bool read_event = false;

	switch (eType)
	{
		case GAME_EVENT_PDA_SQUAD_RESPOND_INVITE:
		{
			read_event = true;

 			u8 capacity;
			u16 id;
			P.r_clientID(local_squad->squad_leader_cid); //squad leader id
			P.r_u16(local_squad->id); //squad id
			P.r_u16(local_squad->current_map_point); //current map point
			P.r_stringZ(local_squad->current_quest); //current quest
			P.r_u8(capacity);
			shared_str message;
			P.r_stringZ(message);

			// if (xr_strlen(message))
			// 	GiveNews("Отряд", message.c_str(), *shared_str( "ui_inGame2_PD_Lider"), 0, 4000, 0, false);

			if (local_squad->players.size())
				local_squad->players.clear(); //clear all playerstates because we refill this list

			for (u32 o_it = 0; o_it < capacity; o_it++)
				local_squad->players.push_back(GetPlayerByGameID(P.r_u16())); //r_u16 GameID игрока

			m_game_ui->UpdateHudSquad();
			local_squad->need_update = true;
		}break;

		case GAME_EVENT_PDA_SQUAD_KICK_PLAYER:
		{
			read_event = true;

			local_squad->id = 0;
			local_squad->squad_leader_cid = 0;
			local_squad->current_map_point = 0;
			local_squad->current_quest = 0;

			for (u32 o_it = 0; o_it < local_squad->players.size(); o_it++)
			{
				if (Level().MapManager().HasMapLocation(SQUAD_MEMBER_LOCATION, local_squad->players[o_it]->GameID))
					Level().MapManager().RemoveMapLocation(SQUAD_MEMBER_LOCATION, local_squad->players[o_it]->GameID);
				else if (Level().MapManager().HasMapLocation(SQUAD_LEADER_LOCATION, local_squad->players[o_it]->GameID))
					Level().MapManager().RemoveMapLocation(SQUAD_LEADER_LOCATION, local_squad->players[o_it]->GameID);
			}

			if (local_squad->players.size())
				local_squad->players.clear();

			local_squad->need_update = true;
			shared_str message;
			P.r_stringZ(message);

			// if (xr_strlen(message))
			// 	GiveNews("SQUAD", *message, *shared_str("ui_inGame2_PD_Lider"), 0, 4000, 0, false);

			m_game_ui->UpdateHudSquad();
		}
		break;

		case GAME_EVENT_PDA_SQUAD_MAKE_LEADER:
		{
			read_event = true;

			shared_str message;
			P.r_stringZ(message);

			// if (xr_strlen(message))
			// 	GiveNews("Отряд", *message, *shared_str("ui_inGame2_PD_Lider"), 0, 4000, 0, false);
		}
		break;

		case GAME_EVENT_PDA_SQUAD_SEND_INVITE:
		{
			OnSquadInvniteReceived(P);
			read_event = true;
		}break;

		case GAME_EVENT_PDA_SQUAD_CANCEL_INVITE:
		{
			OnSquadCancelReceived(P);
			read_event = true;
		}break;
	}

	return read_event;
}

game_cl_freemp::MP_SquadInvite* game_cl_freemp::FindInviteByInviterID(u16 ID)
{
	xr_vector<MP_SquadInvite*>::const_iterator it = mp_squad_invites.begin();
	xr_vector<MP_SquadInvite*>::const_iterator it_e = mp_squad_invites.end();

	for (; it != it_e; ++it)
	{
		if ((*it)->InviterID == ID)
			return (*it);
	}
	return 0;
}

void game_cl_freemp::RemoveInviteByInviterID(u16 ID)
{
	xr_vector<MP_SquadInvite*>::const_iterator it = mp_squad_invites.begin();
	xr_vector<MP_SquadInvite*>::const_iterator it_e = mp_squad_invites.end();
	for (auto Inveiter : mp_squad_invites)
	{
		if ((*it)->InviterID == ID)
			mp_squad_invites.erase(it);
	}

	return;
}


#include "string_table.h"
#define MAX_INVITE_SIZE 30
void game_cl_freemp::OnSquadInvniteReceived(NET_Packet& P)
{
	u16 SenderGameID = P.r_u16();
	game_PlayerState* ps = Game().GetPlayerByGameID(SenderGameID);
	if (!ps) return;

	u32 size = mp_squad_invites.size();
	if (size >= MAX_INVITE_SIZE)		return;
 
	string128 InviteMessage;
	LPCSTR PlayerName;
	PlayerName = ps->getName();

	xr_sprintf(InviteMessage, "%s %s", PlayerName, CStringTable().translate("mp_squad_invite").c_str()); //приглашает Вас в отряд
	GiveNews(CStringTable().translate("mp_squad_title").c_str(), InviteMessage, "ui_inGame2_PD_Lider", 0, 4000, 0, false);

	MP_SquadInvite* invite = xr_new<MP_SquadInvite>();
	invite->InviteMessage = InviteMessage;
	invite->InviterID = SenderGameID;
	invite->ReceivedTime = Level().timeServer();

	mp_squad_invites.push_back(invite);

	m_bSwitchToNextInvite = true;
}

void game_cl_freemp::OnSquadCancelReceived(NET_Packet& P)
{
	u16 SenderGameID = P.r_u16();
	game_PlayerState* ps = Game().GetPlayerByGameID(SenderGameID);
	if (!ps) return;

	MP_SquadInvite* invite = FindInviteByInviterID(SenderGameID);
	if (!invite)
		return;

	RemoveInviteByInviterID(SenderGameID);
	m_bSwitchToNextInvite = true;

	string128 InviteMessage;
	LPCSTR PlayerName;
	PlayerName = ps->getName();
	xr_sprintf(InviteMessage, "%s %s %s", CStringTable().translate("mp_squad_cancel_0").c_str(), PlayerName, CStringTable().translate("mp_squad_cancel_1").c_str()); //"Приглашение от игрока %s отменено, либо истекло"
	GiveNews(CStringTable().translate("mp_squad_title").c_str(), InviteMessage, "ui_inGame2_PD_Lider", 0, 4000, 0, false);
}


void game_cl_freemp::FillMyTeamMapLocation()
{
	for (auto& player : Level().game->players)
	{
		CActor* LocalActor = smart_cast<CActor*>(Level().CurrentControlEntity());
		if (!LocalActor) break;

		CActor* TargetActor = smart_cast<CActor*>(Level().Objects.net_Find(player.second->GameID));

		if (!TargetActor) continue;
		if (TargetActor == LocalActor) continue;

		Level().MapManager().RemoveMapLocation("actor_location", TargetActor->ID());
		Level().MapManager().RemoveMapLocation("actor_location_p", TargetActor->ID());

		if (TargetActor->g_Team() != LocalActor->g_Team()) continue;

		Level().MapManager().AddMapLocation("actor_location", TargetActor->ID());
		Level().MapManager().AddMapLocation("actor_location_p", TargetActor->ID());
	}
}