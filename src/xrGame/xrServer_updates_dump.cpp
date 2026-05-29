#include "StdAfx.h"
#include "xrServer.h"

#include "Actor.h"
#include "GameObject.h"
#include "PhysicObject.h"
#include "ai/stalker/ai_stalker.h"
#include "ai/monsters/basemonster/base_monster.h"
#include "inventory_item.h"
#include "ExplosiveItem.h"

u64 LastUpdatesCalc = 0;
u64 LastUpdatePacketTimeSV = 0;

xr_map<mapUpdates, u64> map_updates;

extern u64 NPC_Updates_per_sec = 0;
extern u64 Monster_Updates_per_sec = 0;

extern u64 PH_Updates_per_sec = 0;
extern u64 IT_Updates_per_sec = 0;
extern u64 ACT_Update_per_sec = 0;
extern u64 NOSORTED_sec = 0;
extern u64 EXPLOSIVE_sec = 0;
extern u64 TotalSended = 0;
extern u64 TotalSendedCmp = 0;

mapUpdates GetTypeUpdate(CGameObject* GO)
{
	auto Map = mapUpdates::eUnsorted;
	if (GO->cast_actor())
		Map = mapUpdates::eActor;
	else if (GO->cast_stalker())
		Map = mapUpdates::eNPC;
	else if (GO->cast_base_monster())
		Map = mapUpdates::eMonster;
	else if (smart_cast<CPhysicObject*>(GO))
		Map = mapUpdates::ePh;
	else if (smart_cast<CExplosiveItem*>(GO))
		Map = mapUpdates::eExplosivePhysicItem;
	else if (smart_cast<CInventoryItem*>(GO))
		Map = mapUpdates::eItem;
	return Map;
}

void UpdateNetStateInfo()
{
	OPTICK_EVENT("Update NetState Info");
	if (LastUpdatesCalc < Device.dwTimeGlobal)
	{
		NPC_Updates_per_sec = 0;
		Monster_Updates_per_sec = 0;
		PH_Updates_per_sec = 0;
		IT_Updates_per_sec = 0;
		ACT_Update_per_sec = 0;
		NOSORTED_sec = 0;
 		TotalSended = 0;

		for (const auto& key : map_updates)
		{
			if (key.first == eMonster)
				Monster_Updates_per_sec = key.second;
			if (key.first == eNPC)
				NPC_Updates_per_sec = key.second;
			if (key.first == eActor)
				ACT_Update_per_sec = key.second;
			if (key.first == eItem)
				IT_Updates_per_sec = key.second;
			if (key.first == ePh)
				PH_Updates_per_sec = key.second;
			if (key.first == eUnsorted)
				NOSORTED_sec = key.second;
			if (key.first == eExplosivePhysicItem)
				EXPLOSIVE_sec = key.second;
			if (key.first == eTotal)
				TotalSended = key.second;
			if (key.first == eTotalCmp)
				TotalSendedCmp = key.second;
		}
		map_updates.clear();

		LastUpdatesCalc = Device.dwTimeGlobal + 1000;
	}
}
