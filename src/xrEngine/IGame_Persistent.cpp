#include "stdafx.h"
#include "IGame_Persistent.h"
#include "environment.h"
#include "x_ray.h"
#include "IGame_Level.h"
#include "XR_IOConsole.h"
#include "Render.h"
#include "ps_instance.h"
#include "CustomHUD.h"
#include "perlin.h"
#include "ppl.h"

ENGINE_API	IGame_Persistent*		g_pGamePersistent	= NULL;

IGame_Persistent::IGame_Persistent	()
{
	RDEVICE.seqAppStart.Add			(this);
	RDEVICE.seqAppEnd.Add			(this);
	RDEVICE.seqFrame.Add			(this,REG_PRIORITY_HIGH+1, 0, "IGame_Persistent");
	RDEVICE.seqAppActivate.Add		(this);
	RDEVICE.seqAppDeactivate.Add	(this);

	m_pMainMenu						= NULL;
 	pEnvironment					= xr_new<CEnvironment>();

	// SSS
	PerlinNoise1D = xr_new<CPerlinNoise1D>(Random.randI(0, 0xFFFF));
	PerlinNoise1D->SetOctaves(2);
	PerlinNoise1D->SetAmplitude(0.66666f);

	Msg("IGameLevel Initialize");
	log_vminfo();
}

IGame_Persistent::~IGame_Persistent	()
{
	RDEVICE.seqFrame.Remove			(this);
	RDEVICE.seqAppStart.Remove		(this);
	RDEVICE.seqAppEnd.Remove			(this);
	RDEVICE.seqAppActivate.Remove	(this);
	RDEVICE.seqAppDeactivate.Remove	(this);

	xr_delete						(pEnvironment);
}

void IGame_Persistent::OnAppActivate		()
{
}

void IGame_Persistent::OnAppDeactivate		()
{
}

void IGame_Persistent::OnAppStart	()
{
	Environment().load				();
}

void IGame_Persistent::OnAppEnd		()
{
	Environment().unload			 ();
	OnGameEnd						();
	DEL_INSTANCE					(g_hud);    
}

void IGame_Persistent::PreStart		(LPCSTR op)
{
	string256						prev_type;
	params							new_game_params;
	xr_strcpy							(prev_type,m_game_params.m_game_type);
	new_game_params.parse_cmd_line	(op);

	// change game type
	if (0!=xr_strcmp(prev_type,new_game_params.m_game_type))
		OnGameEnd					();
}

void IGame_Persistent::Start		(LPCSTR op)
{
	string256						prev_type;
	xr_strcpy							(prev_type,m_game_params.m_game_type);
	m_game_params.parse_cmd_line	(op);
	// change game type
	if ((0!=xr_strcmp(prev_type,m_game_params.m_game_type))) 
	{
		if (*m_game_params.m_game_type)
			OnGameStart					();
		if(g_hud)
			DEL_INSTANCE			(g_hud);
	}
	else 
		UpdateGameType();
 
}

void IGame_Persistent::Disconnect	()
{
	destroy_particles					();
	if (g_hud)
		DEL_INSTANCE(g_hud);
}

void IGame_Persistent::OnGameStart()
{
 	Prefetch();
}

void IGame_Persistent::Prefetch()
{
	// prefetch game objects & models
	float	p_time		=			1000.f*Device.GetTimerGlobal()->GetElapsed_sec();
	u32	mem_0			=			Memory.mem_usage()	;

	Log				("Loading objects...");
 	
 	{
		pApp->LoadTitleInt("Prefetch Models", "", "");
		pApp->LoadDraw();
		Render->models_Prefetch();
 	}

	p_time				=			1000.f*Device.GetTimerGlobal()->GetElapsed_sec() - p_time;
	u32		p_mem		=			Memory.mem_usage() - mem_0	;

	Msg					("* [prefetch] time:    %d ms",	iFloor(p_time));
	Msg					("* [prefetch] memory:  %dKb",	p_mem/1024);
}

void IGame_Persistent::OnGameEnd	()
{
	ObjectPool.clear					();
}


void IGame_Persistent::UpdateParticlesDeffer()
{
	OPTICK_EVENT(__FUNCTION__);

	Device.Statistic->Particles_starting = ps_needtoplay.size();
	Device.Statistic->Particles_active = ps_active.size();
	Device.Statistic->Particles_destroy = ps_destroy.size();

	{

		for (auto PSI : ps_destroy)
		{
			PSI->PSI_internal_delete();
		}
		ps_destroy.clear();

		for (auto PSI : ps_needtoplay)
		{
			PSI->Play(false, false);
			PSI->dwTimeOfLastExecute = Device.dwTimeGlobal;
			PSI->dwTimeOfNextExecute = Device.dwTimeGlobal + 20;
		}
		ps_needtoplay.clear();
	}

	// Обновляем буферы партиклов !
	psActiveBuffer.clear();
	psRenderBuffer.clear();

	psActiveBuffer.reserve(4096);
	psRenderBuffer.reserve(4096);

	u32 Updated = 0;
	for (auto& PSI : ps_active)
	{
		if (PSI->m_lastIsRenderabled)
		{
			psRenderBuffer.push_back(PSI);
			Updated++;
		}
		else if (PSI->dwTimeOfNextExecute < Device.dwTimeGlobal)
		{
			psActiveBuffer.push_back(PSI);
			Updated++;
		}
	}

	Device.Statistic->Particles_updating = Updated;
}

// FastUpdate List
void IGame_Persistent::UpdateParticles()
{
	OPTICK_EVENT(__FUNCTION__);

	// Rendering 
	{
		OPTICK_EVENT("TASK PARTICLES RENDER");
		// Сколько прошло времени
		for (auto PSI : psRenderBuffer)
		{
			if (PSI == nullptr) continue;

			u32	  Elapsed = Device.dwTimeGlobal - PSI->dwTimeOfLastExecute;
			PSI->shedule_Update(Elapsed);

			// Обновляем время
			PSI->dwTimeOfNextExecute = Device.dwTimeGlobal + 20;
			PSI->dwTimeOfLastExecute = Device.dwTimeGlobal;
			PSI->m_lastIsRenderabled = false;
		}
	};


	// Slow Update List
 
	{
		OPTICK_EVENT("TASK PARTICLES SHEDULE");
		CTimer t; t.Start();
		for (auto PSI : psActiveBuffer)
		{
			if (PSI == nullptr) continue;

			u32 MinUpdate = 100;
			u32 MaxUpdate = 650;
			u32	dwUpdate = iFloor(MaxUpdate * PSI->shedule_Scale());
			clamp(dwUpdate, u32(MinUpdate), u32(MaxUpdate));

			// Сколько прошло времени
			u32	  Elapsed = Device.dwTimeGlobal - PSI->dwTimeOfLastExecute;
			PSI->shedule_Update(Elapsed);

			// Обновляем время
			PSI->dwTimeOfNextExecute = Device.dwTimeGlobal + dwUpdate;
			PSI->dwTimeOfLastExecute = Device.dwTimeGlobal;
			PSI->m_lastIsRenderabled = false;

			if (t.GetElapsed_ms() > 8)
				break;
		}
	}		
}

void IGame_Persistent::OnFrame		()
{
	if (!Device.Paused() || Device.dwPrecacheFrame)
	{
		OPTICK_EVENT("Enviroment::OnFrame");
		Environment().OnFrame();
	}
}

void IGame_Persistent::destroy_particles		()
{
 	ps_needtoplay.clear				();

	csCopy.lock();
 	for (auto& PSI : ps_destroy)
  		PSI->PSI_internal_delete();
 	ps_destroy.clear();
 
	// delete active particles
 	for (; !ps_active.empty();)
 		(*ps_active.begin())->PSI_internal_delete();
	csCopy.unlock();
}

void IGame_Persistent::OnAssetsChanged()
{
	Device.m_pRender->OnAssetsChanged(); //Resources->m_textures_description.Load();
}