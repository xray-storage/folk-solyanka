#include "StdAfx.h"
#include "xrServer.h"
#include "string_table.h"
#include "Level.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "ui/UIInventoryUtilities.h"

u32 g_sv_dwMaxClientPing = 2000;
u32 g_sv_time_for_ping_check = 15000;// 15 sec
u8	g_sv_maxPingWarningsCount = 5;

void xrServer::PerformCheckClientsForMaxPing()
{
	struct MaxPingClientDisconnector
	{
		xrServer* m_owner;
		MaxPingClientDisconnector(xrServer* owner) : m_owner(owner) {}

		void operator()(IClient* client)
		{
			xrClientData* Client = static_cast<xrClientData*>(client);
			game_PlayerState* ps = Client->ps;

			if (!ps)												return;
			if (client == m_owner->GetServerClient())				return;

			if (ps->ping > g_sv_dwMaxClientPing &&
				Client->m_ping_warn.m_dwLastMaxPingWarningTime + g_sv_time_for_ping_check < Device.dwTimeGlobal)
			{
				++Client->m_ping_warn.m_maxPingWarnings;
				Client->m_ping_warn.m_dwLastMaxPingWarningTime = Device.dwTimeGlobal;

				if (Client->m_ping_warn.m_maxPingWarnings >= g_sv_maxPingWarningsCount)
				{  //kick
					string128	reason;
					xr_strconcat(reason, CStringTable().translate("st_kicked_by_server").c_str());
					Level().Server->DisconnectClient(Client, reason);
				}
				else
				{ //send warning
					NET_Packet		P;
					P.w_begin(M_CLIENT_WARN);
					P.w_u8(1); // 1 means max-ping-warning
					P.w_u16(ps->ping);
					P.w_u8(Client->m_ping_warn.m_maxPingWarnings);
					P.w_u8(g_sv_maxPingWarningsCount);
					m_owner->SendTo(Client->ID, P, net_flags(FALSE, TRUE));
				}
			}
		}
	};
	MaxPingClientDisconnector temp_functor(this);
	ForEachClientDoSender(temp_functor);
}

extern	s32		g_sv_dm_dwFragLimit;
extern  s32		g_sv_ah_dwArtefactsNum;
extern	s32		g_sv_dm_dwTimeLimit;
extern	int		g_sv_ah_iReinforcementTime;

//xr_token game_types[];
LPCSTR GameTypeToString(EGameIDs gt, bool bShort);


// Info Of Objects
xrCriticalSection csObjects;
struct ObjectsInfo
{
	std::atomic<u32> stalkers = 0;
	std::atomic<u32> stalkersAlive = 0;
	std::atomic<u32> mosters = 0;
	std::atomic<u32> mostersAlive = 0;
	std::atomic<u32> items = 0;
	std::atomic<u32> arts = 0;
	std::atomic<u32> InventoryBox = 0;
	std::atomic<u32> wpn = 0;
	void Clear()
	{
		wpn				= 0;
		stalkers		= 0;
		stalkersAlive	= 0;
		mosters			= 0;
		mostersAlive	= 0;
		items			= 0;
		arts			= 0;
		InventoryBox	= 0;
	}

} sync_data;

u64 LastUpdatedItems = 0;

void xrServer::UpdateObjects()
{
 	if (LastUpdatedItems < Device.dwTimeGlobal)
	{
		OPTICK_EVENT("Update Objects Info");

		LastUpdatedItems = Device.dwTimeGlobal + 1000;
		sync_data.Clear();

		for (auto& PAIR : entities)
		{
			CSE_Abstract* abs = PAIR.second;

			auto* item = abs->cast_inventory_item();
			if (item) { sync_data.items.fetch_add(1); continue; }

			auto* art = abs->cast_item_artefact();
			if (art) { sync_data.arts.fetch_add(1); continue; }

			auto* wpn = abs->cast_item_weapon();
			if (wpn) { sync_data.wpn.fetch_add(1); continue; }

			auto* humans = abs->cast_human_abstract();
			if (humans) { if (humans->g_Alive()) { sync_data.stalkersAlive.fetch_add(1); } sync_data.stalkers.fetch_add(1); continue; }

			auto* monster = abs->cast_monster_abstract();
			if (monster) { if (monster->g_Alive()) { sync_data.mostersAlive.fetch_add(1); }  sync_data.mosters.fetch_add(1); continue; }
			 
			auto box = smart_cast<CSE_ALifeInventoryBox*>(abs);
			if (box) { sync_data.InventoryBox.fetch_add(1);	continue; }
		}
 	}
	
}

extern u64 NPC_Updates_per_sec;
extern u64 Monster_Updates_per_sec;
extern u64 PH_Updates_per_sec;
extern u64 IT_Updates_per_sec;
extern u64 ACT_Update_per_sec;
extern u64 NOSORTED_sec;
extern u64 EXPLOSIVE_sec;
extern u64 TotalSended;
extern u64 TotalSendedCmp;

void xrServer::GetServerInfo(CServerInfo* si)
{
	string32  tmp;
	string256 tmp256;
	si->AddItem("$Server port", itoa(GetPort(), tmp, 10), RGB(128, 128, 255));

	LPCSTR time = InventoryUtilities::GetTimeAsString(Device.dwTimeGlobal, InventoryUtilities::etpTimeToSecondsAndDay).c_str();
	si->AddItem("$Uptime", time, RGB(255, 228, 0));

	if (game)
	{
		xr_strcpy(tmp256, GameTypeToString(game->Type(), true));
		si->AddItem("$Game type", tmp256, RGB(128, 255, 255));
	}

	csObjects.lock();
	si->AddItemNum2("* stalkers", sync_data.stalkers.load(), sync_data.stalkersAlive.load(), RGB(128, 255, 255));
	si->AddItemNum2("* monsters", sync_data.mosters.load(), sync_data.mostersAlive.load(), RGB(128, 255, 255));

	si->AddItemNum("* items", sync_data.items.load(), RGB(128, 255, 255));
	si->AddItemNum("* arts", sync_data.arts.load(), RGB(128, 255, 255));
	si->AddItemNum("* weapons", sync_data.wpn.load(), RGB(128, 255, 255));

	si->AddItemNum("* inventory_box", sync_data.InventoryBox.load(), RGB(128, 255, 255));

 	si->AddItemNum("* MSTR UPDATES", Monster_Updates_per_sec, RGB(128, 255, 255));
	si->AddItemNum("* NPC UPDATES", NPC_Updates_per_sec,		RGB(128, 255, 255));
	si->AddItemNum("* PH Updates", PH_Updates_per_sec,		RGB(128, 255, 255));
	si->AddItemNum("* Item Updates", IT_Updates_per_sec,		RGB(128, 255, 255));
	si->AddItemNum("* Act Updates", ACT_Update_per_sec,		RGB(128, 255, 255));
	si->AddItemNum("* Explosive Items", EXPLOSIVE_sec,		RGB(128, 255, 255));
 	si->AddItemNum("* No Sorted", NOSORTED_sec,				RGB(128, 255, 255) );
	
	si->AddItemNum("! Networking Unocmp", TotalSended,		RGB(244, 0, 0) );
	si->AddItemNum("! Networking UCmp", TotalSendedCmp, RGB(244, 0, 0));


	csObjects.unlock();
}