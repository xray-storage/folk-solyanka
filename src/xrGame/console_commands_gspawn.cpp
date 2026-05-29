#include "stdafx.h"
#include "../xrEngine/xr_ioconsole.h"
#include "../xrEngine/xr_ioc_cmd.h"
#include "Level.h"
#include "game_sv_mp.h"
#include "game_sv_freemp.h"
#include "HUDManager.h"
#include "InventoryBox.h" 
#include "InventoryOwner.h"

extern char const* exclude_raid_from_args(LPCSTR args, LPSTR dest, size_t dest_size);


/**
	G_Spawns classes
**/

bool PositionRQ(Fvector& madPos)
{
	Fvector3 pos, dir;
	float range;
	pos.set(Device.vCameraPosition);
	dir.set(Device.vCameraDirection);

	collide::rq_result& RQ = HUD().GetCurrentRayQuery();
 
	if (RQ.O)		return false;

	range = RQ.range;
	dir.normalize();
	madPos.mad(pos, dir, range);
	
	return true;
}


class CCC_SpawnToInventory : public IConsole_Command {
public:
	CCC_SpawnToInventory(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR arguments)
	{
		if (!g_pGameLevel || !Level().Server) return;

		game_sv_mp* srv = smart_cast<game_sv_mp*>(Level().Server->game);
		if (!srv) return;

		ClientID client_id(0);
		u32 tmp_client_id;
		string256 section;
		u32 counts;


		string1024 buff;
		exclude_raid_from_args(arguments, buff, sizeof(buff));

		if (sscanf_s(buff, "%u %s %u", &tmp_client_id, &section, sizeof(section), &counts) != 3)
		{
			Msg("! ERROR: bad command parameters.");
			Msg("Spawn item to player. Format: \"sv_spawn_to_player_inv <player session id> <item section> <counts>\"");
			return;
		}

		client_id.set(tmp_client_id);

		xrClientData* CL = static_cast<xrClientData*>(Level().Server->GetClientByID(client_id));

		if (counts > 10)
			counts = 10;

		if (pSettings->section_exist(section))
			for (u32 i = 0; i < counts; i++)
			{
				if (CL && CL->owner)
				{
					srv->SpawnItem(section, CL->owner->ID);
				}
				else
				{
					Msg("! Can't spawn item to client %u", client_id.value());
				}
			}
	}
	virtual void		Save(IWriter* F) {};
};

class CCC_SpawnToObjWithId : public IConsole_Command {
public:
	CCC_SpawnToObjWithId(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR arguments)
	{
		if (!g_pGameLevel || !Level().Server) return;

		game_sv_mp* srv = smart_cast<game_sv_mp*>(Level().Server->game);
		if (!srv) return;

		u16 tmp_id;
		string256 section;
		u32 counts = 1;

		string1024 buff;
		exclude_raid_from_args(arguments, buff, sizeof(buff));

		if (sscanf_s(buff, "%u %s %u", &tmp_id, &section, &counts) != 3)
		{
			Msg("! ERROR: bad command parameters.");
			Msg("Spawn item by ID. Format: \"sv_spawn_to_obj_with_id <player id> <item section> <counts>\"");
			return;
		}

		if (!pSettings->section_exist(section))
		{
			return;
		}

		if (counts > 10)
			counts = 10;

		if (Level().Objects.net_Find(tmp_id))
		{
			for (int i = 0; i < counts; i++)
				srv->SpawnItem(section, tmp_id);
		}
		else
		{
			Msg("! Can't spawn item to parent %u", tmp_id);
		}
	}
	virtual void		Save(IWriter* F) {};
};
 
class CCC_SpawnOnPosition : public IConsole_Command {
public:
	CCC_SpawnOnPosition(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR arguments)
	{
		if (!g_pGameLevel || !Level().Server) return;

		game_sv_freemp* srv = smart_cast<game_sv_freemp*>(Level().Server->game);
		if (!srv) return;

		string256 section;
		Fvector3 vec;
		u32 counts;
 
		string1024 buff;
		exclude_raid_from_args(arguments, buff, sizeof(buff));

		u32 raid = sscanf_s(buff, "%s %u %f %f %f", &section, sizeof(section), &counts, &vec.x, &vec.y, &vec.z);

		if (raid != 5)
		{
			Msg("! ERROR: bad command parameters.");
			Msg("Spawn object. Format: \"sv_spawn_on_position <item section> <counts> <position>\"");
			return;
		}

		if (counts > 50)
		{
			counts = 50;
		}

		if (pSettings->section_exist(section))
		for (auto I = 0; I < counts; I++)
			srv->SpawnItemToPos(section, vec, Fvector().set(0,0,0) );

	}
	virtual void		Save(IWriter* F) {};
};

class CCC_GSpawn : public IConsole_Command {
public:
	CCC_GSpawn(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR arguments)
	{
		Fvector madPos;
		if (!PositionRQ(madPos)) return;

		string256 section;
		u32 counts;

		string1024 buff;
		exclude_raid_from_args(arguments, buff, sizeof(buff));
		sscanf_s(buff, "%s %u", &section, sizeof(section), &counts);

		if (!pSettings->section_exist(section))
		{
			Msg("Cant Find section [%s]", section);
			return;
		}

		if (counts > 50)
			counts = 50;

		Msg("Spawn: %s, Size: %u", section, counts);

		NET_Packet		P;
		P.w_begin(M_REMOTE_CONTROL_CMD);
		string128 str;
		xr_sprintf(str, "sv_spawn_on_position %s %u %f %f %f", section, counts, madPos.x, madPos.y, madPos.z);
		Msg("command %s", str);

		P.w_stringZ(str);
		Level().Send(P, net_flags(TRUE, TRUE));

	}

	virtual void		Save(IWriter* F) {};

	virtual void	fill_tips(vecTips& tips, u32 mode)
	{
		for (auto sect : pSettings->sections())
		{
			if ((sect->line_exist("description")
				&& !sect->line_exist("value")
				&& !sect->line_exist("scheme_index")
				&& !sect->line_exist("ignore_spawn")
				)
				|| sect->line_exist("species") || sect->line_exist("script_binding")
				)
				tips.push_back(sect->Name);
		}
	}
};
 

class CCC_GSpawnToInventorySelf : public IConsole_Command {
public:
	CCC_GSpawnToInventorySelf(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR arguments)
	{

		string256 section;
		u32 counts;

		string1024 buff;
		exclude_raid_from_args(arguments, buff, sizeof(buff));
		sscanf_s(buff, "%s %u", &section, sizeof(section), &counts);

		if (!pSettings->section_exist(section))
		{
			Msg("Cant Find section [%s]", section);
			return;
		}

		if (counts > 10)
			counts = 1;

		NET_Packet		P;
		P.w_begin(M_REMOTE_CONTROL_CMD);
		string128 str;
		xr_sprintf(str, "sv_spawn_to_player_inv %u %s %u", Game().local_svdpnid.value(), section, counts);
		Msg("command %s", str);
		P.w_stringZ(str);
		Level().Send(P, net_flags(TRUE, TRUE));

	}

	virtual void		Save(IWriter* F) {};

	virtual void	fill_tips(vecTips& tips, u32 mode)
	{
		for (auto sect : pSettings->sections())
		{
			if (sect->line_exist("description")
				&& !sect->line_exist("value")
				&& !sect->line_exist("scheme_index")
				&& !sect->line_exist("ignore_spawn")
				&& !sect->line_exist("parent_section")
				)
				tips.push_back(sect->Name);

			//if (sect->line_exist("parent_section"))
			//{
			//	LPCSTR name = pSettings->r_string(sect->Name, "parent_section");
			//	if (xr_strcmp(name, sect->Name) == 0 )
			//	{
			//		tips.push_back(sect->Name);
			//	}
			//}
		}
	}
};
 
class CCC_GSpawnToInventory : public IConsole_Command {
public:
	CCC_GSpawnToInventory(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR arguments)
	{
		collide::rq_result& RQ = HUD().GetCurrentRayQuery();

		CInventoryOwner* invOwner = smart_cast<CInventoryOwner*>(RQ.O);
		CInventoryBox* invBox = smart_cast<CInventoryBox*>(RQ.O);

		string256 section;
		u32 counts;

		string1024 buff;
		exclude_raid_from_args(arguments, buff, sizeof(buff));
		sscanf_s(buff, "%s %u", &section, sizeof(section), &counts);

		if (!pSettings->section_exist(section))
		{
			Msg("Cant find section [%s]", section);
			return;
		}

		if (counts > 10)
			counts = 1;

		if (RQ.O && (invOwner || invBox))
		{
			NET_Packet		P;
			P.w_begin(M_REMOTE_CONTROL_CMD);
			string128 str;
			xr_sprintf(str, "sv_spawn_to_obj_with_id %hu %s %u", RQ.O->ID(), section, counts);
			P.w_stringZ(str);
			Level().Send(P, net_flags(TRUE, TRUE));
			return;
		}

	}

	virtual void		Save(IWriter* F) {};

	virtual void	fill_tips(vecTips& tips, u32 mode)
	{
		for (auto sect : pSettings->sections())
		{
			if (sect->line_exist("description")
				&& !sect->line_exist("value")
				&& !sect->line_exist("scheme_index")
				&& !sect->line_exist("ignore_spawn")
				)
				tips.push_back(sect->Name);


		}
	}
};

class CCC_GSpawnSquads : public IConsole_Command {
public:
	CCC_GSpawnSquads(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR ARGS)
	{
  		if (OnClient())
		{
			 
  			if (!pSettings->section_exist(ARGS))
			{
				Msg("Cant find section [%s]", ARGS);
				return;
			}
			Fvector madPos;
			if (!PositionRQ(madPos)) return;			 

			NET_Packet		P;
			P.w_begin(M_REMOTE_CONTROL_CMD);
			string128 str;
			xr_sprintf(str, "g_spawn_squad %s %f %f %f", ARGS, madPos.x, madPos.y, madPos.z);
			P.w_stringZ(str);
			Level().Send(P, net_flags(TRUE, TRUE));
		}

		if (OnServer())
		{
			Fvector pos;

			string1024 tmp, spawn_section;
			exclude_raid_from_args(ARGS, tmp, sizeof(tmp));
 

			if ( sscanf_s(tmp, "%s %f %f %f", &spawn_section, sizeof(spawn_section), &pos.x, &pos.y, &pos.z) != 4)
			{
				Msg("Command Arguments {spawn_section, x, y, z} ");
				return; 
			}

			game_sv_freemp* freemp = smart_cast<game_sv_freemp*>(Level().Server->game);
			if (freemp)
			{
 				freemp->SpawnItemToPos(spawn_section, pos, Fvector().set(0, 0,0 ));
			}

		}

	}

	virtual void		Save(IWriter* F) {};

	virtual void	fill_tips(vecTips& tips, u32 mode)
	{
		for (auto sect : pSettings->sections())
		{
			if (sect->line_exist("faction")	&& sect->line_exist("npc_random") )
				tips.push_back(sect->Name);
		}
	}
};

int MAX_DISTANCE = 8;

class CCC_GSpawn32x : public IConsole_Command {
public:
	CCC_GSpawn32x(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR arguments)
	{
 		if (OnServer())
		{
			string512 newargs;
			exclude_raid_from_args(arguments, newargs, sizeof(newargs));
		
			string128 section;
			u32 Distance = 1;
			Fvector madPos;
			sscanf_s(newargs, "%s %u %f %f %f", &section, sizeof(section), &Distance, &madPos.x, &madPos.y, &madPos.z);

			if (!pSettings->section_exist(section)) return; 
			if (!g_pGameLevel || !Level().Server) return;

			game_sv_freemp* srv = smart_cast<game_sv_freemp*>(Level().Server->game);
			if (!srv) return;
	
	
 			for (auto i = 0; i < 32; i++)
			{
				int MAX_D = Distance;
				madPos.x += Random.randF(-MAX_D, MAX_D);
				madPos.z += Random.randF(-MAX_D, MAX_D);
				srv->SpawnItemToPos(section, madPos, Fvector().set(0, 0,0 ));
			}
		}
		else
		{
			Fvector madPos;
			if (!PositionRQ(madPos)) return;

			NET_Packet		P;
			P.w_begin(M_REMOTE_CONTROL_CMD);
			string128 str;
			xr_sprintf(str, "g_spawn_random %s %u %f %f %f", arguments, MAX_DISTANCE, madPos.x, madPos.y, madPos.z);
			P.w_stringZ(str);
			Level().Send(P, net_flags(TRUE, TRUE));
 		}
	}
	virtual void		Save(IWriter* F) {};

	virtual void	fill_tips(vecTips& tips, u32 mode)
	{
  		for (auto sect : pSettings->sections())
		{
			if ((sect->line_exist("description")
				&& !sect->line_exist("value")
				&& !sect->line_exist("scheme_index")
				&& !sect->line_exist("ignore_spawn")
				)
				|| sect->line_exist("species") || sect->line_exist("script_binding")
				)
				tips.push_back(sect->Name);
		}
 	}
};

#include "game_cl_freemp.h"
#include "PlacingManager.h"
class CCC_ActivatePlacing : public IConsole_Command
{
public:
	CCC_ActivatePlacing(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = false; };

	virtual void		Execute(LPCSTR arguments)
	{
		game_cl_freemp* fmp = smart_cast<game_cl_freemp*>(Level().game);
		if (fmp)
		{
			fmp->place_manager->CreateObjectForPlacing(arguments);
		}
	}

	virtual void	fill_tips(vecTips& tips, u32 mode)
	{
		for (auto sect : pSettings->sections())
		{
			if (sect->line_exist("visual") && sect->line_exist("script_binding"))
			{
				auto L = pSettings->r_string(sect->Name, "script_binding");
				if (strstr(L, "bind_physic_object"))
				{
					tips.push_back(sect->Name);
				}
			}
 				
		}
	}
};

class CCC_DeactivatePlacing : public IConsole_Command
{
public:
	CCC_DeactivatePlacing(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR arguments)
	{
		game_cl_freemp* fmp = smart_cast<game_cl_freemp*>(Level().game);
		if (fmp)
 			fmp->place_manager->DeletePlacable();
 	}
};


// Безопастно из любого потока  !
void SpawnTestNPC(Fvector madPos, float Randomize)
{
	if (!Level().Server) return;
 	
	auto SpawnSquad = [](Fvector madPos, shared_str section)
	{		
		if (!g_pGameLevel || !Level().Server) return;

		game_sv_freemp* srv = smart_cast<game_sv_freemp*>(Level().Server->game);
		if (!srv) return;

		if (!pSettings->section_exist(section)) return;

		for (auto i = 0; i < 32; i++)
		{
			int Randomize = 8;
			madPos.x += Random.randF(-Randomize, Randomize);
			madPos.z += Random.randF(-Randomize, Randomize);
			srv->SpawnItemToPos(*section, madPos, Fvector().set(0, 0, 0));
			Msg("Spawn Squad: %s at pos[%f, %f, %f]", *section, VPUSH( madPos) );
		}
	};
   
	game_sv_freemp* srv = smart_cast<game_sv_freemp*>(Level().Server->game);
	if (!srv) return;
	 
	for (auto i = 0; i < 32; i++)
	{
 		Fvector pos_new = madPos;

		pos_new.x += Random.randF(-Randomize, Randomize);
		pos_new.z += Random.randF(-Randomize, Randomize);

		srv->tasks_in_update.push_back(game_sv_freemp::TaskSpawn{ shared_str("sim_default_duty_3"), pos_new, Fvector().set(0,0,0) });
		srv->tasks_in_update.push_back(game_sv_freemp::TaskSpawn{ shared_str("sim_default_monolith_3"), pos_new, Fvector().set(0,0,0) });
		srv->tasks_in_update.push_back(game_sv_freemp::TaskSpawn{ shared_str("sim_default_stalker_3"), pos_new, Fvector().set(0,0,0) });
		srv->tasks_in_update.push_back(game_sv_freemp::TaskSpawn{ shared_str("sim_default_bandit_2"), pos_new, Fvector().set(0,0,0) });
	}

}
 
void register_console_gspawn()
{
	CMD1(CCC_ActivatePlacing,			"g_place_create");
 	CMD1(CCC_DeactivatePlacing,			"g_place_delete");

	// SV PROCESING
	CMD1(CCC_SpawnToInventory,			"sv_spawn_to_player_inv");
	CMD1(CCC_SpawnToObjWithId,			"sv_spawn_to_obj_with_id");
	CMD1(CCC_SpawnOnPosition,			"sv_spawn_on_position");
	
	// CL PROCESING
	CMD1(CCC_GSpawn,					"g_spawn");
	CMD1(CCC_GSpawnToInventorySelf,		"g_spawn_to_self_inv");
	CMD1(CCC_GSpawnToInventory,			"g_spawn_to_inv");

	// Spawn Squads
	CMD1(CCC_GSpawnSquads,				"g_spawn_squad");
	CMD1(CCC_GSpawn32x,					"g_spawn_random");
	CMD4(CCC_Integer,					"g_spawn_random_dis", &MAX_DISTANCE, 1, 256);
}