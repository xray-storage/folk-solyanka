#include "stdafx.h"
#include "../xrEngine/XR_IOConsole.h"
#include "../xrEngine/xr_ioc_cmd.h"

//jsonxx
#include "Level.h"


#include "../jsonxx/jsonxx.h"
#include "game_sv_freemp.h"

using namespace jsonxx;
//jsonxx

extern std::unordered_map<u16, shared_str> leaders_used;

#include "../xrEngine/AccountData.h"

void get_players_state(xr_vector<GamePLayerStateInfo>& data_vector)
{
	if (Level().game)
	{
		for (auto& PL : Level().game->players)
		{
			auto cl = PL.first;
			auto ps = PL.second;
			
			GamePLayerStateInfo data;

			data.GameID				= ps->GameID;
			data.is_leader			= ps->is_leader;
			data.is_speaking		= ps->is_speaking;
			data.MPSquadID			= ps->MPSquadID;
			data.Money				= ps->money_for_round;
			xr_strcpy( data.m_player_id, * ps->m_player_ip);
			xr_strcpy(data.m_player_name, *ps->m_player_name);
			xr_strcpy(data.m_player_login, *ps->m_player_login);
			xr_strcpy(data.m_player_password, *ps->m_player_password);

 			data.team				= ps->team;
			data.team_leading		= ps->team_leading;
			data.isDead = ps->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD);		
			data.isReady = ps->testFlag(GAME_PLAYER_FLAG_READY);
			

 
			auto O = Level().Objects.net_Find(data.GameID);

 			if (O != nullptr)
			{
				data.pos = O->Position();
				xr_strcpy( data.GameID_RealSection, *O->cNameSect() );
			}

			data_vector.push_back(data);
		}
	}
}

void get_accounts(xr_vector<AccountData>& data_vector)
{
 	Object JsonTable;

	string_path path_xray;
	FS.update_path(path_xray, "$mp_saves$", "players.json");
	FS.rescan_path(path_xray, false);

 	IReader* reading = FS.r_open(path_xray);
	if (reading)
	{
 		xr_string json_text;
 		reading->r_string_json(json_text);
		JsonTable.parse(json_text.c_str());
 	}
	FS.r_close(reading);

	if (JsonTable.has<Array>("USERS"))
	{
 		for (auto& Value : JsonTable.get<Array>("USERS").values())
		{
			if (Value->is<Object>())
			{
				auto& AccountJson = Value->get<Object>();
 				AccountData data;

				if (AccountJson.has<String>("login:"))
					xr_strcpy(data.login, AccountJson.get<String>("login:").c_str());
  				if (AccountJson.has<String>("password:"))	
					xr_strcpy( data.password, AccountJson.get<String>("password:").c_str() );
				if (AccountJson.has<Boolean>("admin:"))		data.admin	  = AccountJson.get<Boolean>("admin:");
				if (AccountJson.has<Number>("team:"))		data.Team	  = AccountJson.get<Number>("team:");
				if (AccountJson.has<Number>("leader:"))		data.Leader	  = AccountJson.get<Number>("leader:");

				data_vector.push_back(data);
			}
		}
	}
}

void RegisterAccount(LPCSTR login, LPCSTR password, int admin, int leader = 0, u8 team = u8(-1))
{

 	if (FS.path_exist("$mp_saves$"))
	{
		Object JsonTable;
 
		string_path path_xray;
		FS.update_path(path_xray, "$mp_saves$", "players.json");
		FS.rescan_path(path_xray, false);

		IReader* reading = FS.r_open(path_xray);
		if (reading)
		{
			xr_string json_text;
			reading->r_string_json(json_text);
			JsonTable.parse(json_text.c_str());
		}
		FS.r_close(reading);

		bool has_users = JsonTable.has<Array>("USERS");

		if (has_users)
		{
			for (int i = 0; i != JsonTable.get<Array>("USERS").size(); i++)
			{
				bool find = JsonTable.get<Array>("USERS").get<Object>(i).has<String>("login:");
				if (find)
				{
					std::string login_cmp = JsonTable.get<Array>("USERS").get<Object>(i).get<String>("login:");
					bool compere = xr_strcmp(shared_str(login_cmp.c_str()), shared_str(login));

					if (!compere)
					{
						Msg("--- Логин [%s] Занят укажите другой", login);
						return;
					}
				}
			}
		}

		Array array_table;
 		Object tab;

		u32 rand = Random.randI(1, 10000);

		tab << "login:" << Value(login);
		tab << "password:" << Value(password);
		tab << "admin:" << Number(admin);
		if (leader && team != u8(-1))
		{
			game_sv_freemp* sv_game = smart_cast<game_sv_freemp*>(Level().Server->game);

			if (sv_game && leaders_used.find(team) == leaders_used.end())
			{
				string_path leaders_path;
				FS.update_path(leaders_path, "$mp_saves$", "leaders.ltx");

				if (!FS.exist(leaders_path))
				{
					IWriter* W = FS.w_open(leaders_path);
					if (W)
 						W->w_string("[leaders]");
 					FS.w_close(W);
				}

				CInifile* leaders_file = xr_new<CInifile>(leaders_path, false, true);

				if (leaders_file && leaders_file->section_exist("leaders"))
				{
					std::string team_str = std::to_string(team);
					leaders_file->w_string("leaders", team_str.c_str(), login);
					tab << "leader:" << Number(leader);
					tab << "team_leading:" << Number(team);
					leaders_used[team] = login;
				}

				xr_delete(leaders_file);
			}
		}

		if (has_users)
		{
			JsonTable.get<Array>("USERS") << tab;
		}
		else
		{
			array_table << tab;
			JsonTable << "USERS" << array_table;
		}

		Msg("--- Игрок удачно зарегистрирован значение", login);

		IWriter* W = FS.w_open(path_xray);
		if (W) W->w_string(JsonTable.json().c_str());
		FS.w_close(W);
	}
}


/*
	Register Accounts
*/
char const* exclude_raid_from_args(LPCSTR args, LPSTR dest, size_t dest_size);

class CCC_AdmRegister : public IConsole_Command 
{
public:
	CCC_AdmRegister(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void Execute(LPCSTR args)
	{
		if (OnServer())
		{
			string128 login;
			string128 password;
			int admin;

			if (sscanf_s(args, "%s %s %u", &login, sizeof(login), &password, sizeof(password), &admin) != 3)
			{
				Msg("* Не очень удачные параметры переданы!");

				return;
			}

			// Msg("LoginRegister [%s]", login);
			// Msg("PasswordRegister [%s]", password);
			// Msg("admin [%d]", admin);

			RegisterAccount(login, password, admin);
		}
	}
};

class CCC_AdmRegisterAsLead : public IConsole_Command
{
public:
	CCC_AdmRegisterAsLead(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void Execute(LPCSTR args)
	{
		if (OnServer())
		{
			string128 login;
			string128 password;
			int admin, leader, team;

			if (sscanf_s(args, "%s %s %u %u %u", &login, sizeof(login), &password, sizeof(password), &admin, &leader, &team) != 5)
			{
				Msg("* Не очень удачные параметры переданы!");

				return;
			}

			// Msg("LoginRegister [%s]", login);
			// Msg("PasswordRegister [%s]", password);
			// Msg("admin [%d]", admin);
			// Msg("leader [%d]", leader);
			// Msg("team to lead [%d]", team);
 
			RegisterAccount(login, password, admin, leader, static_cast<u8>(team));
		}
	}
};

jsonxx::Object RemoveKeys(Object& tab)
{
	Object newTab;
	for (auto& [key, value] : tab.kv_map())
	{
		if (key == "leader:" || key == "team_leading:") continue;

        switch (value->type_)
        {
			case jsonxx::Value::STRING_:
			    newTab << key << *value->string_value_;
			    break;

			case jsonxx::Value::NUMBER_:
			    newTab << key << value->number_value_;
			    break;

			case jsonxx::Value::BOOL_:
			    newTab << key << value->bool_value_;
			    break;

			case jsonxx::Value::ARRAY_:
			    newTab << key << *value->array_value_;
			    break;

			case jsonxx::Value::OBJECT_:
			    newTab << key << *value->object_value_;
			    break;

			case jsonxx::Value::NULL_:
			    newTab << key << jsonxx::Null();
			    break;
        }
    }

	tab.reset();

	return newTab;
}

class CCC_AdmDelateLeader : public IConsole_Command
{
public:
	CCC_AdmDelateLeader(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void Execute(LPCSTR args)
	{
		if (OnServer())
		{
			int team;

			if (sscanf_s(args, "%u", &team) != 1)
			{
				Msg("* Не очень удачные параметры переданы!");

				return;
			}

			// Msg("team to delete lead [%d]", team);
 
			if (team != u8(-1))
			{
				game_sv_freemp* sv_game = smart_cast<game_sv_freemp*>(Level().Server->game);

				if (sv_game && leaders_used.find(team) != leaders_used.end())
				{
					string_path leaders_path;
					FS.update_path(leaders_path, "$mp_saves$", "leaders.ltx");

					CInifile* leaders_file = xr_new<CInifile>(leaders_path, false, true);

					if (leaders_file && leaders_file->section_exist("leaders"))
					{
						std::string team_str = std::to_string(team);
						shared_str login = leaders_used[static_cast<u16>(team)];
						leaders_file->remove_line("leaders", team_str.c_str());

						for (const auto& pl : Game().players)
						{
							if (xr_strcmp(pl.second->getPlayerLogin(), login.c_str()) == 0)
							{
								pl.second->is_leader = false;
								pl.second->team_leading = u8(-1);
								break;
							}
						}
						leaders_used.erase(static_cast<u16>(team));

						if (FS.path_exist("$mp_saves$"));
						{
							string_path path_xray;

							FS.update_path(path_xray, "$mp_saves$", "players.json");

						 
							Object JsonTable;

							IReader* reading = FS.r_open(path_xray);
							if (reading)
							{
								xr_string json_text;
								reading->r_string_json(json_text);
								JsonTable.parse(json_text.c_str());
							}
							FS.r_close(reading);
  
							Array jsonArray;
							if (JsonTable.has<Array>("USERS"))
							{
								jsonArray = JsonTable.get<Array>("USERS");
								Array newArray;
								for (int i = 0; i < jsonArray.size(); i++)
								{
									Object tab = jsonArray.get<Object>(i);

									bool tab_swap = false;
									if (tab.has<String>("login:"))
									{
										if (!xr_strcmp(tab.get<String>("login:").c_str(), login))
										{
											if (tab.has<Number>("leader:") && tab.has<Number>("team_leading:"))
											{
												tab_swap = true;
												newArray << RemoveKeys(tab);
											}
										}
									}
									if (!tab_swap)
										newArray << tab;
								}
								JsonTable.reset();
								JsonTable << "USERS" << newArray;
 
								IWriter * writer = FS.w_open(path_xray);
 								if (writer) writer->w_string(JsonTable.json().c_str());
								FS.w_close(writer);
							}
						}
						Msg("--- Лидер успешно удален!");
					}

					xr_delete(leaders_file);
				}
			}
		}
	}
};

class CCC_AdmRegisterUser : public IConsole_Command
{
public:
	CCC_AdmRegisterUser(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void Execute(LPCSTR args_temp)
	{
		if (OnServer())
		{
 			string128 login;
			string128 password;
 			string128 args;
			exclude_raid_from_args(args_temp, args, sizeof(args));
			Msg("[SV] Recived CommandsArgs: %s | Clear Args : %s", args_temp, args);
 
			int ArgsSize = sscanf_s(args, "%s %s", &login, sizeof(login), &password, sizeof(password));
 			if (ArgsSize != 2)
			{
				Msg("! command parrams : [login,password] ");
				return;
			}

			Msg("$ Successful register !");
			RegisterAccount(login, password, 0);
		}
		else
		{
	 		NET_Packet		P;
			P.w_begin(M_REMOTE_CONTROL_CMD);
			
			string128 str;
			xr_sprintf(str, "adm_register_user %s", args_temp);
			P.w_stringZ(str);
			Level().Send(P, net_flags(TRUE, TRUE));
		}
	}
};


class CCC_AdmDelateUser : public IConsole_Command {
public:
	CCC_AdmDelateUser(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void Execute(LPCSTR args)
	{
		if (OnServer())
		{
			string128 login;

			if (sscanf_s(args, "%s", &login, sizeof(login)) != 1)
			{
				Msg("Login not good format");
				return;
			}

			Object JsonTable;

			if (FS.path_exist("$mp_saves$"));
			{
				string_path path_xray;
 				FS.update_path(path_xray, "$mp_saves$", "players.json");

				IReader* reading = FS.r_open(path_xray);
				if (reading)
				{
					xr_string json_text;
					reading->r_string_json(json_text);
					JsonTable.parse(json_text.c_str());
				}
				FS.r_close(reading);


				Array jsonArray;
 				if (JsonTable.has<Array>("USERS"))
					jsonArray = JsonTable.get<Array>("USERS");

				for (int i = 0; i < jsonArray.size(); i++)
				{
					Object tab = jsonArray.get<Object>(i);

					if (tab.has<String>("login:"))
					{
						std::string login_str = tab.get<String>("login:");
						bool check = xr_strcmp(login_str.c_str(), login) == 0;
						if (!check)
							JsonTable.get<Array>("USERS").get<Object>(i).reset();
					}
				}

				IWriter* writer = FS.w_open(path_xray);
				if (writer) writer->w_string(JsonTable.json().c_str());
				FS.w_close(writer);

				for (auto pl : Game().players)
				{
					if (xr_strcmp(pl.second->getPlayerLogin(), login) == 0)
					{
						xrClientData* tmpxrclient = static_cast<xrClientData*>(Level().Server->GetClientByID(pl.first));
						Level().Server->DisconnectClient(tmpxrclient, "st_kicked_by_server");

						string_path path;
						FS.file_delete("$mp_saves_file$", login);
						break;
					}
				}
			}
		}
		else
		{
			string128 login;

			if (sscanf_s(args, "%s", &login, sizeof(login)) != 1)
			{
				Msg("Login not good format");
				return;
			}

			NET_Packet		P;
			P.w_begin(M_REMOTE_CONTROL_CMD);
			string128 str;
			xr_sprintf(str, "unreg %s", login);
			P.w_stringZ(str);
			Level().Send(P, net_flags(TRUE, TRUE));
		}
	}
};
 
/* END REG ACC*/

void register_console_registers()
{
	//ADMIN		(SE7kILLS)
	CMD1(CCC_AdmRegisterUser, "adm_register_user");
	CMD1(CCC_AdmRegister,   "register_new_acc");
	CMD1(CCC_AdmRegisterAsLead,   "register_new_acc_lead");
	CMD1(CCC_AdmDelateUser, "unregister_acc");
	CMD1(CCC_AdmDelateLeader, "adm_delete_leader");
}