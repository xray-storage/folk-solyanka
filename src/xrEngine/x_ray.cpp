//-----------------------------------------------------------------------------
// File: x_ray.cpp
//
// Programmers:
//	Oles		- Oles Shishkovtsov
//	AlexMX		- Alexander Maksimchuk
//-----------------------------------------------------------------------------
#include "stdafx.h"
#include "igame_level.h"
#include "igame_persistent.h"



#include "xr_input.h"
#include "xr_ioconsole.h"
#include "x_ray.h"

#include "std_classes.h"
#include "resource.h"

#include "LightAnimLibrary.h"
#include "../xrcdb/ispatial.h"

#include "xr_ioc_cmd.h"
#include "openal/al.h"
#include "openal/alc.h"

// NETWORK 
#include "../xrNetServer/NET_AuthCheck.h"

// #include <process.h>
// #include <locale.h>
// #include "GameFont.h"


//---------------------------------------------------------------------
ENGINE_API CInifile* pGameIni		= NULL;
BOOL	g_bIntroFinished			= FALSE;
extern	void	Intro				( void* fn );
extern	void	Intro_DSHOW			( void* fn );
extern	int PASCAL IntroDSHOW_wnd	(HINSTANCE hInstC, HINSTANCE hInstP, LPSTR lpCmdLine, int nCmdShow);

//////////////////////////////////////////////////////////////////////////
// global variables
ENGINE_API	CApplication*	pApp = NULL;
static		HWND			logoWindow = NULL;
// -------------------------------------------

// computing build id
LPCSTR	build_date;
u32		build_id;

#ifdef MASTER_GOLD
//#	define NO_MULTI_INSTANCES
#endif // #ifdef MASTER_GOLD
  
ENGINE_API float bWeatherWindInfluenceCoef = 2.3f;

static LPSTR month_id[12] = {
	"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"
};

static int days_in_month[12] = {
	31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

static int start_day	= 31;	// 31
static int start_month	= 1;	// January
static int start_year	= 1999;	// 1999

// binary hash, mainly for copy-protection
 
void compute_build_id	()
{
	build_date			= __DATE__;

	int					days;
	int					months = 0;
	int					years;
	string16			month;
	string256			buffer;
	xr_strcpy				(buffer,__DATE__);
	sscanf				(buffer,"%s %d %d",month,&days,&years);

	for (int i=0; i<12; i++) {
		if (_stricmp(month_id[i],month))
			continue;

		months			= i;
		break;
	}

	build_id			= (years - start_year)*365 + days - start_day;
 
	for (int i=0; i<months; ++i)
		build_id		+= days_in_month[i];

	for (int i=0; i<start_month-1; ++i)
		build_id		-= days_in_month[i];
}

// startup point
void InitEngine		()
{
	Engine.Initialize			( );
	while (!g_bIntroFinished)	
		Sleep	(100);
	Device.Initialize			( );
}

struct path_excluder_predicate
{
	explicit path_excluder_predicate(xr_auth_strings_t const * ignore) :
		m_ignore(ignore)
	{
	}
	bool xr_stdcall is_allow_include(LPCSTR path)
	{
		if (!m_ignore)
			return true;
		
		return allow_to_include_path(*m_ignore, path);
	}
	xr_auth_strings_t const *	m_ignore;
};


void InitSettings	()
{
	string_path					fname; 
	FS.update_path				(fname,"$game_config$","system.ltx");
	pSettings					= xr_new<CInifile>	(fname,TRUE);
	CHECK_OR_EXIT				(0!=pSettings->section_count(), make_string("Cannot find file %s.\nReinstalling application may fix this problem.",fname));

	xr_auth_strings_t			tmp_ignore_pathes;
	xr_auth_strings_t			tmp_check_pathes;
	fill_auth_check_params		(tmp_ignore_pathes, tmp_check_pathes);
	
	path_excluder_predicate			tmp_excluder(&tmp_ignore_pathes);
	CInifile::allow_include_func_t	tmp_functor;
	tmp_functor.bind(&tmp_excluder, &path_excluder_predicate::is_allow_include);
	pSettingsAuth					= xr_new<CInifile>(
		fname,
		TRUE,
		TRUE,
		FALSE,
		0,
		tmp_functor
	);

	FS.update_path				(fname,"$game_config$","game.ltx");
	pGameIni					= xr_new<CInifile>	(fname,TRUE);
	CHECK_OR_EXIT				(0!=pGameIni->section_count(), make_string("Cannot find file %s.\nReinstalling application may fix this problem.",fname));

	bWeatherWindInfluenceCoef	= READ_IF_EXISTS(pSettings, r_float, "environment", "wind_influence_coef", 0.0f);
}

void InitSettings_xray()
{
	string_path					fname;
	FS.update_path(fname, "$game_config$", "xray_settings.ltx");
 
	pSettingsSe7kills = xr_new<CInifile>(fname, TRUE);
	CHECK_OR_EXIT(0 != pSettingsSe7kills->section_count(), make_string("Cannot find file %s.\nReinstalling application may fix this problem.", fname));
}

void InitConsole	()
{	
	Console = xr_new<CConsole>();
	Console->Initialize();


	xr_strcpy						(Console->ConfigFile, "user.ltx");
	if (strstr(Core.Params,"-ltx ")) 
	{
		string64				c_name;
		sscanf					(strstr(Core.Params,"-ltx ")+5,"%[^ ] ",c_name);
		xr_strcpy				(Console->ConfigFile,c_name);
	}
}

void InitInput		()
{
	pInput						= xr_new<CInput>		(!g_dedicated_server);
}
void destroyInput	()
{
	xr_delete					( pInput		);
}

void InitSound1		()
{
	CSound_manager_interface::_create				(0);
}

void InitSound2		()
{
	CSound_manager_interface::_create				(1);
}

void destroySound	()
{
	CSound_manager_interface::_destroy				( );
}

void destroySettings()
{
	CInifile** s				= (CInifile**)(&pSettings);
	xr_delete					( *s		);
	xr_delete					( pGameIni		);
}

void destroyConsole	()
{
	Console->Execute			("cfg_save");
	Console->Destroy			();
	xr_delete					(Console);
}

void destroyEngine	()
{
	Device.Destroy				( );
	Engine.Destroy				( );
}

void execUserScript				( )
{
	Console->Execute			("default_controls");
	Console->ExecuteScript		(Console->ConfigFile);
}

static INT_PTR CALLBACK logDlgProc( HWND hw, UINT msg, WPARAM wp, LPARAM lp )
{
	switch( msg ){
		case WM_DESTROY:
			break;
		case WM_CLOSE:
			DestroyWindow( hw );
			break;
		case WM_COMMAND:
			if( LOWORD(wp)==IDCANCEL )
				DestroyWindow( hw );
			break;
		default:
			return FALSE;
	}
	return TRUE;
}  
 
ENGINE_API	bool g_dedicated_server	= false;

static void LoadCustomSettings()
{
	FS_FileSet settingsFiles = {};
	FS.file_list(settingsFiles, "$game_config$", FS_ListFiles, "ixray_settings\\default_settings*.ltx");

	for (auto& fsFile : settingsFiles)
	{
		Msg("$ Run Loading Default Script: %s", fsFile.name.c_str());

		string_path defaultSettings = {};
		FS.update_path(defaultSettings, "$game_config$", fsFile.name.c_str());
		Console->ExecuteScript(defaultSettings);
	}
}


// Engine Starting Funct: 

void EngineLoadStage1(LPCSTR lpCmdLine)
{
	// AVI
	g_bIntroFinished = TRUE;
	compute_build_id();

	if (g_dedicated_server)
		Core._initialize("xray", NULL, TRUE, "..\\fsgame_server.ltx");
	else
		Core._initialize("xray", NULL, TRUE, "..\\fsgame.ltx");

	Msg("'%s' build %d, %s\n", "xrRenderDX", build_id, build_date);

	InitSettings();
	InitSettings_xray();

	// Adjust player & computer name for Asian
	if (pSettings->line_exist("string_table", "no_native_input"))
	{
		xr_strcpy(Core.UserName, sizeof(Core.UserName), "Player");
		xr_strcpy(Core.CompName, sizeof(Core.CompName), "Computer");
	}
}

void EngineLoadStage2()
{
	auto StageInfo = [](LPCSTR text)
		{
			Msg("Engine Loading Stage[%s] Memory: ", text);
			log_vminfo();
		};

	// Initialize Application Values 
 	InitEngine();
	StageInfo("Initialize Engine");
	InitInput();
	StageInfo("Initialize Input Core");

	// Перед созданеим консоли
	// Система аддонов
 	InitConsole();
	StageInfo("Initialize Console");

	LoadCustomSettings();
	StageInfo("Initialize Custom Settings");


	Engine.External.CreateRendererList();
	StageInfo("Initialize Rendering List");

  	Console->Execute(!g_dedicated_server?"renderer renderer_r4": "renderer renderer_r1");
	Engine.External.Initialize();
	StageInfo("Initialize Renderer");

	CCC_LoadCFG_custom* pTmp = xr_new<CCC_LoadCFG_custom>("addon ");
	pTmp->Execute(Console->ConfigFile);
	xr_delete(pTmp);
	execUserScript();
	StageInfo("Initialize user.ltx");

	InitSound1();
	StageInfo("Initialize Sound1");
	InitSound2();
	StageInfo("Initialize Sound2");


}

void EngineLoadStage3()
{
	// Main Cycle
	// ...command line for auto start
	{
		LPCSTR	pStartup = strstr(Core.Params, "-start ");
		if (pStartup)
			Console->Execute(pStartup + 1);
	}
	{
		LPCSTR	pStartup = strstr(Core.Params, "-load ");
		if (pStartup)
			Console->Execute(pStartup + 1);
	}

 	// Initialize APP
	ShowWindow(Device.m_hWnd, SW_SHOWNORMAL);
	
	Device.InitRenderDevice(Device.m_hWnd, APILevel::DX11);
	Device.Create();
	Device.ResizeWindow(psCurrentVidMode[0], psCurrentVidMode[1]);

 	LALib.OnCreate();
	pApp = xr_new<CApplication>();
	g_pGamePersistent = (IGame_Persistent*)NEW_INSTANCE(CLSID_GAME_PERSISTANT);
	g_SpatialSpace = xr_new<ISpatial_DB>();
	g_SpatialSpacePhysic = xr_new<ISpatial_DB>();

 	// Main cycle
	Memory.mem_usage();
}

void EngineLoadStageExiting()
{
	// Destroy APP
	xr_delete(g_SpatialSpacePhysic);
	xr_delete(g_SpatialSpace);
	DEL_INSTANCE(g_pGamePersistent);
	xr_delete(pApp);
	Engine.Event.Dump();

	// Destroying
	destroyInput();
	destroySettings();

	LALib.OnDestroy();

	destroyConsole();
	destroySound();
	destroyEngine();

	Core._destroy();
}


// Main Thread

void LogSEHException(_EXCEPTION_POINTERS* ex_p);
void MainThreadLogic()
{
	SetThreadDescription(GetCurrentThread(), L"Main X-Ray Thread");
 
 	Device.Run();
 	// Stop Main Thread
	EngineLoadStageExiting();
}

 
int APIENTRY WinMain_impl(HINSTANCE hInstance, HINSTANCE hPrevInstance, char* lpCmdLine, int       nCmdShow)
{
	EngineLoadStage1(lpCmdLine);
	EngineLoadStage2();
	EngineLoadStage3();

	// Waiting Thread
	MainThreadLogic();

	// Stop Main Thread
	EngineLoadStageExiting();
 
 	// here damn_keys_filter class instanse will be destroyed
	return						0;
}
 
// extern BOOL DllMainCore(HANDLE hinstDLL, DWORD ul_reason_for_call, LPVOID lpvReserved);
extern BOOL DllMainXrPhysics(HMODULE hModule, DWORD  ul_reason_for_call, LPVOID lpReserved);

extern void SDL_Thread();

#pragma comment(lib,"winmm.lib")
#include <mmsystem.h>
#include <objbase.h>
#include "hw/hwid.hpp"
#include "../xrGame/cryptor.hpp"

#ifdef HWID_BUILD
void HwidChecker()
{
	CO_SYS_INFO_STATUS status{};
	HANDLE own = __builtin_hwcheck(&status);

	if (status != CO_SYS_INFO_STATUS::CO_SUCCESS)
 		exit(0);
 
	HANDLE current = __builtin_hwformat(xor ("Default string").c_str(), xor ("BFEBFBFF000A0653").c_str());

	if (!__builtin_hwcmp(own, current))
 		exit(0);
 
	__builtin_hwfree(&own);
	__builtin_hwfree(&current); 
}
#endif 

int APIENTRY WinMain(HINSTANCE hInstance,  HINSTANCE hPrevInstance, char * lpCmdLine, int nCmdShow)
{
#ifdef HWID_BUILD
  	HwidChecker();
#endif 

	/// Initialize Main Configuration and LOGO
	Debug._initialize(g_dedicated_server);

#ifdef DEDICATED_SERVER
	g_dedicated_server = true;
#else 
	g_dedicated_server = false;
#endif

	CoInitializeEx(NULL, COINIT_MULTITHREADED);
	timeBeginPeriod(1);


   	DllMainXrPhysics(NULL, DLL_PROCESS_ATTACH, NULL);
	SetDedicatedServer(g_dedicated_server);

	if (!g_dedicated_server)
		WinMain_impl(hInstance, hPrevInstance, lpCmdLine, nCmdShow);
#ifdef DEDICATED_SERVER
	else
	{
		EngineLoadStage1(lpCmdLine);
		EngineLoadStage2();
		EngineLoadStage3();

		// SDL Поток
		SDL_Thread();

		// Основной поток 
		MainThreadLogic();
	}
#endif

  	DllMainXrPhysics(NULL, DLL_PROCESS_DETACH, NULL);  
	return					(0);
}