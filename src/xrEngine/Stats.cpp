#include "stdafx.h"
#include "GameFont.h"

#include "../xrcdb/ISpatial.h"
#include "IGame_Persistent.h"
#include "render.h"
#include "xr_object.h"

#include "../Include/xrRender/DrawUtils.h"
#include "IGame_Level.h"
#include "../Include/xrRender/UIRender.h"
#include "../Include/xrRender/UIShader.h"

#pragma warning(disable: 4995)
#pragma warning(disable: 4996)

int		g_ErrorLineCount	= 15;
Flags32 g_stats_flags		= {0};

// stats
DECLARE_RP(Stats);

class	optimizer	{
	float	average_	;
	BOOL	enabled_	;
public:
	optimizer	()		{
		average_	= 30.f;
//		enabled_	= TRUE;
//		disable		();
		// because Engine is not exist
		enabled_	= FALSE;
	}

	BOOL	enabled	()	{ return enabled_;	}
	void	enable	()	{ if (!enabled_)	{ Engine.External.tune_resume	();	enabled_=TRUE;	}}
	void	disable	()	{ if (enabled_)		{ Engine.External.tune_pause	();	enabled_=FALSE; }}
	void	update	(float value)	{
		if (value < average_*0.7f)	{
			// 25% deviation
			enable	();
		} else {
			disable	();
		};
		average_	= 0.99f*average_ + 0.01f*value;
	};
};
static	optimizer	vtune;

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////
BOOL			g_bDisableRedText	= FALSE;


// Не нужно плодить потоки !
#	include <psapi.h>
u64 LastUpdateMemory = 0;
size_t saved_memory = 0;
static CTimer dwMemoryTimer;

size_t GetHeapMemory()
{
	if (dwMemoryTimer.GetElapsed_ticks() == 0)
		dwMemoryTimer.Start();

	if (LastUpdateMemory < dwMemoryTimer.GetElapsed_ms())
	{
		PROCESS_MEMORY_COUNTERS_EX pmc;
		GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc));
		saved_memory = pmc.PrivateUsage;
		LastUpdateMemory = dwMemoryTimer.GetElapsed_ms() + 1000;
 	}
 
	return saved_memory;
}
 
CStats::CStats	()
{
	fFPS				= 30.f;
	fRFPS				= 30.f;
	fTPS				= 0;
	pFont				= 0;
	fMem_calls			= 0;
	RenderDUMP_DT_Count = 0;
	Device.seqRender.Add		(this,REG_PRIORITY_LOW-1000);
}

CStats::~CStats()
{
	Device.seqRender.Remove		(this);
	xr_delete		(pFont);
}

void _draw_cam_pos(CGameFont* pFont)
{
	float sz		= pFont->GetHeight();
	pFont->SetHeightI(0.02f);
	pFont->SetColor	(0xffffffff);
	pFont->Out		(10, 100, "CAMERA POSITION  : [%3.2f,%3.2f,%3.2f]",VPUSH(Device.vCameraPosition));
	//pFont->Out		(10, 32, "CAMERA DIRECTION : [%3.2f,%3.2f,%3.2f]", VPUSH(Device.vCameraDirection));
 
	pFont->SetHeight(sz);
	pFont->OnRender	();
}

template <typename T>
inline T lerp(T a, T b, float t)
{
	return a + (b - a) * t;
}

void drawStatParam(CGameFont* F, LPCSTR text)
{
	F->SetColor(color_rgba(128, 128, 192, 255));
	F->OutNext(text);
}


void drawStatParamBy(CGameFont* F, CStats* stats, LPCSTR text, u32 calls)
{
 	F->SetColor(color_rgba(0, 255, 0, 255));
 	F->OutNext(text, calls);
};
void drawStatParamBy(CGameFont* F, CStats* stats, LPCSTR text, u32 c1, u32 c2)
{
	F->SetColor(color_rgba(0, 255, 0, 255));
	F->OutNext(text, c1,c2);
};

void drawStatFPS(CGameFont* F, CStats* stats, LPCSTR text, float stat)
{
	if (stat < 30)
		F->SetColor(color_rgba(255, 0, 0, 255));
	else
	if (stat < 60)
		F->SetColor(color_rgba(0, 0, 255, 255));
	else
		F->SetColor(color_rgba(0, 255, 0, 255));

	F->OutNext(text, stat);
};


u32 SetupColor(float stat, float MAX_STAT)
{
	u32 color = 0;
	 
	// Градиент: от зеленого к красному через желтый
	float t = float(stat - MAX_STAT * 2) / float(MAX_STAT * 2); // [0..1]

	// Зеленый (0,200,0) -> Желтый (255,200,0) -> Красный (255,0,0)
	int r = int(lerp(0.f, 255.f, t));          // 0 -> 255
	int g = int(lerp(255.f, 0.f, t));          // 255 -> 0
	int b = 0;

	color = color_rgba(r, g, b, 255);
 	return color;
}


void drawStatParamByMS(float MAX_STATS, CGameFont* F, CStats* stats, LPCSTR text ,float stat)
{
	F->SetColor(SetupColor(stat, MAX_STATS));
 	F->OutNext(text, stat);
};


void drawStatParamByMS(float MAX_STATS, CGameFont* F, CStats* stats, LPCSTR text , float stat, float stat2)
{
	//F->SetColor(SetupColor(stat, MAX_STATS));
	F->SetColor(color_argb(255, 64, 255, 64));
	F->OutNext(text, stat, stat2);
};

void drawStatParamByMS(float MAX_STATS, CGameFont* F, CStats* stats, LPCSTR text , float stat, u32 stat2, float stat3)
{
	F->SetColor(SetupColor(stat, MAX_STATS));
	F->OutNext(text, stat, stat2, stat3);
};

extern float FPS = 0;
extern int StatsOneSecond;
extern float StatsCurrentHeight = 1024;
extern u64 LuaMemoryAfterGC = 0;


void CStats::DrawBackground()
{
	if (g_dedicated_server)		return;
 	if (!shader_background)
	{
		shader_background = xr_new< FactoryPtr<IUIShader> >();
		(*shader_background)->create("hud\\default", "ui\\ui_console"); // "ui\\ui_empty"
	}

	// Рендерим картинку на задней части статов
	auto DrawRect = [&](Frect const& r, u32 color)
		{
			UIRender->PushPoint(r.x1, r.y1, 0.0f, color, 0.0f, 0.0f);
			UIRender->PushPoint(r.x2, r.y1, 0.0f, color, 1.0f, 0.0f);
			UIRender->PushPoint(r.x2, r.y2, 0.0f, color, 1.0f, 1.0f);

			UIRender->PushPoint(r.x1, r.y1, 0.0f, color, 0.0f, 0.0f);
			UIRender->PushPoint(r.x2, r.y2, 0.0f, color, 1.0f, 1.0f);
			UIRender->PushPoint(r.x1, r.y2, 0.0f, color, 0.0f, 1.0f);
		};

 	static u32 AlphaU32   = u32(255 * 0.75f);
	static u32 back_color = color_rgba(20, 20, 20, AlphaU32);
  	Frect r;
	r.set(float(Device.TargetWidth - 385), 10.0f, float(Device.TargetWidth) - 10, StatsCurrentHeight );

	UIRender->SetShader(**shader_background);
	UIRender->StartPrimitive(6, IUIRender::ptTriList, IUIRender::pttTL);

	DrawRect(r, back_color);
	UIRender->FlushPrimitive();
}

void CStats::Show()
{
	bool any_flag = psDeviceFlags.test(rsStatistic_Advanced) || psDeviceFlags.test(rsStatistic_fps) || psDeviceFlags.test(rsStatistic);

	// Background Rendered
	if (any_flag)
		DrawBackground();  

	// Stats Collection
 	bool need_stop = StatsOneSecond < 1;
 	if (OldShowTime < Device.dwTimeGlobal)
	{
		OldShowTime = Device.dwTimeGlobal + 1000;
		need_stop = true;
 	}


	{
		float mem_count = float(Memory.stat_calls);
		if (mem_count > fMem_calls)	fMem_calls = mem_count;
		else						fMem_calls = .9f * fMem_calls + .1f * mem_count;
		Memory.stat_calls = 0;
	}

	////////////////////////////////////////////////
	if (g_dedicated_server) return;
	////////////////////////////////////////////////


	// Stop timers
	if (need_stop)
	{
		for (auto& stat : FrameTicks)
 			stat.second.FrameEnd();
 
 		EngineFrame.FrameEnd();
		EngineMTFrame.FrameEnd();
		EngineMTFrameSCore.FrameEnd();

		Sheduler.FrameEnd();
		ShedulerLow.FrameEnd();

		UpdateClient.FrameEnd();
		Physics.FrameEnd();
		ph_collision.FrameEnd();
		ph_core.FrameEnd();
		Animation.FrameEnd();
		AI_Think.FrameEnd();
		AI_Range.FrameEnd();
		AI_Path.FrameEnd();
		AI_Node.FrameEnd();
		AI_Vis.FrameEnd();
		AI_Vis_Query.FrameEnd();
		AI_Vis_RayTests.FrameEnd();

		RenderTOTAL.FrameEnd();
		RenderCALC.FrameEnd();
		RenderCALC_HOM.FrameEnd();
		
		RenderDUMP.FrameEnd();
		RenderDUMP_Second.FrameEnd();

		RenderDUMP_RT.FrameEnd();

		RenderDUMP_SKIN.FrameEnd();
		RenderDUMP_Wait.FrameEnd();
		RenderDUMP_Wait_S.FrameEnd();
		RenderDUMP_HUD.FrameEnd();
		RenderDUMP_Glows.FrameEnd();
		RenderDUMP_Lights.FrameEnd();
		RenderDUMP_WM.FrameEnd();
		RenderDUMP_DT_VIS.FrameEnd();
		RenderDUMP_DT_Render.FrameEnd();
		RenderDUMP_DT_Cache.FrameEnd();
		RenderDUMP_Pcalc.FrameEnd();
		RenderDUMP_Scalc.FrameEnd();
		RenderDUMP_Srender.FrameEnd();

		Sound.FrameEnd();
		Input.FrameEnd();
		clRAY.FrameEnd();
		clBOX.FrameEnd();
		clFRUSTUM.FrameEnd();

		netClient1.FrameEnd();
		netClient2.FrameEnd();
		netServer.FrameEnd();

		netClientCompressor.FrameEnd();
		netServerCompressor.FrameEnd();

		TEST0.FrameEnd();
		TEST1.FrameEnd();
		TEST2.FrameEnd();
		TEST3.FrameEnd();
 
		RenderTOTAL_Real.FrameEnd();
		RenderMain.FrameEnd();
		RenderMain_Calcualte.FrameEnd();

		RenderMainVIS_Static.FrameEnd();
		RenderMainVIS_Dynamic.FrameEnd();
		RenderSun.FrameEnd();
		RenderLights.FrameEnd();
 		Render_dsgHUD_UI.FrameEnd();
 		Render_postprocess.FrameEnd();
 
		NetworkSpawnCreate_xrEngine.FrameEnd();
		NetworkSpawn.FrameEnd();
		NetworkSpawn_ProcessCSE.FrameEnd();
		NetworkRelcase.FrameEnd();

   
		Particles_update_Time.FrameEnd();
		Particles_render_Time.FrameEnd();


 		ThreadParticles.FrameEnd();
 

		OnFrame1.FrameEnd();
		OnFrame2.FrameEnd();
		OnFrame3.FrameEnd();
		OnFrame4.FrameEnd();
		
		// UpdateCL DATA !!!!
		UpdateClientPH.FrameEnd();
		UpdateClientUnsorted.FrameEnd();
		UpdateClientA.FrameEnd();
		UpdateClientAI_mutant.FrameEnd();
		UpdateClientAI.FrameEnd();
		UpdateClientInv.FrameEnd();

		RenderSubspace.FrameEnd();
		RenderWaterReflection.FrameEnd();
		RenderDUMP_DX.FrameEnd();
		Render_forward.FrameEnd();

	}

	///////////////////////////////////////////////////
	/////////////// TIMERS END
	//////////////////////////////////////////////////

	if (!pFontGame)
		pFontGame = xr_new<CGameFont>("ui_font_graffiti19_russian", CGameFont::fsDeviceIndependent);

	if (!rendering_data.empty())
	{
		for (auto& TEXT : rendering_data)
		{
			RenderTextAtPos(TEXT.world_pos, TEXT.color, TEXT.text);
		}
		rendering_data.clear();
	}


 	CGameFont& F = *pFontGame;
	extern float		f_base_size; 
	F.SetHeightI(f_base_size);

	pFontGame->OutSet(100, 10); 

	if (any_flag)
	{
 		pFontGame->SetHeightI(f_base_size);
		F.SetColor(color_rgba(128, 128, 192, 255));
		F.OutSet(Device.TargetWidth - 375, 20);
	}
 

	if (psDeviceFlags.test(rsStatistic_Advanced))
	{
		F.SetColor(color_rgba(128, 128, 192, 255));
		F.OutNext("FPS:   %3.0f", fFPS);

		string128 tmp;
		sprintf_s(tmp, "Memory: %u mb", u32(GetHeapMemory() / 1024 / 1024));
		pFontGame->OutNext(tmp);

		sprintf_s(tmp, "Memory Lua: %u mb", LuaMemoryAfterGC);
		pFontGame->OutNext(tmp);

		drawStatParam(pFontGame, "----------------");

		drawStatParamByMS(10, pFontGame, this, "EngineFrame:		%2.4fms", EngineFrame.result);
		drawStatParamByMS(10, pFontGame, this, "Engine WaitTasks:     %2.4fms", EngineMTFrame.result);

		drawStatParam(pFontGame, "----------------");
		drawStatParamByMS(6, pFontGame, this, "Render:				%2.4fms", RenderTOTAL_Real.result);

		drawStatParam(pFontGame, "----------------");
		drawStatParamByMS(1, pFontGame, this, "Render Wait Gpus:	%2.4fms", RenderDUMP_Wait_S.result);

		drawStatParam(pFontGame, "----------------");

		// drawStatParamByMS(1, pFontGame, this, "Render Build Total:		%2.4fms", RenderMain.result);
		drawStatParamByMS(1, pFontGame, this, "Render Water Reflaction: %2.4fms", RenderWaterReflection.result);
		drawStatParamByMS(1, pFontGame, this, "Render Build Static(MT):	%2.4fms", RenderMainVIS_Static.result);
		drawStatParamByMS(1, pFontGame, this, "Render Build Dynamic:	%2.4fms", RenderMainVIS_Dynamic.result);
		drawStatParamByMS(1, pFontGame, this, "Render Build Subspace:	%2.4fms", RenderSubspace.result);

		drawStatParamByMS(3, pFontGame, this, "Render GPU Draw:	%2.4fms",		RenderDUMP.result);
		drawStatParamByMS(1, pFontGame, this, "Render GPU Real Draw: %2.4fms",  RenderDUMP_DX.result);


		drawStatParam(pFontGame, "----------------");
		drawStatParamByMS(2, pFontGame, this, "R_Main_Sun:			%2.4fms", RenderSun.result);
		drawStatParamByMS(2, pFontGame, this, "R_Main_Lights:		%2.4fms", RenderLights.result);
		drawStatParamByMS(2, pFontGame, this, "R_Postprocess:		%2.4fms", Render_postprocess.result - Render_forward.result);
		drawStatParamByMS(2, pFontGame, this, "R_Particles:			%2.4fms", Particles_render_Time.result);


		drawStatParamByMS(1, pFontGame, this, "RDT_Ren:   %2.4fms", RenderDUMP_DT_Render.result);
		drawStatParamByMS(1, pFontGame, this, "RDT_Vis:   %2.4fms", RenderDUMP_DT_VIS.result);
		drawStatParamByMS(1, pFontGame, this, "RDT_Cache: %2.4fms", RenderDUMP_DT_Cache.result);

		float build_graph = RenderMainVIS_Static.result + RenderMainVIS_Dynamic.result + RenderWaterReflection.result;
		float render_graph = RenderDUMP.result + RenderDUMP_Second.result + RenderSun.result + RenderLights.result + Render_postprocess.result;

		drawStatParamByMS(20, pFontGame, this, "Render Total: %f ms", build_graph + render_graph + RenderDUMP_DT_Render.result);

		drawStatParam(pFontGame, "----------------");

#ifndef DEDICATED_SERVER
		u32 dcalls; u32 verts; u32 polys;

		m_pRenderStats->DrawCalls(dcalls);
		m_pRenderStats->DrawVerticy(verts);
		m_pRenderStats->DrawPoly(polys);
		drawStatParamBy(pFontGame, this, "Draw Calls(DPI):		%u", dcalls);
		drawStatParamBy(pFontGame, this, "Draw Vertex:			%u", verts);
		drawStatParamBy(pFontGame, this, "Draw Pollys:			%u", polys);
#endif

		drawStatParam(pFontGame, "----------------");

 		drawStatParamBy(pFontGame, this, "Particles Active:		%u", Device.Statistic->Particles_active);
  		drawStatParamBy(pFontGame, this, "Particles Rendered:   %u", Device.Statistic->Particles_rendering);
		drawStatParamBy(pFontGame, this, "Particles Updated:	%u", Device.Statistic->Particles_updating);
	}
	else if (psDeviceFlags.test(rsStatistic_fps) || psDeviceFlags.test(rsStatistic))
 	{		
  		drawStatFPS(pFontGame, this, "FPS:   %3.0f", fFPS);

		F.SetColor(color_rgba(128, 128, 192, 255));
		string128 tmp;
		sprintf_s(tmp, "Memory: %u mb", u32(GetHeapMemory() / 1024 / 1024));
		pFontGame->OutNext(tmp);
		sprintf_s(tmp, "Memory Lua: %d mb", LuaMemoryAfterGC);
		pFontGame->OutNext(tmp);

		F.SetColor(color_rgba(255, 0, 0, 255));
		drawStatParam(pFontGame, "------ENG-------");
	 	drawStatParamByMS(5, pFontGame, this, "Engine Frame:				%2.4fms", EngineFrame.result);
		drawStatParamByMS(5, pFontGame, this, "Engine WaitTasks (MT):		%2.4fms", EngineMTFrame.result);

		F.SetColor(color_rgba(255, 0, 0, 255));
		drawStatParam(pFontGame, "------REN-------");
		drawStatParamByMS(10, pFontGame, this,"Render:						%2.4fms", RenderTOTAL_Real.result);
		drawStatParamByMS(2, pFontGame, this, "Build Static Graph(MT):		%2.4fms", RenderMainVIS_Static.result);
		drawStatParamByMS(2, pFontGame, this, "Build Dynamic Graph:			%2.4fms", RenderMainVIS_Dynamic.result);

 		drawStatParamByMS(2, pFontGame, this, "Lighting:					%2.4fms", RenderSun.result+ RenderLights.result);
 		drawStatParamByMS(2, pFontGame, this, "Combine: 					%2.4fms", Render_postprocess.result - Render_forward.result  );
		drawStatParamByMS(2, pFontGame, this, "Particles:		  %2.4fms | %2.4fms", Particles_update_Time.result, Particles_render_Time.result);
		drawStatParamBy(pFontGame, this,	  "Particles u/r:				%u|%u",   Device.Statistic->Particles_rendering, Device.Statistic->Particles_updating);
 

		drawStatParam(pFontGame, "------DRAW-------");
		drawStatParamByMS(2, pFontGame, this, "GPU Draw:			%2.2fms/%2.2fms", RenderDUMP.result, RenderDUMP_DX.result);
 		drawStatParamByMS(2, pFontGame, this, "GPU Draw(RENDER CALL): %2.2f Percent", float ( RenderDUMP_DX.result / RenderDUMP.result) * 100 );
 
		if (psDeviceFlags.test(rsStatistic_fps))
		{
			drawStatParam(pFontGame, "----------------");
			drawStatParam(pFontGame, "Networking:");
			if (g_pGameLevel != nullptr)
				g_pGameLevel->OnStatsNetwork(pFontGame);

		}


		if (g_pGamePersistent->Environment().Current[0] && g_pGamePersistent->Environment().Current[1])
		{
			drawStatParam(pFontGame, "---- WEATHER ----");

    		drawStatParam(pFontGame, g_pGamePersistent->Environment().Current[0]->m_cfg_file.c_str());
			drawStatParam(pFontGame, g_pGamePersistent->Environment().Current[1]->m_cfg_file.c_str());

 			sprintf(tmp, "Weather Indentify: %s | %s",
				g_pGamePersistent->Environment().Current[0]->m_identifier.c_str(),
				g_pGamePersistent->Environment().Current[1]->m_identifier.c_str());
			drawStatParam(pFontGame, tmp);
		}

	}
	  
	StatsCurrentHeight = pFontGame->GetCurrent_Out_Y() + 18;

	if (psDeviceFlags.test(rsCameraPos))
	{
		_draw_cam_pos(pFontGame);
	}

	if (any_flag)
		pFontGame->OnRender();


	if (need_stop)
	{
		for (auto& stat : FrameTicks)
			stat.second.FrameStart();

   
		EngineFrame.FrameStart		();
		EngineMTFrame.FrameStart	();
		EngineMTFrameSCore.FrameStart();
		
		Sheduler.FrameStart			();	
		ShedulerLow.FrameStart		();
		UpdateClient.FrameStart		();	
		Physics.FrameStart			();	
		ph_collision.FrameStart		();
		ph_core.FrameStart			();
		Animation.FrameStart		();	
		AI_Think.FrameStart			();
		AI_Range.FrameStart			();
		AI_Path.FrameStart			();
		AI_Node.FrameStart			();
		AI_Vis.FrameStart			();
		AI_Vis_Query.FrameStart		();
		AI_Vis_RayTests.FrameStart	();
		
		RenderTOTAL.FrameStart		();
		RenderCALC.FrameStart		();
		RenderCALC_HOM.FrameStart	();

		RenderDUMP.FrameStart		();	
		RenderDUMP_Second.FrameStart();
		RenderDUMP_RT.FrameStart	();

		RenderDUMP_SKIN.FrameStart	();	
		RenderDUMP_Wait.FrameStart	();	
		RenderDUMP_Wait_S.FrameStart();	
		RenderDUMP_HUD.FrameStart	();	
		RenderDUMP_Glows.FrameStart	();	
		RenderDUMP_Lights.FrameStart();	
		RenderDUMP_WM.FrameStart	();	
		RenderDUMP_DT_VIS.FrameStart();	
		RenderDUMP_DT_Render.FrameStart();	
		RenderDUMP_DT_Cache.FrameStart();	
		RenderDUMP_Pcalc.FrameStart	();	
		RenderDUMP_Scalc.FrameStart	();	
		RenderDUMP_Srender.FrameStart();	
		
		Sound.FrameStart			();
		Input.FrameStart			();
		clRAY.FrameStart			();	
		clBOX.FrameStart			();
		clFRUSTUM.FrameStart		();
		
		netClient1.FrameStart		();
		netClient2.FrameStart		();
		netServer.FrameStart		();
		netClientCompressor.FrameStart();
		netServerCompressor.FrameStart();

		TEST0.FrameStart			();
		TEST1.FrameStart			();
		TEST2.FrameStart			();
		TEST3.FrameStart			();
 
		RenderTOTAL_Real.FrameStart();
		RenderMain.FrameStart();
		RenderMain_Calcualte.FrameStart();

		RenderMainVIS_Static.FrameStart();
		RenderMainVIS_Dynamic.FrameStart();

		RenderSun.FrameStart();
		RenderLights.FrameStart();

 
		Render_dsgHUD_UI.FrameStart();
 		Render_postprocess.FrameStart();
 
		NetworkSpawnCreate_xrEngine.FrameStart();
		NetworkSpawn.FrameStart();
		NetworkSpawn_ProcessCSE.FrameStart();
		NetworkRelcase.FrameStart();

		Particles_update_Time.FrameStart();
		Particles_render_Time.FrameStart();

 		ThreadParticles.FrameStart();
 
		OnFrame1.FrameStart();
		OnFrame2.FrameStart();
		OnFrame3.FrameStart();
		OnFrame4.FrameStart();


		UpdateClientPH.FrameStart();
		UpdateClientUnsorted.FrameStart();
		UpdateClientA.FrameStart();
		UpdateClientAI_mutant.FrameStart();
		UpdateClientAI.FrameStart();
		UpdateClientInv.FrameStart();

 		RenderSubspace.FrameStart();
		RenderWaterReflection.FrameStart();
		RenderDUMP_DX.FrameStart();
		Render_forward.FrameStart();

	}
	
	
	dwSND_Played = dwSND_Allocated = 0;
	Particles_starting = Particles_active = Particles_destroy = 0;
}


void	_LogCallback				(LPCSTR string)
{
	if (string && '!'==string[0] && ' '==string[1])
		Device.Statistic->errors.push_back	(shared_str(string));
}

CGameFont* FontRenderText = 0;
void CStats::OnDeviceCreate			()
{
	g_bDisableRedText				= strstr(Core.Params,"-xclsx")?TRUE:FALSE;

	if (!g_dedicated_server)
	{
		pFont = xr_new<CGameFont>("stat_font", CGameFont::fsDeviceIndependent);
		FontRenderText = xr_new<CGameFont>("ui_font_arial_14", CGameFont::fsDeviceIndependent);
	}

	if(!pSettings->section_exist("evaluation")
		||!pSettings->line_exist("evaluation","line1")
		||!pSettings->line_exist("evaluation","line2")
		||!pSettings->line_exist("evaluation","line3") )
		FATAL	("");

	eval_line_1 = pSettings->r_string_wb("evaluation","line1");
	eval_line_2 = pSettings->r_string_wb("evaluation","line2");
	eval_line_3 = pSettings->r_string_wb("evaluation","line3");
}

void CStats::OnDeviceDestroy		()
{
	SetLogCB(0);
	xr_delete	(pFont);
}

void CStats::OnRender				()
{
}



static float mid_size = 0.097f;
static float fontsize = 15.0f;
static float upsize = 0.33f;

void CStats::RenderTextAtPos(Fvector world_pos, u32 color, LPCSTR text)
{
	// 1. Преобразуем мировую позицию в clip space
	Fvector4 clip_pos;
	Device.mFullTransform.transform(clip_pos, world_pos);

	// 2. Отсекаем объекты за камерой
	if (clip_pos.w <= 0.0f)		return;

	// 3. Нормализуем координаты (делим на W)
	float ndc_x = clip_pos.x;
	float ndc_y = clip_pos.y;
	float ndc_z = clip_pos.z;

	// Проверка: если вне экрана [-1..1]
	if (ndc_x < -1.f || ndc_x > 1.f || ndc_y < -1.f || ndc_y > 1.f)
		return;

	// 4. Конвертируем в экранные координаты
	float screen_x = (1.f + ndc_x) * 0.5f * Device.dwWidth;
	float screen_y = (1.f - ndc_y) * 0.5f * Device.dwHeight;

	// 5. Вывод текста
	CGameFont* font = FontRenderText;
	if (!font)	return;

	//	Msg("World Pos Render : %f, %f, %f | Screen[%f, %f]", VPUSH(world_pos), screen_x, screen_y);

	font->SetAligment(CGameFont::alCenter);
	font->SetColor(color);
	font->Out(screen_x, screen_y, text);

	font->OnRender();
}

void CStats::AddToListRendering(Fvector world_pos, u32 color, LPCSTR text)
{
	DataRender data;
	data.world_pos = world_pos;
	data.color = color;
	sprintf(data.text, "%s", text);
	rendering_data.emplace_back(data);
}