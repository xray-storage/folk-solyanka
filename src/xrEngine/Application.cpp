#include "stdafx.h"
#include "x_ray.h"
#include "XR_IOConsole.h"
#include "IGame_Persistent.h"
#include "IGame_Level.h"
#include "std_classes.h"
#include "GameFont.h"
#include <xrCDB/ISpatial.h>

LPCSTR _GetFontTexName(LPCSTR section)
{
	static char* tex_names[] = { "texture800","texture","texture1600" };
	int def_idx = 1;//default 1024x768
	int idx = def_idx;

	u32 h = Device.dwHeight;

	if (h <= 600)
		idx = 0;
	else if (h < 1024)
		idx = 1;
	else
		idx = 2;

	while (idx >= 0)
	{
		if (pSettings->line_exist(section, tex_names[idx]))
			return pSettings->r_string(section, tex_names[idx]);
		--idx;
	}
	return pSettings->r_string(section, tex_names[def_idx]);
}

void _InitializeFont(CGameFont*& F, LPCSTR section, u32 flags)
{
	LPCSTR font_tex_name = _GetFontTexName(section);
	R_ASSERT(font_tex_name);

	LPCSTR sh_name = pSettings->r_string(section, "shader");
	if (!F) {
		F = xr_new<CGameFont>(sh_name, font_tex_name, flags);
	}
	else
		F->Initialize(sh_name, font_tex_name);

	if (pSettings->line_exist(section, "size")) {
		float sz = pSettings->r_float(section, "size");
		if (flags & CGameFont::fsDeviceIndependent)	
			F->SetHeightI(sz);
		else								
			F->SetHeight(sz);
	}
	if (pSettings->line_exist(section, "interval"))
		F->SetInterval(pSettings->r_fvector2(section, "interval"));

}

CApplication::CApplication()
{
	ll_dwReference = 0;
 	max_load_stage = 0;

	// events
	eQuit = Engine.Event.Handler_Attach("KERNEL:quit", this);
	eStart = Engine.Event.Handler_Attach("KERNEL:start", this);
	eStartLoad = Engine.Event.Handler_Attach("KERNEL:load", this);
	eDisconnect = Engine.Event.Handler_Attach("KERNEL:disconnect", this);
	eConsole = Engine.Event.Handler_Attach("KERNEL:console", this);
 
	// levels
	Level_Current = u32(-1);
	Level_Scan();

	// Font
	pFontSystem = NULL;

	// Register us
	Device.seqFrame.Add(this, REG_PRIORITY_HIGH + 1000, 0, "CApp");
	 
	Console->Show();

	// App Title
 	ls_header[0] = '\0';
	ls_tip_number[0] = '\0';
	ls_tip[0] = '\0';
}

CApplication::~CApplication()
{
	Console->Hide();

	// font
	xr_delete(pFontSystem);
   	Device.seqFrame.Remove(this);

	// events
	Engine.Event.Handler_Detach(eConsole, this);
	Engine.Event.Handler_Detach(eDisconnect, this);
	Engine.Event.Handler_Detach(eStartLoad, this);
	Engine.Event.Handler_Detach(eStart, this);
	Engine.Event.Handler_Detach(eQuit, this);
}

extern CRenderDevice Device;

void CApplication::OnEvent(EVENT E, u64 P1, u64 P2)
{
	if (E == eQuit)
	{
		START_PROFILE("EVENT eQUIT")
		PostQuitMessage(0);

		for (u32 i = 0; i < Levels.size(); i++)
		{
			xr_free(Levels[i].folder);
			xr_free(Levels[i].name);
		}

		STOP_PROFILE
	}
	else if (E == eStart)
	{
		START_PROFILE("EVENT START GAME")

			LPSTR		op_server = LPSTR(P1);
		LPSTR		op_client = LPSTR(P2);
		Level_Current = u32(-1);
		
		R_ASSERT(0 == g_pGameLevel);
		R_ASSERT(0 != g_pGamePersistent);

		{
			Console->Execute("main_menu off");
			Console->Hide();
			//-----------------------------------------------------------
			g_pGamePersistent->PreStart(op_server);
			//-----------------------------------------------------------
			
			
			// DISCORD
 			g_pGameLevel = (IGame_Level*)NEW_INSTANCE(CLSID_GAME_LEVEL);
			pApp->LoadBegin();
			g_pGamePersistent->Start(op_server);
			g_pGameLevel->net_Start(op_server, op_client);
			pApp->LoadEnd();

			Msg("Start Parrams: Sever: %s, Client: %s", op_server, op_client);
		}
		xr_free(op_server);
		xr_free(op_client);

		STOP_PROFILE
	}
	else if (E == eDisconnect)
	{
		START_PROFILE("EVENT DISCONNECT")

			ls_header[0] = '\0';
		ls_tip_number[0] = '\0';
		ls_tip[0] = '\0';

		if (g_pGameLevel)
		{
			START_PROFILE("EVENT NET_STOP")
				Console->Hide();
			g_pGameLevel->net_Stop();
			DEL_INSTANCE(g_pGameLevel);
			Console->Show();
			STOP_PROFILE

				if ((FALSE == Engine.Event.Peek("KERNEL:quit")) && (FALSE == Engine.Event.Peek("KERNEL:start")))
				{
					Console->Execute("main_menu off");
					Console->Execute("main_menu on");
				}

		}
		START_PROFILE("EVENT GamePersist Disconnect")
		R_ASSERT(0 != g_pGamePersistent);
		g_pGamePersistent->Disconnect();
		STOP_PROFILE

		STOP_PROFILE
	}
	else if (E == eConsole)
	{
		LPSTR command = (LPSTR)P1;
		Console->ExecuteCommand(command, false);
		xr_free(command);
	}
}

static	CTimer	phase_timer;
extern	ENGINE_API BOOL			g_appLoaded = FALSE;

void CApplication::LoadBegin()
{
	ll_dwReference++;
	if (1 == ll_dwReference) 
	{
 		g_appLoaded = FALSE;

		if (!g_dedicated_server)
		{
			_InitializeFont(pFontSystem, "ui_font_letterica18_russian", 0);
#ifndef DEDICATED_SERVER
			m_pRenderApp->LoadBegin();
#endif
		}

		phase_timer.Start();
		load_stage = 0;
	}


	Msg("*[Begin] phase[%u]", ll_dwReference);
 
	log_vminfo();

}

void CApplication::LoadEnd()
{
	ll_dwReference--;
	if (0 == ll_dwReference) {
		Msg("* phase time: %llu ms", phase_timer.GetElapsed_ms());
		Msg("* phase cmem: %llu K", Memory.mem_usage() / 1024);
		Console->Execute("stat_memory");
		g_appLoaded = TRUE;
		//		DUMP_PHASE;
	}
}

void CApplication::destroy_loading_shaders()
{
#ifndef DEDICATED_SERVER
	m_pRenderApp->destroy_loading_shaders();
#endif
}

void CApplication::LoadDraw()
{
	if (g_appLoaded)		
		return;
	Device.dwFrame += 1;
 
	if (!Device.Begin())	
		return;

	if (g_dedicated_server)
		Console->OnRender();
	else
		load_draw_internal();

	Device.End();
}

void CApplication::LoadTitleInt(LPCSTR str1, LPCSTR str2, LPCSTR str3)
{
	xr_strcpy(ls_header, str1);
	xr_strcpy(ls_tip_number, str2);
	xr_strcpy(ls_tip, str3);
}

void CApplication::LoadStage()
{
	load_stage++;
	VERIFY(ll_dwReference);

	phase_timer.Start();

	typedef IGame_Persistent::params params;
	params& p = g_pGamePersistent->m_game_params;

	if (g_pGamePersistent->GameType() == eGameIDSingle && !xr_strcmp(p.m_alife, "alife"))
		max_load_stage = 17;
	else
		max_load_stage = 14;

	LoadDraw();
}

void CApplication::LoadStageEnd()
{
}

void CApplication::LoadSwitch()
{
}

// Sequential
void CApplication::OnFrame()
{
	Engine.Event.OnFrame();
 
//	if (g_pGameLevel)
//		g_pGameLevel->SoundEvent_Dispatch();
}

void CApplication::Level_Append(LPCSTR folder)
{
	string_path	N1, N2, N3, N4;
	strconcat(sizeof(N1), N1, folder, "level");
	strconcat(sizeof(N2), N2, folder, "level.ltx");
	strconcat(sizeof(N3), N3, folder, "level.geom");
	strconcat(sizeof(N4), N4, folder, "level.cform");
	if (
		FS.exist("$game_levels$", N1) &&
		FS.exist("$game_levels$", N2) &&
		FS.exist("$game_levels$", N3) &&
		FS.exist("$game_levels$", N4)
		)
	{
		sLevelInfo			LI;
		LI.folder = xr_strdup(folder);
		LI.name = 0;
		Levels.push_back(LI);
	}
}

void CApplication::Level_Scan()
{
 	for (u32 i = 0; i < Levels.size(); i++)
	{
		xr_free(Levels[i].folder);
		xr_free(Levels[i].name);
	}
	Levels.clear();
 
	xr_vector<char*>* folder = FS.file_list_open("$game_levels$", FS_ListFolders | FS_RootOnly);
	for (u32 i = 0; i < folder->size(); ++i)
	{
		Level_Append((*folder)[i]);
		
		Msg("LevelID : %u | %s", i, (*folder)[i] );
	}


	FS.file_list_close(folder);
}

void gen_logo_name(string_path& dest, LPCSTR level_name, int num)
{
	strconcat(sizeof(dest), dest, "intro\\intro_", level_name);

	u32 len = xr_strlen(dest);
	if (dest[len - 1] == '\\')
		dest[len - 1] = 0;

	string16 buff;
	xr_strcat(dest, sizeof(dest), "_");
	xr_strcat(dest, sizeof(dest), itoa(num + 1, buff, 10));
}

void CApplication::Level_Set(u32 L)
{
	if (L >= Levels.size())	
		return;
	FS.get_path("$level$")->_set(Levels[L].folder);

	static string_path			path;

	if (Level_Current != L)
	{
		path[0] = 0;

		Level_Current = L;

		int count = 0;
		while (true)
		{
			string_path			temp2;
			gen_logo_name(path, Levels[L].folder, count);
			if (FS.exist(temp2, "$game_textures$", path, ".dds") || FS.exist(temp2, "$level$", path, ".dds"))
				count++;
			else
				break;
		}

		if (count)
		{
			int num = ::Random.randI(count);
			gen_logo_name(path, Levels[L].folder, num);
		}
	}

	if (path[0])
	{
#ifndef DEDICATED_SERVER
		m_pRenderApp->setLevelLogo(path);
#endif
	}
		
}

int CApplication::Level_ID(LPCSTR name, LPCSTR ver, bool bSet)
{
	int result = -1;

	CLocatorAPI::archives_it it = FS.m_archives.begin();
	CLocatorAPI::archives_it it_e = FS.m_archives.end();
	bool arch_res = false;

	for (; it != it_e; ++it)
	{
		CLocatorAPI::archive& A = *it;
		if (A.hSrcFile == NULL)
		{
			LPCSTR ln = A.header->r_string("header", "level_name");
			LPCSTR lv = A.header->r_string("header", "level_ver");
			if (0 == stricmp(ln, name) && 0 == stricmp(lv, ver))
			{
				FS.LoadArchive(A);
				arch_res = true;
			}
		}
	}

	if (arch_res)
		Level_Scan();

	string256		buffer;
	strconcat(sizeof(buffer), buffer, name, "\\");
	for (u32 I = 0; I < Levels.size(); ++I)
	{
		if (0 == stricmp(buffer, Levels[I].folder))
		{
			result = int(I);
			break;
		}
	}

	if (bSet && result != -1)
		Level_Set(result);

	if (arch_res)
		g_pGamePersistent->OnAssetsChanged();
	return result;
}

CInifile* CApplication::GetArchiveHeader(LPCSTR name, LPCSTR ver)
{
	CLocatorAPI::archives_it it = FS.m_archives.begin();
	CLocatorAPI::archives_it it_e = FS.m_archives.end();

	for (; it != it_e; ++it)
	{
		CLocatorAPI::archive& A = *it;
		// Msg("archive : %s", *A.path);
		LPCSTR ln = A.header->r_string("header", "level_name");
		LPCSTR lv = A.header->r_string("header", "level_ver");
		if (0 == stricmp(ln, name) && 0 == stricmp(lv, ver))
		{
			return A.header;
		}
	}
	return NULL;
}

void CApplication::LoadAllArchives()
{
	if (FS.load_all_unloaded_archives())
	{
		Level_Scan();
		g_pGamePersistent->OnAssetsChanged();
	}
}
 
void CApplication::load_draw_internal()
{
#ifndef DEDICATED_SERVER
	m_pRenderApp->load_draw_internal(*this);
#endif
}
