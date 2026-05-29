#include "stdafx.h"
#include "ConsoleUI.h"
#include <imgui.h>
#include "../xrCore/log.h"
#include "IGame_Level.h"

#include "XR_IOConsole.h"
#include "xr_ioc_cmd.h"

#include "line_editor.h"
#include "IGame_Persistent.h"

#ifdef DEDICATED_SERVER

// Window
CAppInfo g_AppInfo;
Fvector2 DedicatedWindowSize = {1280, 825};
int windowSize[2] = {};
bool bAutoScrool;

enum class StyleTheme : bool
{
	eBlack = true,
	eRed = false
};

StyleTheme imgui_style = StyleTheme::eBlack;

// Parrams Widows
AccountUser RegisterUser;
CServerInfo m_server_info;

// Leaders
int default_community = 0; //
int default_community_to_Delete = 0; //

const char* community_names[] = { "Бандиты", "Долг", "Экологи", "Свобода", "Наемники", "Военные", "Монолит", "Чистое Небо", "Грех" };
int community_teams[] = { 1, 2, 3, 4, 5, 6, 7, 9, 10 };

extern std::unordered_map<u16, shared_str> leaders_used;


bool CheckLeaderIsFree(int& what)
{
	if (!g_pGameLevel) return false;
	if (leaders_used.find(what) == leaders_used.end())
		return true;
	return false;
}

// Main
void RenderMainUI_NextGenSpawn()
{
	auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNavFocus;
 
	if (ImGui::BeginChild("Console Menu"))
	{
 		ImGui::Checkbox("Показать Админ команды", &OnlyAdmin);	ImGui::SameLine();
		ImGui::Checkbox("Показать Спавн команды", &OnlySpawn);	ImGui::SameLine();
		ImGui::Checkbox("Показать Звуковые команды", &OnlySound);	ImGui::SameLine();
		ImGui::Checkbox("Показать Сеть команды", &OnlyNet);
 
		if (ImGui::BeginListBox("", ImVec2{1000, 768}))
		{
			for (const auto& [Name, Command] : Console->Commands)
			{
				if (auto Mask = dynamic_cast<CCC_Mask*>(Command))										 continue;
 				if (OnlyAdmin && !strstr(Name, "adm_"))													 continue;
				if (OnlySpawn && !strstr(Name, "g_spawn"))												 continue;
				if (OnlySound && !strstr(Name, "snd_"))													 continue;
				if (OnlyNet	  && !strstr(Name, "sv_") && !strstr(Name, "_net") && !strstr(Name, "net_")) continue;
 

				if (auto Float = dynamic_cast<CCC_Float*>(Command))
				{
					float test = Float->GetValue();
					float min = std::clamp(Float->min_default, -FLT_MAX / 2.0f, +FLT_MAX / 2.0f);
					float max = std::clamp(Float->max_default, -FLT_MAX / 2.0f, +FLT_MAX / 2.0f);
					if (ImGui::SliderFloat(Float->Name(), &test, min, max))
					{
						string32 String = {};
						xr_sprintf(String, "%3.5f", test);
						Float->Execute(String);
					}

					continue;
				}

				if (auto Integer = dynamic_cast<CCC_Integer*>(Command)) {
					int test = Integer->GetValue();
					if (ImGui::SliderInt(Integer->Name(), &test, Integer->min_default, Integer->max_default)) {
						string32 String = {};
						xr_sprintf(String, "%i", test);
						Integer->Execute(String);
					}

					continue;
				}
 
				if (auto Token = dynamic_cast<CCC_Token*>(Command))
				{
					int Id = (int)*Token->value;
					xr_token* tok = Token->GetToken();

					if (tok != nullptr)
					{
						const char* Value = "?";

						while (tok->name) {
							if (tok->id == Id) {
								Value = tok->name;
								break;
							}
							tok++;
						}

						if (ImGui::BeginCombo(Token->Name(), Value)) {
							int Id = (int)*Token->value;
							xr_token* tok = Token->GetToken();
							while (tok->name) {
								if (ImGui::Selectable(tok->name, tok->id == Id)) {
									Token->Execute(tok->name);
								}
								tok++;
							}
							ImGui::EndCombo();
						}
					}

					continue;
				}

				if (auto Vector = dynamic_cast<CCC_Vector3*>(Command))
				{
					auto& Val = *Vector->GetValuePtr();
					float min = std::clamp(Vector->min_default.x, -FLT_MAX / 2.0f, +FLT_MAX / 2.0f);
					float max = std::clamp(Vector->max_default.x, -FLT_MAX / 2.0f, +FLT_MAX / 2.0f);
					if (ImGui::SliderFloat3(Vector->Name(), &Val.x, min, max))
					{
						string64 str = {};
						xr_sprintf(str, sizeof(str), "(%f, %f, %f)", Val.x, Val.y, Val.z);
						Vector->Execute(str);
					}

					continue;
				}
			}
			ImGui::EndListBox();
 		}

		ImGui::EndChild();
	}
}

xr_vector<AccountData> accounts;
xr_vector<GamePLayerStateInfo> players_states;

void RenderMainUI_PlayersState()
{
	if (ImGui::BeginChild("Console Menu"))
	{
		/*
			u32 GameID;
			u8  team;
			u32 Money;
	
			// NEW 
			u32 MPSquadID;
			bool is_speaking;
			bool is_leader;
			bool team_leading;
  
			shared_str m_player_id;
			shared_str m_player_name;
			shared_str m_player_login;
			shared_str m_player_save;
			shared_str m_player_password;
		*/


		if (ImGui::BeginTable("#PlayerState", 7, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
		{
			ImGui::TableSetupColumn("Player");
			ImGui::TableSetupColumn("Login");
			ImGui::TableSetupColumn("Save");
			ImGui::TableSetupColumn("GameID");
			ImGui::TableSetupColumn("GameID_Section");
			ImGui::TableSetupColumn("Money");
			ImGui::TableSetupColumn("team");


			ImGui::TableHeadersRow();

			for (auto& k : players_states)
			{
				ImGui::TableNextRow();
				ImGui::TableNextColumn(); ImGui::Text("%s", k.m_player_name);
				ImGui::TableNextColumn(); ImGui::Text("%s", k.m_player_login);
				ImGui::TableNextColumn(); ImGui::Text("%s", k.m_player_save);
				ImGui::TableNextColumn(); ImGui::Text("%u", k.GameID);
				ImGui::TableNextColumn(); ImGui::Text("%s", k.GameID_RealSection);

				ImGui::TableNextColumn(); ImGui::Text("%u", k.Money);
				ImGui::TableNextColumn(); ImGui::Text("%u", k.team);

			}


			ImGui::EndTable();
		}


		ImGui::EndChild();
	}
}
 
void RenderMainUI_AdminRegister()
{
	ImGuiIO& io = ImGui::GetIO();
 	auto SizeMax = ImGui::GetWindowSize().x / 2;
	auto SizeY = 140;
	
 	if (ImGui::BeginChild("#register", ImVec2(SizeMax, SizeY)))
	{
		ImGui::Text(    "Логин:  "); ImGui::SameLine();  ImGui::InputText("#1", RegisterUser.user, sizeof(RegisterUser.user));
		ImGui::Text(    "Пароль: "); ImGui::SameLine();  ImGui::InputText("#2", RegisterUser.password, sizeof(RegisterUser.password));

		ImGui::Checkbox("Админ:  ", &RegisterUser.admin);
		ImGui::Checkbox("Лидер:  ", &RegisterUser.leader);

		if (RegisterUser.leader)
		{
			ImGui::SameLine();
			ImGui::Combo("##community", &default_community, community_names, IM_ARRAYSIZE(community_names));
		}

		bool disable = RegisterUser.leader && !CheckLeaderIsFree(community_teams[default_community]);
		if (disable)
			ImGui::BeginDisabled();

		if (ImGui::Button("Зарегистрировать"))
		{
			string256 tmp;

			if (!RegisterUser.leader)
			{
				sprintf(tmp, "register_new_acc %s %s %u",
					RegisterUser.user, RegisterUser.password, RegisterUser.admin);
			}
			else
			{
				sprintf(tmp, "register_new_acc_lead %s %s %u %u %u",
					RegisterUser.user, RegisterUser.password, RegisterUser.admin, RegisterUser.leader, community_teams[default_community]);
			}
			Console->Execute(tmp);
		}

		if (disable && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("У группировки \"%s\" уже есть лидер", community_names[default_community]);

		if (disable)
			ImGui::EndDisabled();
 		ImGui::EndChild();
	}

	ImGui::SameLine();

	if (ImGui::BeginChild("#remove lider", ImVec2(SizeMax, SizeY)))
	{
		ImGui::Text("Удалить лидера:");
		ImGui::Combo("##community_del", &default_community_to_Delete, community_names, IM_ARRAYSIZE(community_names));

		bool disable_to_delete = CheckLeaderIsFree(community_teams[default_community_to_Delete]);

		if (disable_to_delete)
			ImGui::BeginDisabled();

		if (ImGui::Button("Удалить"))
		{
			string256 tmp;
			sprintf(tmp, "adm_delete_leader %u", community_teams[default_community_to_Delete]);
			Console->Execute(tmp);
		}

		if (disable_to_delete && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("Лидера группировки  \"%s\" не существует", community_names[default_community_to_Delete]);

		if (disable_to_delete)
			ImGui::EndDisabled();

		ImGui::EndChild();
	}

	if (ImGui::BeginChild("#list_players"))
	{
		if (ImGui::BeginTable("#Accounts", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
		{
 			ImGui::TableSetupColumn("login");
			ImGui::TableSetupColumn("password");
			ImGui::TableSetupColumn("admin");
			ImGui::TableSetupColumn("team");
			ImGui::TableSetupColumn("leader_id");

			ImGui::TableHeadersRow();

			for (auto& k : accounts)
			{
				ImGui::TableNextRow();
 				ImGui::TableNextColumn(); ImGui::Text("%s", k.login );
				ImGui::TableNextColumn(); ImGui::Text("%s", k.password );
				ImGui::TableNextColumn(); ImGui::Text("%s", k.admin ? "true" : "false");
				ImGui::TableNextColumn(); ImGui::Text("%u", k.Team);
				ImGui::TableNextColumn(); ImGui::Text("%u", k.Leader);
			}


			ImGui::EndTable();
		}

		ImGui::EndChild();
	}

}
 
// Update Top Bar
void UpdateTheme()
{
	// Настройка темы
	static float ThemeR = 0.30f;   // базовый цвет (0..1)
	static float ThemeG = 0.05f;
	static float ThemeB = 0.05f;
	float colors[3] = { ThemeR, ThemeG, ThemeB };
	
	// Clear Colors
	ImGui::Text("Choose Theme Color:");
	ImGui::ColorEdit3("#Theme Color", colors);
	ThemeR = colors[0]; ThemeG = colors[1]; ThemeB = colors[2];
	ImGui::SameLine();
	
	if (ImGui::Button("Apply"))
		ApplyRGBTheme(colors[0], colors[1], colors[2]);
}


extern void SurgeStart();
extern void SpawnTestNPC(Fvector madPos, float Randomize);
extern void full_memory_stats();

static Fvector PositionSquads;
extern bool process_in_one_thread;

void RenderMainUI_TopBar()
{
	// g_dedicated_enable_60_fps = true;

 	ImGui::Checkbox("Автоскрул", &bAutoScrool);						 ImGui::SameLine();
	ImGui::Checkbox("Всех в онлайн", &AlifeSwitchOriginal);			 ImGui::SameLine();
	ImGui::Checkbox("Usefull Нпс", &UseUsefull);					 ImGui::SameLine();
 	ImGui::Checkbox("Сквады", &SquadLuaEnabled);					 ImGui::SameLine();
	ImGui::Checkbox("FPS 60", &g_dedicated_enable_60_fps);			 ImGui::SameLine();
	ImGui::Checkbox("Откл многопоточность", &process_in_one_thread); ImGui::SameLine();

	// Clear Logs
 	if (ImGui::Button("Clear Log"))	 ClearLogFiles();		ImGui::SameLine();
	if (ImGui::Button("Run optick")) StartCapture = true;	ImGui::SameLine();
	if (ImGui::Button("Run Surge"))  SurgeStart();			ImGui::SameLine();
	if (ImGui::Button("Memory Usage")) full_memory_stats();
	 

	ImGui::SetNextItemWidth(200);
	static float Randomize = 9; 
	float v[3] = { PositionSquads.x, PositionSquads.y, PositionSquads.z};
	if (ImGui::InputFloat3("Coords", v)) 
	{ PositionSquads.set(v[0], v[1], v[2]); }						ImGui::SameLine();

	ImGui::SetNextItemWidth(50);
 	ImGui::InputFloat("Randomize", &Randomize);				ImGui::SameLine(); 
	
	if (ImGui::Button("Run Test Spawns"))  SpawnTestNPC(PositionSquads, Randomize);

	// Theme Randomizer
 	if (ImGui::Button("dark Theme"))
	{
		BlackTheme();
		imgui_style = StyleTheme::eBlack;
	}	
	ImGui::SameLine();

	if (ImGui::Button("red Theme"))
	{
		RedTheme();
		imgui_style = StyleTheme::eRed;
	}	
	ImGui::SameLine();

	if (ImGui::Button("Save settings")) 
	{ 
		if (Console)
			Console->Execute("cfg_save");

		string_path cur_path;
		FS.update_path(cur_path, "$app_data_root$", "server_settings.ltx");

		if (!FS.exist(cur_path))
		{
			IWriter* W = FS.w_open(cur_path);
			if (W)
			{
				W->w_string("[settings]");
				FS.w_close(W);
			}
		}

		CInifile* cfgs_save = xr_new<CInifile>(cur_path, false, true);
 		if (cfgs_save)
		{
			cfgs_save->remove_line("setings", "spawn_pos");

			cfgs_save->remove_line("settings", "autoscroll");
			cfgs_save->remove_line("settings", "allonline");
			cfgs_save->remove_line("settings", "imgui_style");
			cfgs_save->remove_line("settings", "squads");

			cfgs_save->w_fvector3("settings", "spawn_pos",		PositionSquads);
			cfgs_save->w_bool	("settings", "autoscroll",		bAutoScrool);
			cfgs_save->w_bool	("settings", "allonline",		AlifeSwitchOriginal);
			cfgs_save->w_bool	("settings", "imgui_style",		static_cast<bool>(imgui_style));
			cfgs_save->w_bool	("settings", "squads",			SquadLuaEnabled);

			xr_delete(cfgs_save);
		}
	}


	// TODO 
 	if (g_pGamePersistent->Environment().Current[0] && g_pGamePersistent->Environment().Current[1])
	{
		ImGui::Text("Weather Current: %s | %s",
			g_pGamePersistent->Environment().Current[0]->m_cfg_file.c_str(),
			g_pGamePersistent->Environment().Current[1]->m_cfg_file.c_str());
		ImGui::SameLine();
		ImGui::Text("Weather Indentify: %s | %s",
			g_pGamePersistent->Environment().Current[0]->m_identifier.c_str(),
			g_pGamePersistent->Environment().Current[1]->m_identifier.c_str());
	}
}

void RenderMainUI_Console()
{
	xr_vector<shared_str> logtest;
	GetChanges(logtest);
	ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(RGBAColor(0, 0, 0, 200)));
	
	if ( ImGui::BeginChild("LogSection") )
	{
		ImGuiListClipper clipper;
		clipper.Begin(logtest.size());

		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
			{
				ImGui::TextColored(getLogColor_new((char*)logtest[i].c_str()), "%s", logtest[i].c_str());
			}
		}

		if (bAutoScrool)
			ImGui::SetScrollY(ImGui::GetScrollMaxY());

		ImGui::EndChild();
	}
}

void RenderMainUI()
{
	// Обновление консоли, акков
	if (Console)	Console->Hide();
 
	SDL_GetWindowSize(g_AppInfo.Window, &windowSize[0], &windowSize[1]);

	// +
	ImGuiIO& io = ImGui::GetIO();
	ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_Always);
	ImGui::SetNextWindowSize(io.DisplaySize, ImGuiCond_Always);

	auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNavFocus | ImGuiTableFlags_ScrollY;
 	auto flags_new = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse;
	
	static bool first_update_finished = false;

	ImGui::Begin("DedicatedServer", nullptr, flags_new);

	if (!first_update_finished)
	{
		string_path cur_path;
		FS.update_path(cur_path, "$app_data_root$", "server_settings.ltx");

		if (FS.exist(cur_path))
		{
			CInifile* ini = xr_new<CInifile>(cur_path);
			first_update_finished = true;

			bAutoScrool				= ini->r_bool("settings", "autoscroll");
			AlifeSwitchOriginal		= ini->r_bool("settings", "allonline");
			imgui_style				= static_cast<StyleTheme>(ini->r_bool("settings", "imgui_style"));
			SquadLuaEnabled			= ini->r_bool("settings", "squads");
			PositionSquads			= ini->r_fvector3("settings", "spawn_pos");

			imgui_style== StyleTheme::eBlack ? BlackTheme() : RedTheme();

			xr_delete(ini);
		}
	}

 	RenderMainUI_TopBar();

	if (ImGui::BeginChild("Left Bar", ImVec2(io.DisplaySize.x - 400, 0) ))
	{
		if (ImGui::BeginTabBar("#main Menu"))
		{
			if (ImGui::BeginTabItem("Console"))
			{
				RenderMainUI_Console();
				ImGui::EndTabItem();
			}

			if (ImGui::BeginTabItem("Register"))
			{
				RenderMainUI_AdminRegister();
				ImGui::EndTabItem();
			}

			if (ImGui::BeginTabItem("Commands"))
			{
				RenderMainUI_NextGenSpawn();
				ImGui::EndTabItem();
			}
			
			if (ImGui::BeginTabItem("Player State"))
			{
				RenderMainUI_PlayersState();
				ImGui::EndTabItem();
			}
			
			
			ImGui::EndTabBar();
		}
		ImGui::EndChild();
	}
	
	ImGui::SameLine();

	if(ImGui::BeginChild("Right Bar", ImVec2(400, 0)))
	{
 		float topHeight = windowSize[1] * 0.45f;
		if (!m_server_info.Size())
			ImGui::TextColored(getLogColor_new("!"), "%s", "Игра еще запускается");

		ImGui::TextColored(getLogColor_new("*"), "FPS: %.0f", Device.Statistic->fFPS);
	
		extern size_t GetHeapMemory();
		ImGui::TextColored(getLogColor_new("$"), "Heap Memory: %u mb", GetHeapMemory() / 1024 / 1024);
		ImGui::TextColored(getLogColor_new("$"), "LUA Memory:  %u mb", LuaMemoryAfterGC);


		ImGuiListClipper clipper;
		clipper.Begin(m_server_info.Size());

		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
			{
				ImColor color(m_server_info[i].color);
				ImGui::TextColored(getLogColor_new(m_server_info[i].name), "%s", m_server_info[i].name);
			}
		}

		ImGui::EndChild();
	}

	ImGui::End();;
}


extern void get_accounts(xr_vector<AccountData>& data_vector);
extern void get_players_state(xr_vector<GamePLayerStateInfo>& data_vector);

void UpdateGameData()
{
	OPTICK_EVENT("Update Game Data");
	if (g_pGameLevel && (Device.dwTimeGlobal > m_last_update_ticks || m_last_update_ticks > Device.dwTimeGlobal + (ConsolePeriod * 2)))
	{
		OPTICK_EVENT("TextConsole::INFO UPDATE");
		m_last_update_ticks = Device.dwTimeGlobal + ConsolePeriod;
		m_server_info.ResetData();
		g_pGameLevel->GetLevelInfo(&m_server_info);

		accounts.clear();
		get_accounts(accounts);

		players_states.clear();
		get_players_state(players_states);
	}
}
#else 
void UpdateGameData()
{

}
#endif

