#include "stdafx.h"
#include "game_sv_freemp.h"
#include "Level.h"
#include "../jsonxx/jsonxx.h"
#include "actor_mp_client.h"
#include "Weapon.h"
#include "InventoryBox.h"
#include "Actor.h"	
#include "Inventory.h"
#include "CustomDetector.h"
#include "CustomOutfit.h"
#include "ActorHelmet.h"

using namespace jsonxx;

bool get_promocodes(string2048& res, xr_vector<u16>& map)
{
	int prop_count = 0;
	res[0] = 0;
 
	for (auto& str : map)
	{
		if (prop_count > 0)
		{
			xr_strcat(res, sizeof(res), ", ");
		}
		xr_strcat(res, sizeof(res), std::to_string(str).c_str());
		++prop_count;
	}

	if (prop_count > 0)
	{
		return true;
	}

	return false;
}

void game_sv_freemp::SavePlayer(game_PlayerState* ps)
{
 	if (!ps || ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD)) return;

	CActor* pActor = smart_cast<CActor*>(Level().Objects.net_Find(ps->GameID));
	if (!pActor || !pActor->g_Alive()) return;

	TIItemContainer items;

	pActor->inventory().AddAvailableItems(items, false);

	xr_vector<PIItem>::const_iterator itemStart = items.begin();
	xr_vector<PIItem>::const_iterator itemEnd = items.end();

	Object json;

	Object jsonConsumable;
	Array jsonCondition;
	Array jsonInSlots;


	for (; itemStart != itemEnd; itemStart++)
	{
		PIItem item = (*itemStart);

		if (!xr_strcmp(item->m_section_id.c_str(), "mp_players_rukzak"))
			continue;

		Object table;

		string2048 updates = { 0 };

		if (item->has_any_upgrades())
		{
			item->get_upgrades(updates);
		}

		table << "Section" << String(item->m_section_id.c_str());

		if (item->GetCondition() < 1)
			table << "condition" << Value(item->GetCondition());

		if (item->has_any_upgrades())
			table << "upgrades" << String(updates);

		if (item->cast_weapon())
		{
			CWeapon* weap = item->cast_weapon();
			table << "ammo_count" << Value(weap->GetAmmoElapsed());
			table << "ammo_type" << Value(weap->m_ammoType);
			table << "cur_scope" << Value(weap->m_cur_scope);
			table << "addon_State" << Value(weap->GetAddonsState());
		}

		if (item->cast_weapon_ammo())
		{
			CWeaponAmmo* ammo = item->cast_weapon_ammo();
			table << "count" << Number(ammo->m_boxCurr);
		}

		if (item->m_ItemCurrPlace.type == eItemPlaceSlot || item->m_ItemCurrPlace.type == eItemPlaceBelt)
		{
			table << "slot_value" << Number(item->m_ItemCurrPlace.value);
			jsonInSlots << table;
		}
		else
			if (item->cast_weapon() || smart_cast<CCustomOutfit*>(item) || smart_cast<CHelmet*>(item) || item->cast_weapon_ammo())
			{
				jsonCondition << table;
			}
			else
			{
				if (jsonConsumable.has<Number>(item->m_section_id.c_str()))
				{
					int count = jsonConsumable.get<Number>(item->m_section_id.c_str());
					count += 1;
					jsonConsumable << item->m_section_id.c_str() << Number(count);
				}
				else
					jsonConsumable << item->m_section_id.c_str() << Number(1);
			}
	}

	Object jsonInventory;


	CCustomDetector* det = smart_cast<CCustomDetector*>(pActor->inventory().ItemFromSlot(DETECTOR_SLOT));
 	if (det)
	{
		Object table;
		table << "Section" << det->m_section_id.c_str();
		table << "slot_value" << Number(det->cast_inventory_item()->m_ItemCurrPlace.value);
		jsonInSlots << table;
	}

	jsonInventory << "Slots" << jsonInSlots;
	jsonInventory << "Consumable" << jsonConsumable;
	jsonInventory << "Condition" << jsonCondition;

	json << "Inventory" << jsonInventory;

	json << "Pos[X]" << Value(pActor->Position().x);
	json << "Pos[Y]" << Value(pActor->Position().y);
	json << "Pos[Z]" << Value(pActor->Position().z);

	if (Level().name().size() > 0)
		json << "LevelID" << String(Level().name().c_str());

	if (ps->money_for_round != 0)
		json << "money" << Number(ps->money_for_round);

	bool noclip = ps->testFlag(GAME_PLAYER_MP_NO_CLIP);
	bool invis = ps->testFlag(GAME_PLAYER_MP_INVIS);
	bool godmode = ps->testFlag(GAME_PLAYER_MP_GOD_MODE);
	bool unlim_ammo = ps->testFlag(GAME_PLAYER_MP_UNLIMATED_AMMO);

	json << "noclip" << Boolean(noclip);
	json << "invis" << Boolean(invis);
	json << "god" << Boolean(godmode);
	json << "unlim_ammo" << Boolean(unlim_ammo);


	xrClientData* C = (xrClientData*)get_client(ps->GameID);

	string2048 promo_str = { 0 };
	if (C)
	{
		auto it = registered_promo_vec.find(C->ID);

		if (it != registered_promo_vec.end())
		{
			get_promocodes(promo_str, it->second);
			json << "promocodes" << String(promo_str);
		}
	}

	if (ps->getPlayerSaveName() != nullptr)
	{
 		if (! FS.path_exist("$mp_saves_file$") ) return;

  		string_path path_directory;
  		FS.update_path(path_directory, "$mp_saves_file$", ps->getPlayerSaveName());
		IWriter* file = FS.w_open(path_directory);
		if (file)
		{
			file->w_string(json.json().c_str());
		}
 		FS.w_close(file);
	}
}

bool game_sv_freemp::LoadPlayer(game_PlayerState* id_who)
{
	game_PlayerState* ps =  id_who;
	
	if (!ps) return false;
	if (!FS.path_exist("$mp_saves_file$")) return false;

	string_path path_directory;
	FS.update_path(path_directory, "$mp_saves_file$", ps->getPlayerSaveName());

	Object json_tables;
	IReader* reading = FS.r_open(path_directory);
	if (reading)
	{
		xr_string string; 
		reading->r_string_json(string);
		json_tables.parse(string.c_str());
		Msg("Load SaveName %s", path_directory);
	}
	FS.r_close(reading);

	Array jsonWeapon;
	Array jsonAmmo;
	Array jsonOutfit;
	Object jsonOthers;

	bool invis		= json_tables.has<Boolean>("invis");
	bool noclip		= json_tables.has<Boolean>("noclip");
	bool god		= json_tables.has<Boolean>("god");
	bool unlim_ammo = json_tables.has<Boolean>("unlim_ammo");

	if (invis && json_tables.get<Boolean>("invis"))
		ps->setFlag(GAME_PLAYER_MP_INVIS);
	if (noclip && json_tables.get<Boolean>("noclip"))
		ps->setFlag(GAME_PLAYER_MP_NO_CLIP);
	if (god && json_tables.get<Boolean>("god"))
		ps->setFlag(GAME_PLAYER_MP_GOD_MODE);
	if (unlim_ammo && json_tables.get<Boolean>("unlim_ammo"))
		ps->setFlag(GAME_PLAYER_MP_UNLIMATED_AMMO);

	if (json_tables.has<Number>("money"))
	{
		int money = json_tables.get<Number>("money");
		ps->money_for_round = money;
	}
	 
	if (json_tables.has<String>("promocodes"))
	{
		std::string promo_str = json_tables.get<String>("promocodes");

		xrClientData* C = (xrClientData*)get_client(id_who->GameID);
		if (C)
		{
			auto& promoVec = registered_promo_vec[C->ID];
			promoVec.clear();

			int counts = _GetItemCount(promo_str.c_str());
			for (int i = 0; i != counts; i++)
			{
				string256 promo_id;
				_GetItem(promo_str.c_str(), i, promo_id, ',');

				int promo_id_int = atoi(promo_id);
				promoVec.push_back(promo_id_int);
			}
		}
	}

	signal_Syncronize();

  
	if (json_tables.has<Object>("Inventory"))
	{
		Object inv = json_tables.get<Object>("Inventory");
		
		if (inv.has<Array>("Slots"))
		{
			Array slots = inv.get<Array>("Slots");
			for (int i = 0; i != slots.size(); i++)
			{
				Object slots_tab = slots.get<Object>(i);
				if (slots_tab.has<String>("Section"))
				{
					Msg("Save Player GameID: %u", ps->GameID);

					LPCSTR name = slots_tab.get<String>("Section").c_str();
					CSE_Abstract* ent = SpawnItemToActorReturn(ps->GameID, name);
					CSE_ALifeInventoryItem* item = smart_cast<CSE_ALifeInventoryItem*>(ent);
					CSE_ALifeItemWeapon* ent_weapon = smart_cast<CSE_ALifeItemWeapon*>(ent);

					if (!item)
						continue;

					if (slots_tab.has<String>("upgrades"))
					{
						LPCSTR upgredes = slots_tab.get<String>("upgrades").c_str();
						int counts = _GetItemCount(upgredes);
						for (int i = 0; i != counts; i++)
						{
							string256 upgrede;
							_GetItem(upgredes, i, upgrede, ',');
							 
							item->add_upgrade(upgrede);
						}	
					}

					if (slots_tab.has<Number>("condition"))
						item->m_fCondition = slots_tab.get<Number>("condition");
					
					if (slots_tab.has<Number>("slot_value"))
					{
						u16 value = slots_tab.get<Number>("slot_value");
						item->m_slot_value = value;
					}

					if (ent_weapon)
					{
						if (slots_tab.has<Number>("ammo_count"))
							ent_weapon->a_elapsed = slots_tab.get<Number>("ammo_count");

						if (slots_tab.has<Number>("ammo_type"))
							ent_weapon->ammo_type = slots_tab.get<Number>("ammo_type");

						if (slots_tab.has<Number>("addon_State"))
							ent_weapon->m_addon_flags.flags = slots_tab.get<Number>("addon_State");

						if (slots_tab.has<Number>("cur_scope"))
							ent_weapon->m_cur_scope = slots_tab.get<Number>("cur_scope");
					}
					 

					spawn_end(ent, server().GetServerClient()->ID);
    
				}
			}
		}
	
		if (inv.has<Array>("Condition"))
		{
			Array weap = inv.get<Array>("Condition");

			for (int i = 0; i != weap.size(); i++)
			{
				Object condition = weap.get<Object>(i);

				if (condition.has<String>("Section"))
				{
					LPCSTR sec = condition.get<String>("Section").c_str();
					
					CSE_Abstract* ent = SpawnItemToActorReturn(ps->GameID, sec);
					CSE_ALifeInventoryItem* item = ent->cast_inventory_item();
					CSE_ALifeItemWeapon* ent_weapon = ent->cast_item_weapon();
					CSE_ALifeItemAmmo* ammo = ent->cast_item_ammo();
				
					if (!ent)
						continue;

					if (ammo && condition.has<Number>("count"))
						ammo->a_elapsed = condition.get<Number>("count");

					if (item && condition.has<Number>("condition"))
						item->m_fCondition = condition.get<Number>("condition");

					if (ent_weapon && condition.has<Number>("ammo_count"))
						ent_weapon->a_elapsed = condition.get<Number>("ammo_count");
					
					if (ent_weapon && condition.has<Number>("ammo_type"))
						ent_weapon->ammo_type = condition.get<Number>("ammo_type");

					if (ent_weapon && condition.has<Number>("addon_State"))
						ent_weapon->m_addon_flags.flags = condition.get<Number>("addon_State");

					if (ent_weapon && condition.has<Number>("cur_scope"))
						ent_weapon->m_cur_scope = condition.get<Number>("cur_scope");			

					if (condition.has<String>("upgrades"))
					{
						LPCSTR upgredes = condition.get<String>("upgrades").c_str();
						int counts = _GetItemCount(upgredes);
						for (int i = 0; i != counts; i++)
						{
							string256 upgrede;
							_GetItem(upgredes, i, upgrede, ',');

							item->add_upgrade(upgrede);
						}
					}

					spawn_end(ent, m_server->GetServerClient()->ID);

				}
			}
		}

		if (inv.has<Object>("Consumable"))
		{
			Object others = inv.get<Object>("Consumable");
			for (auto i = others.kv_map().begin(); i != others.kv_map().end(); i++)
			{
				LPCSTR name = (*i).first.c_str();
				int count = (*i).second->number_value_;
				for (int i = 0; i != count; i++)
					SpawnItemToActor(ps->GameID, name);
			}
		}
	}

	if (GameID() == eGameIDFreeMp)
	{
		SpawnItemToActor(id_who->GameID, "device_pda");
		SpawnItemToActor(id_who->GameID, "device_torch");
		SpawnItemToActor(id_who->GameID, "wpn_knife");
		SpawnItemToActor(id_who->GameID, "wpn_binoc");
	}
	return true;
}

bool game_sv_freemp::LoadPlayerPosition(game_PlayerState* ps, Fvector& position, Fvector& angle)
{
	string_path path_xray;
 	if (FS.exist(path_xray, "$mp_saves_file$", ps->getPlayerSaveName()))
	{
		Object jsonObj;
		IReader* Reading = FS.r_open(path_xray);
		if (Reading)
		{
			xr_string json_text;
			Reading->r_string_json(json_text);
			jsonObj.parse(json_text.c_str());
		}
		FS.r_close(Reading);

		if (jsonObj.has<String>("LevelID"))
		{
			LPCSTR level = jsonObj.get<String>("LevelID").c_str();
			if (xr_strcmp(Level().name().c_str(), level))	 				return false;
 		}

		if (jsonObj.has<Number>("Pos[X]") && jsonObj.has<Number>("Pos[Y]") && jsonObj.has<Number>("Pos[Z]"))
		{
			float x = jsonObj.get<Number>("Pos[X]");
			float y = jsonObj.get<Number>("Pos[Y]");
			float z = jsonObj.get<Number>("Pos[Z]");

 			position.set(x, y, z);
			angle.set(0, 0, 0);
			return true;
		}
	}

	return false;
}

void game_sv_freemp::assign_RP(CSE_Abstract* E, game_PlayerState* ps_who)
{
	if (ps_who->testFlag(GAME_PLAYER_MP_ON_CONNECTED) && !surge_started)
	{
		Fvector Pos, Angle;

		if (LoadPlayerPosition(ps_who, Pos, Angle) )
		{
			E->o_Position.set(Pos);
			E->o_Angle.set(Angle);
			ps_who->resetFlag(GAME_PLAYER_MP_ON_CONNECTED);
			return;
		}
	}

	ps_who->resetFlag(GAME_PLAYER_MP_ON_CONNECTED);

	inherited::assign_RP(E, ps_who);
}

void game_sv_freemp::set_account_nickname(LPCSTR login, LPCSTR password, LPCSTR new_nickname, u32 team)
{
	string_path path_xray;
	FS.update_path(path_xray, "$mp_saves$", "players.json");
	if (!FS.exist(path_xray)) return;

	Object jsonTable;
	IReader* Reading = FS.r_open(path_xray);
	if (Reading)
	{
		xr_string json_text;
		Reading->r_string_json(json_text);
		jsonTable.parse(json_text.c_str());
	}
	FS.r_close(Reading);

	Array jsonArray;
	if (jsonTable.has<Array>("USERS"))
		jsonArray = jsonTable.get<Array>("USERS");

	for (int i = 0; i < jsonArray.size(); i++)
	{
		Object tab = jsonArray.get<Object>(i);

		if (tab.has<String>("login:"))
		{
			std::string login_str = tab.get<String>("login:");
			std::string password_str = tab.get<String>("password:");

			bool log = xr_strcmp(login_str.c_str(), login);
			bool pass = xr_strcmp(password_str.c_str(), password);

			if (!log && !pass)
			{
				jsonTable.get<Array>("USERS").get<Object>(i) << "nick:" << String(new_nickname);
				if (team)
					jsonTable.get<Array>("USERS").get<Object>(i) << "team:" << Number(team);
			}
		}
	}

	IWriter* write = FS.w_open(path_xray);
	if (write) write->w_string(jsonTable.json().c_str());
	FS.w_close(write);
}

int game_sv_freemp::get_account_data(LPCSTR login, LPCSTR password, bool& leader, u8& team_to_lead)
{
	int team = 0;
 	string_path path_xray;
	FS.update_path(path_xray, "$mp_saves$", "players.json");
 	if (FS.exist(path_xray));
	{
 		
 		Object jsonTable;
		Array jsonArray;

		IReader* Reading = FS.r_open(path_xray);
		if (Reading)
		{
			xr_string json_text;
			Reading->r_string_json(json_text);
			jsonTable.parse(json_text.c_str());
		}
		FS.r_close(Reading);

		if (jsonTable.has<Array>("USERS"))
			jsonArray = jsonTable.get<Array>("USERS");

		for (int i = 0; i < jsonArray.size(); i++)
		{
			Object tab = jsonArray.get<Object>(i);
			
			if (tab.has<String>("login:"))
			if (!xr_strcmp(tab.get<String>("login:").c_str(), login))
			{
				if (tab.has<String>("password:"))
				if (!xr_strcmp(tab.get<String>("password:").c_str(), password))
				{
					if (tab.has<Number>("team:"))
						team = tab.get<Number>("team:");

					if (tab.has<Number>("leader:") && tab.has<Number>("team_leading:"))
					{
						u8 lead = tab.get<Number>("leader:");
						u8 team_lead = tab.get<Number>("team_leading:");
						if (lead == 1)
						{
							leader = true;
							team_to_lead = static_cast<u8>(team_lead);
						}
						else
						{
							leader = false;
							team_to_lead = u8(-1);
						}
					}
				}
			}		
		}
	}
	 
	return team;
}

void game_sv_freemp::save_inventoryBox(CSE_Abstract* ent)
{
	CSE_ALifeInventoryBox* boxs = smart_cast<CSE_ALifeInventoryBox*>(ent);
 	if (!boxs)		return;

	CObject* obj		= Level().Objects.net_Find(boxs->ID);
	CInventoryBox* box	= smart_cast<CInventoryBox*>(obj);
	
	if (box)
	{
		TIItemContainer items;
		box->AddAvailableItems(items);
		
		Array listInventory;
		
		Object Main;

		for (auto item : items)
		{
			Object table;
 			CWeapon* wpn = smart_cast<CWeapon*>(item);
			CWeaponAmmo* wpn_ammo = smart_cast<CWeaponAmmo*>(item);

			string2048 updates;
			item->get_upgrades(updates);
			
			table << "Section" << String(item->m_section_id.c_str());

			if (item->GetCondition() < 1)
				table << "condition" << Value(item->GetCondition());

			if (item->has_any_upgrades())
				table << "upgrades" << String(updates);

			if (item->cast_weapon())
			{
				CWeapon* weap = item->cast_weapon();
				table << "ammo_count" << Number(weap->GetAmmoElapsed());
				table << "ammo_type" << Number(weap->m_ammoType);
				table << "cur_scope" << Number(weap->m_cur_scope);
				table << "addon_State" << Number(weap->GetAddonsState());
			}

			if (item->cast_weapon_ammo())
				table << "count" << Number(item->cast_weapon_ammo()->m_boxCurr);

			if (box->personal_safe)
			{
				if (box->m_safe_items[item->object_id()].size() > 0)
					table << "player" << String(box->m_safe_items[item->object_id()].c_str());
			}

			listInventory << table;
		}

		Main << "ListItems" << listInventory;
		

		if (FS.path_exist("$mp_saves_inventory$"))
		{
			string256 tmp_path;
			sprintf_s(tmp_path, "%s\\%s.json", Level().name().c_str(), box->Name());
			
			string_path Level_path;
			FS.update_path(Level_path, "$mp_saves_inventory$", tmp_path);
						 
			IWriter* file = FS.w_open(Level_path);
 			if (file)
				file->w_string( Main.json().c_str() );
  			FS.w_close(file);
		}
		else
		{
			Msg("! Path : $mp_saves_inventory$ not exist");
		}
	}

}

void game_sv_freemp::load_inventoryBox(CSE_Abstract* ent)
{
	CSE_ALifeInventoryBox* boxs = smart_cast<CSE_ALifeInventoryBox*>(ent);

	if (!boxs)		return;

	CObject* obj = Level().Objects.net_Find(boxs->ID);
	CInventoryBox* box = smart_cast<CInventoryBox*>(obj);

	if (!box || !box->Name()) return;


	Object jsonTable;
	Array listInventory;
 	if (FS.path_exist("$mp_saves_inventory$"))
	{
		string128 pathLevel = {0};
		xr_strcat(pathLevel, Level().name().c_str());

		string128 name = {0};
		xr_strcat(name, box->Name());
		xr_strcat(name, ".json");

		xr_strcat(pathLevel, "\\");
		xr_strcat(pathLevel, name);

		string_path Level_path;
		FS.update_path(Level_path, "$mp_saves_inventory$", pathLevel);

		IReader* Reading = FS.r_open(Level_path);
		if (Reading)
		{
			xr_string json_text;
			Reading->r_string_json(json_text);
			jsonTable.parse(json_text.c_str());
		}
		FS.r_close(Reading);
	}
	
	if (!jsonTable.has<Array>("ListItems")) return;
	  
	listInventory = jsonTable.get<Array>("ListItems");
 	for (int i = 0; i != listInventory.size(); i++)
	{
		Object table = listInventory.get<Object>(i);
		 	
		LPCSTR sec = {0};
		
		if (table.has<String>("Section"))
			sec = table.get<String>("Section").c_str();

		if (!sec)			return;

		CSE_Abstract* abs = spawn_begin(sec);		
		if (!abs)			continue;

		abs->ID_Parent = boxs->ID;
		abs->o_Position = boxs->position();

		CSE_ALifeInventoryItem* item = smart_cast<CSE_ALifeInventoryItem*>(abs);
		CSE_ALifeItemWeapon* wpn = smart_cast<CSE_ALifeItemWeapon*>(abs);
		CSE_ALifeItemAmmo* wpn_ammo = smart_cast<CSE_ALifeItemAmmo*>(abs);
		
		if (table.has<String>("upgrades"))
		{
			LPCSTR upgredes = table.get<String>("upgrades").c_str();
			int counts = _GetItemCount(upgredes);
			for (int i = 0; i != counts; i++)
			{
				string256 upgrede;
				_GetItem(upgredes, i, upgrede, ',');
 				item->add_upgrade(upgrede);
			}
		}
		
		if (table.has<Number>("condition"))
			item->m_fCondition = table.get<Number>("condition");

		if (wpn)
		{
			u16 a_elapsed = 0, ammo_type = 0, cur_scope = 0, addon_State = 0;

			if (table.has<Number>("ammo_count"))
				a_elapsed = table.get<Number>("ammo_count");
			if (table.has<Number>("ammo_type"))
				ammo_type = table.get<Number>("ammo_type");
			if (table.has<Number>("cur_scope"))
				cur_scope = table.get<Number>("cur_scope");
			if (table.has<Number>("addon_State"))
				addon_State = table.get<Number>("addon_State");
			wpn->a_elapsed = a_elapsed;
			wpn->ammo_type = ammo_type;
			wpn->m_cur_scope = cur_scope;
			wpn->m_addon_flags.flags = addon_State;
		}

		if (wpn_ammo)
		{
			if (table.has<Number>("count"))
				wpn_ammo->a_elapsed = table.get<Number>("count");
		}

		CSE_Abstract* item_sapwn_end = spawn_end(abs, server().GetServerClient()->ID);

		if (box->personal_safe)
		{
			if (table.has<String>("player"))
			{
				box->m_safe_items[item_sapwn_end->ID] = table.get<String>("player").c_str();
			}

		}
	}
	 
}

void game_sv_freemp::ChangeTeamJson(LPCSTR login, LPCSTR password, u8 team)
{
	string_path path_xray;
	FS.update_path(path_xray, "$mp_saves$", "players.json");
	if (!FS.exist(path_xray)) return;

	Object jsonTable;
	Array jsonArray;

	IReader* reading = FS.r_open(path_xray);
	if (reading) {
		xr_string json_text;
		reading->r_string_json(json_text);
		jsonTable.parse(json_text.c_str());
	}
	FS.r_close(reading);

	if (jsonTable.has<Array>("USERS"))
		jsonArray = jsonTable.get<Array>("USERS");

	for (int i = 0; i < jsonArray.size(); i++)
	{
		Object tab = jsonArray.get<Object>(i);

		if (tab.has<String>("login:"))
		{
			std::string login_str = tab.get<String>("login:");
			std::string password_str = tab.get<String>("password:");

			bool log = xr_strcmp(login_str.c_str(), login);
			bool pass = xr_strcmp(password_str.c_str(), password);

			if (!log && !pass)
			{
				if (team)
					jsonTable.get<Array>("USERS").get<Object>(i) << "team:" << Number(team);
			}
		}
	}
	
	IWriter* write = FS.w_open(path_xray);
	if (write) write->w_string(jsonTable.json().c_str());
 	FS.w_close(write);
}

void game_sv_freemp::LoadParamsDeffaultFMP()
{
	string4096 items_str;
	string256 item_name;
 
	s32 money = pSettings->r_s32("freemp_default", "start_money");
	spawned_items.StartMoney = money;

	xr_strcpy(items_str, pSettings->r_string("freemp_default", "start_items"));

	u32 count = _GetItemCount(items_str);
	for (u32 t = 0; t < count; ++t)
	{
		_GetItem(items_str, t, item_name);
		spawned_items.StartItems.push_back(item_name);
	};
}
