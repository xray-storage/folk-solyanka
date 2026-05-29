#include "stdafx.h"
#include "game_sv_freemp.h"
#include "Level.h"
#include "alife_simulator.h"
#include "xr_time.h"
#include "alife_object_registry.h"

std::unordered_map<u16, shared_str> leaders_used{};

void game_sv_freemp::OnAlifeCreate(CSE_Abstract* E)
{
 	CSE_ALifeInventoryBox* CSEBOX = smart_cast<CSE_ALifeInventoryBox*>(E);
	if (CSEBOX)
	{
		InvBoxEntityS SBox;
		SBox.E = E;

		CInifile IniFile(&IReader((void*)(CSEBOX->m_ini_string.c_str()), xr_strlen(CSEBOX->m_ini_string.c_str())), FS.get_path("$game_config$")->m_Path);
  		if (IniFile.section_exist("saving_box"))
 			SBox.NeedToSave = true;
 		ServerInventoryBoxes[E->ID] = SBox;
	}
}

game_sv_freemp::game_sv_freemp()  
{
	if (g_dedicated_server)
	{
		m_alife_simulator = NULL;
		m_type = eGameIDFreeMp;
		loaded_inventory = false;
		loaded_gametime = false;
	}
	else
		R_ASSERT("НЕ Возвможно запустить сервер с клиента");
}

void game_sv_freemp::LoadLeadersList()
{
	string_path cur_path;
	FS.update_path(cur_path, "$mp_saves$", "leaders_used_logins.ltx");

	CInifile* file = xr_new<CInifile>(cur_path);

	if (!file)  return;
 	if (!file->section_exist("sect"))
	{
		xr_delete(file);
		return;
	}

	for (u8 i = 0; i < 10; ++i)
		sv_community_cache_members[i].clear();

	CInifile::Sect& sect = file->r_section("sect");

	for (auto& section_data : sect.Data)
 		sv_community_cache_members[static_cast<u8>(std::atoi(section_data.second.c_str()))].emplace_back(section_data.first);
 	xr_delete(file);
}

void game_sv_freemp::LoadLeadersData()
{
	string_path cur_path;
	FS.update_path(cur_path, "$mp_saves$", "leaders.ltx");

	CInifile* file = xr_new<CInifile>(cur_path);
 	if (!file)  return;
 	if (!file->section_exist("leaders"))
	{
		xr_delete(file);
		return;
	}
	leaders_used.clear();
	CInifile::Sect& sect = file->r_section("leaders");
 	for (auto& section_data : sect.Data)
 		leaders_used[static_cast<u16>(std::atoi(section_data.first.c_str()))] = section_data.second;

 	xr_delete(file);
}

game_sv_freemp::~game_sv_freemp()
{
	Msg("[game_sv_freemp] Destroy Server");
	loaded_inventory = false;
	loaded_gametime = false;
	delete_data(m_alife_simulator);
	ServerInventoryBoxes.clear();
}

void game_sv_freemp::Create(shared_str & options)
{
	if (!Level().ClientData_AlifeOff())
		m_alife_simulator = xr_new<CALifeSimulator>(&server(), &options);

	inherited::Create(options);
	R_ASSERT2(rpoints[0].size(), "rpoints for players not found");

	switch_Phase(GAME_PHASE_PENDING);

	::Random.seed(GetTickCount());
	m_CorpseList.clear();

 	LoadParamsDeffaultFMP();
	LoadPromocodes();
	LoadLeadersList();
	LoadLeadersData();
}

void game_sv_freemp::LoadPromocodes()
{
	string_path cur_path;
	FS.update_path(cur_path, "$mp_saves$", "promocodes.ltx");

	CInifile* file = xr_new<CInifile>(cur_path);

	if (!file) return;
	if (!file->section_exist("promocode_list")) return;

	CInifile::Sect& sect = file->r_section("promocode_list");

	for (auto& section_data : sect.Data)
	{
		Promocode promo;
		const u16 id = file->r_u16(section_data.first, "promo_id");
		LPCSTR name = file->r_string(section_data.first, "promocode");

		promo.id = id;
		promo.str = name;

		LPCSTR section_items_spawn = file->r_string(section_data.first, "spawned_sect");

		string32	item_name;
		string512	item_value;

		u32			item_number = 0;

		xr_sprintf(item_name, "item%d", item_number);

		while (file->line_exist(section_items_spawn, item_name))
		{
			xr_strcpy(item_value, file->r_string(section_items_spawn, item_name));

			string256 sect;
			_GetItem(item_value, 0, sect);

			string64 count_of_spawn;
			_GetItem(item_value, 1, count_of_spawn);

			promo.items_to_spawn[sect] = static_cast<u8>(std::atoi(count_of_spawn));
 			++item_number;
			xr_sprintf(item_name, "item%d", item_number);
		}

		promocodes.emplace_back(std::move(promo));
	}
	xr_delete(file);
}

void game_sv_freemp::AddMoneyToPlayer(game_PlayerState * ps, s32 amount)
{
	if (!ps) return;

	Msg("--- Add money to player: [%u] [%s], %d amount", ps->GameID, ps->getName(), amount);

	s64 total_money = ps->money_for_round;
	total_money += amount;

	if (total_money < 0)
		total_money = 0;

	if (total_money > std::numeric_limits<s32>().max())
	{
		Msg("! The limit of the maximum amount of money has been exceeded.");
		total_money = std::numeric_limits<s32>().max() - 1;
	}

	ps->money_for_round = s32(total_money);
	signal_Syncronize();
}

void game_sv_freemp::SetMoneyToPlayer(game_PlayerState* ps, s32 amount)
{
	if (!ps) return;

	Msg("--- Set money to player: [%u] [%s], %d money", ps->GameID, ps->getName(), amount);

	if (amount < 0)
		amount = 0;

	if (amount > std::numeric_limits<s32>().max())
	{
		Msg("! The limit of the maximum amount of money has been exceeded.");
		amount = std::numeric_limits<s32>().max() - 1;
	}

	ps->money_for_round = amount;
	signal_Syncronize();
}

void game_sv_freemp::SpawnItemToActor(u16 actorId, LPCSTR name)
{
	if (!name) return;

	CSE_Abstract *E = spawn_begin(name);
	E->ID_Parent = actorId;
	E->s_flags.assign(M_SPAWN_OBJECT_LOCAL);	// flags

	CSE_ALifeItemWeapon		*pWeapon = smart_cast<CSE_ALifeItemWeapon*>(E);
	if (pWeapon)
	{
		u16 ammo_magsize = pWeapon->get_ammo_magsize();
		pWeapon->a_elapsed = ammo_magsize;
	}

	CSE_ALifeItemPDA *pPda = smart_cast<CSE_ALifeItemPDA*>(E);
	if (pPda)
	{
		pPda->m_original_owner = actorId;
	}

	spawn_end(E, m_server->GetServerClient()->ID);
}

CSE_Abstract* game_sv_freemp::SpawnItemToActorReturn(u16 actorId, LPCSTR name)
{
	if (!name) return NULL;

	CSE_Abstract* E = spawn_begin(name);
	E->ID_Parent = actorId;
	E->s_flags.assign(M_SPAWN_OBJECT_LOCAL);	// flags
	return E;
}

void game_sv_freemp::OnTransferMoney(NET_Packet & P, ClientID const & clientID)
{
	ClientID to;
	s32 money;

	P.r_clientID(to);
	P.r_s32(money);

	Msg("* Try to transfer money from %u to %u. Amount: %d", clientID.value(), to.value(), money);

	game_PlayerState* ps_from = get_id(clientID);
	if (!ps_from)
	{
		Msg("! Can't find player state with id=%u", clientID.value());
		return;
	}

	game_PlayerState* ps_to = get_id(to);
	if (!ps_to)
	{
		Msg("! Can't find player state with id=%u", to.value());
		return;
	}

	if (money <= 0 || ps_from->money_for_round < money) return;

	AddMoneyToPlayer(ps_from, -money);
	AddMoneyToPlayer(ps_to, money);
}

void game_sv_freemp::OnPlayerReady(ClientID id_who)
{
	switch (Phase())
	{
		case GAME_PHASE_INPROGRESS:
		{
			xrClientData*	xrCData = (xrClientData*)m_server->ID_to_client(id_who);
			game_PlayerState*	ps = get_id(id_who);

			if (ps->IsSkip()) break;
 			if (!(ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD))) break;

			bool flag = ps->testFlag(GAME_PLAYER_MP_ON_CONNECTED);
 			RespawnPlayer(id_who, true);
 
 			if (flag && LoadPlayer(ps)) return;

			if (Game().Type() == eGameIDFreeMp)
			{
				for (auto& item : spawned_items.StartItems)
				{
					SpawnItemToActor(ps->GameID, item.c_str());
				}
				// set start money
				ps->money_for_round = spawned_items.StartMoney;
			}
		} break;

	default:
		break;
	};
}

u32 old_update_alife = 0;
u32 InvBoxesSaveTimer = 0;

void game_sv_freemp::Update()
{
 	inherited::Update();
 
	OPTICK_EVENT("game_sv_freemp::update");

	if (Phase() != GAME_PHASE_INPROGRESS) { OnRoundStart();		return; }
 	if (!Level().game)		return;
 
 	if (tasks_in_update.size())
	{
		for (auto& T : tasks_in_update)
		{
			Msg("Spawning Item: %s at {%f, %f, %f}", *T.name, VPUSH( T.position) );
			this->SpawnItemToPos(*T.name, T.position, T.direction);
		}
		tasks_in_update.clear();
	}

	// Update Alife

	{
		OPTICK_EVENT("game_sv_freemp::update alife");
		UpdateAlifeData();
	}
	

	{
		OPTICK_EVENT("game_sv_freemp::update save");

		// Send netwroking Packets to AlifeObjects 
		if (Device.dwTimeGlobal >= old_update_alife)
		{
			old_update_alife = Device.dwTimeGlobal + 5000;
			for (auto PlayerID : Game().players)
				SavePlayer(PlayerID.second);
		}

		// Save neworking Packets
		if (Device.dwTimeGlobal >= InvBoxesSaveTimer)
		{

			InvBoxesSaveTimer = Device.dwTimeGlobal + 5000;

			for (const auto& SBox : ServerInventoryBoxes)
			{
				CSE_Abstract* AbstractBox = SBox.second.E;
				CSE_ALifeInventoryBox* CSEBox = smart_cast<CSE_ALifeInventoryBox*>(AbstractBox);

				if (!SBox.second.BeLoaded)
				{
					load_inventoryBox(CSEBox);
					ServerInventoryBoxes[SBox.first].BeLoaded = true;
				}
				else
				{
					if (SBox.second.NeedToSave)
						save_inventoryBox(CSEBox);
				}
			}
		}
	}

}

BOOL game_sv_freemp::OnTouch(u16 eid_who, u16 eid_what, BOOL bForced)
{
	CSE_ActorMP *	e_who = smart_cast<CSE_ActorMP*>(m_server->ID_to_entity(eid_who));
	if (!e_who)		return TRUE;
 	CSE_Abstract *	e_entity = m_server->ID_to_entity(eid_what);
	if (!e_entity)	return FALSE;
	return TRUE;
}
