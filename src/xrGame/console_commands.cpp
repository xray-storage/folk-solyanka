#include "stdafx.h"
#include "../xrEngine/xr_ioconsole.h"
#include "../xrEngine/xr_ioc_cmd.h"
 
// Need 
#include "../xrEngine/customhud.h" 
#include "Actor.h"
#include "MainMenu.h"
#include "mt_config.h"
#include "game_cl_single.h"
#include "ui/UIOptConCom.h"
#include "date_time.h"
#include "xrPhysics/console_vars.h"
#include "xrPhysics/IPHWorld.h"

//-----------------------------------------------------------

string_path						g_last_saved_game;
extern void						show_smart_cast_stats		();
extern void						clear_smart_cast_stats		();
extern void						release_smart_cast_stats	();

extern	u64						g_qwStartGameTime;
extern	u64						g_qwEStartGameTime;

ENGINE_API
extern	float					psHUD_FOV_def;
extern	float					psSqueezeVelocity;
extern	int						psLUA_GCSTEP;

extern	int						x_m_x;
extern	int						x_m_z;
extern	BOOL					net_cl_inputguaranteed	;
extern	BOOL					net_sv_control_hit		;
extern	int						g_dwInputUpdateDelta	;
extern	BOOL					g_bShowHitSectors		;
extern	BOOL					g_bDebugDumpPhysicsStep	;
extern	ESingleGameDifficulty	g_SingleGameDifficulty;
extern	BOOL					g_show_wnd_rect2			;
extern	float					g_fTimeFactor;
extern	BOOL					b_toggle_weapon_aim;

extern float					g_smart_cover_factor;
extern int						g_upgrades_log;
extern float					g_smart_cover_animation_speed_factor;

extern	BOOL					g_ai_use_old_vision;
float							g_aim_predict_time = 0.44f;
int								g_keypress_on_start	= 1;

extern float					g_Adjust3dIconValue;
extern BOOL                     g_Adjust3dIcon;
BOOL                            g_HeliEngineSound = false;

ENGINE_API extern float			g_console_sensitive;

void register_mp_console_commands();
//-----------------------------------------------------------

BOOL	g_bCheckTime			= FALSE;
int		net_cl_inputupdaterate	= 50;
Flags32	g_mt_config				= {mtLevelPath | mtDetailPath | mtObjectHandler | mtSoundPlayer | mtAiVision | mtBullets | mtLUA_GC | mtLevelSounds | mtALife | mtMap};

int g_AI_inactive_time = 0;
Flags32 g_uCommonFlags;
enum E_COMMON_FLAGS
{
	flAiUseTorchDynamicLights = 1
};

CUIOptConCom g_OptConCom;
#		define SEVERAL_ALLOCATORS
typedef void (*full_memory_stats_callback_type) ( );
XRCORE_API full_memory_stats_callback_type g_full_memory_stats_callback;

extern void full_memory_stats	( )
{
	Memory.mem_compact		();

	size_t	_crt_heap		= mem_usage_impl((HANDLE)_get_heap_handle(), 0,0);
	size_t	_process_heap	= mem_usage_impl(GetProcessHeap(), 0,0);

	u32		m_base=0,c_base=0,m_lmaps=0,c_lmaps=0;
	if (Device.m_pRender) 
		Device.m_pRender->ResourcesGetMemoryUsage(m_base,c_base,m_lmaps,c_lmaps);

	log_vminfo	();

	Msg		("* [ D3D ]: textures[%u mb]", (m_base+m_lmaps)/1024/1024);
	Msg	    ("* [x-ray]: crt heap[%u mb], process heap[%u mb]",
		_crt_heap / 1024 / 1024,
		_process_heap / 1024 / 1024
	);

	// Strings	
	int					eco_strings = (int)g_pStringContainer->stat_economy();				// В Byte
	int					eco_smem	= (int)g_pSharedMemoryContainer->stat_economy();		// В KByte
	Msg("* [x-ray]: economy: strings[%u mb], smem[%u mb]", eco_strings / 1024 / 1024, eco_smem / 1024);

}

class CCC_MemStats : public IConsole_Command
{
public:
	CCC_MemStats(LPCSTR N) : IConsole_Command(N) 
	{
		bEmptyArgsHandled = TRUE;
 	};
	virtual void Execute(LPCSTR args) {
		full_memory_stats( );
	}
};

// console commands
class CCC_GameDifficulty : public CCC_Token 
{
	public:
	CCC_GameDifficulty(LPCSTR N) : CCC_Token(N,(u32*)&g_SingleGameDifficulty,difficulty_type_token)  {};
	virtual void Execute(LPCSTR args)
	{
		CCC_Token::Execute(args);

		if (g_pGameLevel && Level().game)
		{
 			if (GameID() != eGameIDSingle)
			{
				Msg("For this game type difficulty level is disabled.");
				return;
			};
 
			game_cl_Single* game		= smart_cast<game_cl_Single*>(Level().game); VERIFY(game);
			game->OnDifficultyChanged	();
		}
	}

	virtual void	Info	(TInfo& I)		
	{
		xr_strcpy(I,"game difficulty"); 
	}
};
 
//-----------------------------------------------------------------------
class CCC_FlushLog : public IConsole_Command {
public:
	CCC_FlushLog(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void Execute(LPCSTR /**args/**/) {
		FlushLog();
		Msg		("* Log file has been saved successfully!");
	}
};

class CCC_ClearLog : public IConsole_Command {
public:
	CCC_ClearLog(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void Execute(LPCSTR) {
		LogFile->clear();
		FlushLog				();
		Msg						("* Log file has been cleaned successfully!");
	}
};

class CCC_FloatBlock : public CCC_Float {
public:
	CCC_FloatBlock(LPCSTR N, float* V, float _min=0, float _max=1) :
	  CCC_Float(N,V,_min,_max)
	  {};

	  virtual void	Execute	(LPCSTR args)
	  {
		  if (!g_pGameLevel || GameID() == eGameIDSingle)
			  CCC_Float::Execute(args);
		  else
		  {
			  Msg ("! Command disabled for this type of game");
		  }
	  }
};

class CCC_Net_CL_InputUpdateRate : public CCC_Integer {
protected:
	int		*value_blin;
public:
	CCC_Net_CL_InputUpdateRate(LPCSTR N, int* V, int _min=0, int _max=999) :
	  CCC_Integer(N,V,_min,_max),
		  value_blin(V)
	  {};

	  virtual void	Execute	(LPCSTR args)
	  {
		  CCC_Integer::Execute(args);
		  if ((*value_blin > 0) && g_pGameLevel)
		  {
			  g_dwInputUpdateDelta = 1000/(*value_blin);
		  };
	  }
};

class CCC_MainMenu : public IConsole_Command {
public:
	CCC_MainMenu(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void Execute(LPCSTR args) {

		bool bWhatToDo = TRUE;
		if( 0==xr_strlen(args) ){
			bWhatToDo = !MainMenu()->IsActive();
		};

		if( EQ(args,"on")||EQ(args,"1") )
			bWhatToDo = TRUE;

		if( EQ(args,"off")||EQ(args,"0") )
			bWhatToDo = FALSE;

		MainMenu()->Activate( bWhatToDo );
	}
};

struct CCC_StartTimeSingle : public IConsole_Command
{
	CCC_StartTimeSingle(LPCSTR N) : IConsole_Command(N) {};
	virtual void	Execute	(LPCSTR args)
	{
		u32 year = 1, month = 1, day = 1, hours = 0, mins = 0, secs = 0, milisecs = 0;
		sscanf				(args,"%d.%d.%d %d:%d:%d.%d",&year,&month,&day,&hours,&mins,&secs,&milisecs);
		year				= std::max(year,(u32)1);
		month				= std::max(month, (u32)1);
		day					= std::max(day, (u32)1);
		g_qwStartGameTime	= generate_time	(year,month,day,hours,mins,secs,milisecs);

		if (!g_pGameLevel)
			return;

		if (!Level().Server)
			return;

		if (!Level().Server->game)
			return;

		Level().SetGameTimeFactor(g_qwStartGameTime,g_fTimeFactor);
	}

	virtual void	Status	(TStatus& S)
	{
		u32 year = 1, month = 1, day = 1, hours = 0, mins = 0, secs = 0, milisecs = 0;
		split_time	(g_qwStartGameTime, year, month, day, hours, mins, secs, milisecs);
		xr_sprintf		(S,"%d.%d.%d %d:%d:%d.%d",year,month,day,hours,mins,secs,milisecs);
	}
};

struct CCC_TimeFactorSingle : public CCC_Float {
	CCC_TimeFactorSingle(LPCSTR N, float* V, float _min=0.f, float _max=1.f) : CCC_Float(N,V,_min,_max) {};

	virtual void	Execute	(LPCSTR args)
	{
		CCC_Float::Execute	(args);
		if (!g_pGameLevel)					return;
		if (!Level().Server)				return;
		if (!Level().Server->game)			return;

		if (Level().Server)
		{
			Level().Server->game->SetGameTimeFactor(Level().Server->game->GetGameTime(), g_fTimeFactor);
			Level().Server->game->SetEnvironmentGameTimeFactor(Level().Server->game->GetGameTime(), g_fTimeFactor);
		}
	}

};
  
class CCC_DumpInfos : public IConsole_Command {
public:
	CCC_DumpInfos(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };
	virtual void	Execute(LPCSTR args) 
	{
		if (Actor())
		Actor()->DumpInfo();
	}
	virtual void	Info(TInfo& I)
	{
		xr_strcpy(I, "dumps all infoportions that actor have");
	}
};


class CCC_PHFps : public IConsole_Command {
public:
	CCC_PHFps(LPCSTR N) :
		IConsole_Command(N)
	{
	};
	virtual void	Execute(LPCSTR args)
	{
		float				step_count = (float)atof(args);
		clamp(step_count, 0.f, 200.f);
		ph_console::ph_step_time = 1.f / step_count;
		if (physics_world())
			physics_world()->SetStep(ph_console::ph_step_time);
	}
	virtual void	Status(TStatus& S)
	{
		xr_sprintf(S, "%3.5f", 1.f / ph_console::ph_step_time);
	}
};

class CCC_PHIterations : public CCC_Integer {
public:
	CCC_PHIterations(LPCSTR N) :
		CCC_Integer(N, &phIterations, 15, 50)
	{
	};
	virtual void	Execute(LPCSTR args)
	{
		CCC_Integer::Execute(args);
 		if (physics_world())
			physics_world()->StepNumIterations(phIterations);
	}
};


void CCC_RegisterCommands()
{
	// options
	g_OptConCom.Init();

	// hud
	psHUD_Flags.set(HUD_CROSSHAIR, true);
	psHUD_Flags.set(HUD_WEAPON, true);
	psHUD_Flags.set(HUD_DRAW, true);
	psHUD_Flags.set(HUD_INFO, true);

	g_uCommonFlags.zero();
	g_uCommonFlags.set(flAiUseTorchDynamicLights, TRUE);
	
 	CMD1(CCC_MemStats, "stat_memory");

	// game
	CMD3(CCC_Mask,				"g_crouch_toggle", &psActorFlags, AF_CROUCH_TOGGLE);
 	CMD3(CCC_Mask,				"g_backrun", &psActorFlags, AF_RUN_BACKWARD);
	CMD4(CCC_Integer, "script_gc", &psLUA_GCSTEP, 0, 1000);

	CMD1(CCC_FlushLog,			"flush");		// flush log
	CMD1(CCC_ClearLog,			"clear_log");
 
	CMD3(CCC_Mask,				"hud_weapon",			&psHUD_Flags,	HUD_WEAPON);
	CMD3(CCC_Mask,				"hud_info",				&psHUD_Flags,	HUD_INFO);
	CMD3(CCC_Mask,				"hud_draw",				&psHUD_Flags,	HUD_DRAW);

	
	CMD3(CCC_Mask,				"hud_crosshair",		&psHUD_Flags,	HUD_CROSSHAIR);
	CMD3(CCC_Mask,				"hud_crosshair_dist",	&psHUD_Flags,	HUD_CROSSHAIR_DIST);


	CMD4(CCC_Float,				"hud_fov",				&psHUD_FOV_def,		0.1f,	1.0f);
	CMD4(CCC_Float,				"fov", &g_fov, 5.0f, 120.0f);


	// Physics
	CMD1(CCC_PHFps,				"ph_frequency"																					);
	CMD1(CCC_PHIterations,		"ph_iterations"																					);
	 
	CMD3(CCC_Mask,				"g_autopickup",			&psActorFlags,	AF_AUTOPICKUP);
	CMD3(CCC_Mask,				"g_dynamic_music",		&psActorFlags,	AF_DYNAMIC_MUSIC);
 	
	CMD3(CCC_Mask,				"cl_dynamiccrosshair",	&psHUD_Flags,	HUD_CROSSHAIR_DYNAMIC);
	CMD1(CCC_MainMenu,			"main_menu"				);


	CMD3(CCC_Mask,				"ai_use_torch_dynamic_lights",	&g_uCommonFlags, flAiUseTorchDynamicLights);

	CMD4(CCC_Float,				"con_sensitive",			&g_console_sensitive,	0.01f, 1.0f );
	CMD4(CCC_Integer,			"wpn_aim_toggle",			&b_toggle_weapon_aim, 0, 1);

	CMD4(CCC_Integer,			"g_sleep_time",			&psActorSleepTime,			1,		24		);
	CMD4(CCC_Integer,			"ai_use_old_vision",	&g_ai_use_old_vision, 0, 1);
	CMD4(CCC_Float,				"ai_aim_predict_time",	&g_aim_predict_time, 0.f, 10.f);

	if (g_dedicated_server)
	{
		extern float g_ai_aim_min_speed;
		CMD4(CCC_Float, "ai_aim_min_speed", &g_ai_aim_min_speed, 0.f, 10.f * PI);

		extern float g_ai_aim_min_angle;
		CMD4(CCC_Float, "ai_aim_min_angle", &g_ai_aim_min_angle, 0.f, 10.f * PI);

		extern float g_ai_aim_max_angle;
		CMD4(CCC_Float, "ai_aim_max_angle", &g_ai_aim_max_angle, 0.f, 10.f * PI);
	}

	CMD3(CCC_String,    "slot_0",				g_quick_use_slots[0], 32);
	CMD3(CCC_String,    "slot_1",				g_quick_use_slots[1], 32);
	CMD3(CCC_String,    "slot_2",				g_quick_use_slots[2], 32);
	CMD3(CCC_String,    "slot_3",				g_quick_use_slots[3], 32);

	CMD4(CCC_Integer,	"keypress_on_start",	&g_keypress_on_start, 0, 1);

    CMD3(CCC_Mask, "g_3d_icons_inv", &psActorFlags, AF_3D_ICONS_INV);
    CMD4(CCC_Integer, "3d_icons_adjust", &g_Adjust3dIcon, 0, 1);
    CMD4(CCC_Float, "3d_icons_adjust_value", &g_Adjust3dIconValue, 0.f, 10.f);
    CMD4(CCC_Integer, "heli_engine_sound", &g_HeliEngineSound, 0, 1);

	register_mp_console_commands				();
}