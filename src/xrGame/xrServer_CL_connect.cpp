#include "stdafx.h"
#include "xrserver.h"
#include "xrmessages.h"
#include "Level.h"

static shared_str ReadSectionLine(CInifile* f, const char* section, const char* line_name)
{
	shared_str result;
	if (!f || !section || !line_name) return result;
	if (!f->section_exist(section)) return result;
	const auto& section_data = f->r_section(section);
	for (const auto& line : section_data.Data)
	{
		if (!strcmp(line.first.c_str(), line_name))
		{
			result = line.second;
			break;
		}
	}
	return result;
}

static bool IsSectionBanned(CInifile* f, const char* section)
{
	shared_str val = ReadSectionLine(f, section, "banned");
	return val.size() > 0 && !_stricmp(val.c_str(), "true");
}

static shared_str FindBannedByHWID(CInifile* f, const char* hwid)
{
	shared_str result;
	if (!f || !hwid || hwid[0] == '\0') return result;

	const auto& all_sections = f->sections();
	for (auto* sect : all_sections)
	{
		if (!sect) continue;
		bool banned = false;
		shared_str stored_hwid;
		for (const auto& line : sect->Data)
		{
			if (!strcmp(line.first.c_str(), "banned") && !_stricmp(line.second.c_str(), "true"))
				banned = true;
			else if (!strcmp(line.first.c_str(), "hwid"))
				stored_hwid = line.second;
		}
		if (banned && stored_hwid.size() > 0 && !strcmp(stored_hwid.c_str(), hwid))
		{
			result = sect->Name;
			return result;
		}
	}
	return result;
}

static void SafeWriteLine(CInifile* f, const char* section, const char* line, const char* value)
{
	if (!f || !section || !line || !value) return;
	if (f->section_exist(section) && f->line_exist(section, line))
		f->remove_line(section, line);
	f->w_string(section, line, value);
}

void xrServer::OnCL_Connected		(IClient* _CL)
{
	xrClientData*	CL				= (xrClientData*)_CL;
	CL->net_Accepted = TRUE;

	Export_game_type(CL);
	Perform_game_export();
	SendConnectionData(CL);

	VERIFY2(CL->ps, "Player state not created");
	if (!CL->ps)
	{
		Msg("! ERROR: Player state not created - incorect message sequence!");
		return;
	}

	game->OnPlayerConnect(CL->ID);	
}

void	xrServer::SendConnectResult(IClient* CL, u8 res, u8 res1, char* ResultStr)
{
	NET_Packet	P;
	P.w_begin	(M_CLIENT_CONNECT_RESULT);
	P.w_u8		(res);
	P.w_u8		(res1);
	P.w_stringZ	(ResultStr);
	P.w_clientID(CL->ID);

	if (SV_Client && SV_Client == CL)
		P.w_u8(1);
	else
		P.w_u8(0);
	P.w_stringZ(Level().m_caServerOptions);
	
	SendTo		(CL->ID, P);

	if (!res)			//need disconnect 
	{
#ifdef MP_LOGGING
		Msg("* Server disconnecting client, resaon: %s", ResultStr);
#endif
 		DisconnectClient		(CL, ResultStr);
	}	
};

void xrServer::SendProfileCreationError(IClient* CL, char const * reason)
{
	VERIFY					(CL);
	
	NET_Packet	P;
	P.w_begin				(M_CLIENT_CONNECT_RESULT);
	P.w_u8					(0);
	P.w_u8					(ecr_profile_error);
	P.w_stringZ				(reason);
	P.w_clientID			(CL->ID);
	SendTo					(CL->ID, P);
	if (CL != GetServerClient())
	{
 		DisconnectClient		(CL, reason);
	}
}

//this method response for client validation on connect state (CLevel::net_start_client2)
//the first validation is CDKEY, then gamedata checksum (NeedToCheckClient_BuildVersion), then 
//banned or not...
//WARNING ! if you will change this method see M_AUTH_CHALLENGE event handler
 

BOOL	g_SV_Disable_Auth_Check = FALSE;
 
#include "../jsonxx/jsonxx.h"
using namespace jsonxx;
 
void xrServer::OnBuildVersionRespond(IClient* CL, NET_Packet& P)
{
	u16 Type;
	P.r_begin(Type);

	u64 _our = FS.auth_get();
	u64 _him = P.r_u64();
	if (_our != _him)
	{
		SendConnectResult(CL, 0, ecr_data_verification_failed, "Your Version of Game is Missmatch !");
		return;
	}

	// se7kills: Устарело !  Говнокод Нужно уберать отсда  
 	// Нужен отдельный файл проверки на регу и регистрация !
	shared_str login ;
	P.r_stringZ(login);
	shared_str password;
	P.r_stringZ(password);

	// Read HWID if present (new clients only — backward compat via r_eof check)
	if (!P.r_eof())
	{
		shared_str hwid;
		P.r_stringZ(hwid);
		CL->hwid = hwid;
	}

	Msg("Connected User : %s, Password: %s | HWID: %s", *login, *password, *CL->hwid ? *CL->hwid : "none");

	// ===== Step 1: Parse players.json to get user data (including nick) =====
	Object jsonObj;
	bool finded = false;
	std::string nick = { 0 };
	int admin = 0;
	int leader = 0;
	if (FS.path_exist("$mp_saves$"))
	{
		string_path path_xray;
 		FS.update_path(path_xray, "$mp_saves$", "players.json");

		IReader* reading = FS.r_open(path_xray);
		if (reading)
		{
			xr_string json_text;
			reading->r_string_json(json_text);
			jsonObj.parse(json_text.c_str());
		}
		FS.r_close(reading);

		if (jsonObj.has<Array>("USERS"))
		{
			Array users = jsonObj.get<Array>("USERS");

			for (int i = 0; i < users.size(); i++)
			{
				Object name = users.get<Object>(i);
				std::string name_login = { 0 };
				std::string name_password = { 0 };

				if (name.has<String>("login:"))
					name_login = name.get<String>("login:");

				if (name.has<String>("password:"))
					name_password = name.get<String>("password:");

				if (!std::strcmp(name_login.c_str(), login.c_str()))
				{
					if (!std::strcmp(name_password.c_str(), password.c_str()))
					{
						finded = true;

						if (name.has<Number>("admin:"))
							admin = name.get<Number>("admin:");
						if (name.has<String>("nick:"))
							nick = name.get<String>("nick:");
						if (name.has<Number>("leader:"))
							leader = name.get<Number>("leader:");
					}
				}
			}
		}
	}

	// ===== Step 2: Check bans in logins.ltx (single source of truth) =====
	string_path path_xray; // logins
	FS.update_path(path_xray, "$mp_saves_logins$", "logins.ltx"); // logins

	CInifile* file = xr_new<CInifile>(path_xray, false, true); // read-write

	// 2a) Check ban by login
	Msg("* Ban check: checking login=[%s]", login.c_str());
	if (IsSectionBanned(file, login.c_str()))
	{
		Msg("! Player banned by login check!");
		xr_delete(file);
		SendConnectResult(CL, 0, ecr_have_been_banned, "You is Banned !");
		return;
	}

	// 2b) Check ban by nick (for non-FreeMp games)
	if (!nick.empty())
	{
		Msg("* Ban check: also checking nick=[%s]", nick.c_str());
		if (IsSectionBanned(file, nick.c_str()))
		{
			Msg("! Player banned by nick check!");
			xr_delete(file);
			SendConnectResult(CL, 0, ecr_have_been_banned, "You is Banned !");
			return;
		}
	}

	// 2c) Check HWID ban by scanning ALL users in logins.ltx
	// If ANY banned user has the same HWID, ban this user too
	if (CL->hwid.size() > 0)
	{
		Msg("* Ban check: checking HWID=[%s]", *CL->hwid);
		shared_str banned_login = FindBannedByHWID(file, *CL->hwid);
		if (banned_login.size() > 0)
		{
			Msg("! Player HWID matches banned user [%s]!", banned_login.c_str());
			xr_delete(file);
			SendConnectResult(CL, 0, ecr_have_been_banned, "You is Banned !");
			return;
		}
	}
	else
	{
		Msg("* Ban check: HWID is empty!");
	}

	xr_delete(file);

	if (CL->flags.bLocal && !g_dedicated_server)
	{
		SendConnectResult(CL, 0, ecr_data_verification_failed, "Cannot start game from client !");
		return;
	}

    if (!finded && !CL->flags.bLocal)
	{
 		SendConnectResult( CL, 0, ecr_data_verification_failed, "Incorrect user login, or pass !" );
	}
	else
	{
		// 2d) Auth succeeded — store/update HWID under this user's login for future HWID-ban detection
		// (This ensures users registered before HWID system get their HWID recorded on next successful login)
		if (CL->hwid.size() > 0)
		{
			CInifile* save_file = xr_new<CInifile>(path_xray, false, true);
			shared_str existing_hwid = ReadSectionLine(save_file, login.c_str(), "hwid");
			if (existing_hwid.size() == 0 || strcmp(existing_hwid.c_str(), *CL->hwid) != 0)
			{
				SafeWriteLine(save_file, login.c_str(), "hwid", *CL->hwid);
				save_file->save_as(path_xray);
				Msg("* Stored HWID for login=[%s]", login.c_str());
			}
			xr_delete(save_file);
		}

		bool bAccessUser = false;
		string512 res_check;
		xrClientData* data = ID_to_client(CL->ID);
		
		if (data->ps)
		{
			if (game->Type() == eGameIDFreeMp)
				data->ps->setPlayerName(login.c_str());
			else 
				data->ps->setPlayerName(nick.c_str());

			data->ps->setPlayerLogin(login.c_str());
			data->ps->setPlayerPassword(password.c_str());
 			data->ps->setPlayerSaveName(login.c_str());
			
			if (admin == 1)
			{
				//admin 
				data->SetAdminRights(TRUE);
				data->ps->setFlag(GAME_PLAYER_HAS_ADMIN_RIGHTS);
				Msg("# User [%s] logged as remote administrator.", login.c_str());
			}

			if (leader == 1)
			{
				Msg("~ User [%s] logged as leader.", login.c_str());
			}

			game->signal_Syncronize();
		}
			
		// Все впорядке заходим
		RequestClientDigest(CL);
	}
};
 
void xrServer::RequestClientDigest(IClient* CL)
{
	if (IsGameTypeSingle() || (CL == GetServerClient()))
	{
		// Отсылаем что все впорядке
		CL->flags.bVerified = TRUE;
		SendConnectResult(CL, 1, 0, "All Ok");
		return;
	}

	GetPooledState((xrClientData*)CL);

	// Отсылаем что все впорядке
	CL->flags.bVerified = TRUE;
	SendConnectResult(CL, 1, 0, "All Ok");
}



void xrServer::SendConfigFinished(ClientID const& clientId)
{
	NET_Packet	P;
	P.w_begin(M_SV_CONFIG_FINISHED);
	SendTo(clientId, P, net_flags(TRUE, TRUE));
}
