#include "stdafx.h"
#include "../xrCDB/frustum.h"

#pragma warning(disable:4995)

#define MMNOSOUND
#define MMNOMIDI
#define MMNOAUX
#define MMNOMIXER
#define MMNOJOY
#include <mmsystem.h>
  
#pragma warning(default:4995)

#include "x_ray.h"
#include "render.h"

#include "igame_persistent.h"
#include <chrono>

ENGINE_API CRenderDevice Device;
ENGINE_API CLoadScreenRenderer load_screen_renderer;

// NEW For ImGUI Commit
extern ENGINE_API int g_current_renderer;
// need for imgui
static INT64 g_Time = 0;
static INT64 g_TicksPerSecond = 0;


ENGINE_API BOOL g_bRendering = FALSE; 

BOOL		g_bLoaded = FALSE;
ref_light	precache_light = 0;

ENGINE_API extern int NeedSetFont = 0;

extern bool DeviceIsPlaying;

bool IsMainMenuActive()
{
	return g_pGamePersistent && g_pGamePersistent->m_pMainMenu && g_pGamePersistent->m_pMainMenu->IsActive();
}


BOOL CRenderDevice::Begin	()
{
	OPTICK_EVENT ("RENDER BEGIN")
	switch (m_pRender->GetDeviceState())
	{
	case IRenderDeviceRender::dsOK:
		break;

	case IRenderDeviceRender::dsLost:
		// If the device was lost, do not render until we get it back
		Sleep(33);
		return FALSE;
		break;

	case IRenderDeviceRender::dsNeedReset:
		// Check if the device is ready to be reset
		Reset();
		break;

	default:
		R_ASSERT(0);
	}

	m_pRender->Begin();
  	g_bRendering = TRUE;
	return		TRUE;
}

void CRenderDevice::Clear	()
{
	m_pRender->Clear();
}

ENGINE_API extern int OnImguiSecondRender = 0;


extern void ImGui_NewFrame();
extern void ImGui_EndFrame();
extern void ImGUI_OnRender();


void CRenderDevice::End(void)
{
	if (dwPrecacheFrame)
	{
		::Sound->set_master_volume(0.f);
		dwPrecacheFrame--;

		if (0 == dwPrecacheFrame)
		{
			m_pRender->updateGamma();

			if (precache_light) precache_light->set_active(false);
			if (precache_light) precache_light.destroy();
			::Sound->set_master_volume(1.f);

			m_pRender->ResourcesDestroyNecessaryTextures();
			Memory.mem_compact();
			Msg("* MEMORY USAGE: %d K", Memory.mem_usage() / 1024);
			Msg("* End of synchronization active [%s]", b_is_Active? "true":"false");
		}
	}
 
#if defined(STATICRENDER_R4)
	extern BOOL g_appLoaded;
 	if (g_appLoaded && imgui_stage != EditorStage::None && OnImguiSecondRender == 0)
	{
		OPTICK_EVENT("RENDER Imgui On Render - > End")
			
		// ImGUI
		ImGUI_OnRender();
 		ImGui_EndFrame();
	}
#endif

	g_bRendering = FALSE;
	// end scene
		

	OPTICK_EVENT("RENDER:: Waiting GPU")
  	m_pRender->End();
};

volatile u32	mt_Thread_marker		= 0x12345678;

#include "igame_level.h"
void CRenderDevice::PreCache	(u32 amount, bool b_draw_loadscreen, bool b_wait_user_input)
{
	if (m_pRender->GetForceGPU_REF()) 
		amount=0;
 
	if (g_dedicated_server)
		amount = 0;
 
	// Msg			("* PCACHE: start for %d...",amount);
	dwPrecacheFrame	= dwPrecacheTotal = amount;
	if (amount && !precache_light && g_pGameLevel && g_loading_events.empty()) {
		precache_light					= ::Render->light_create();
		precache_light->set_shadow		(false);
		precache_light->set_position	(vCameraPosition);
		precache_light->set_color		(255,255,255);
		precache_light->set_range		(5.0f);
		precache_light->set_active		(true);
	}

	if(amount && b_draw_loadscreen && load_screen_renderer.b_registered==false)
	{
		load_screen_renderer.start	(b_wait_user_input);
	}
}

ENGINE_API xr_list<LOADING_EVENT>			g_loading_events;

extern ENGINE_API float psHUD_FOV;
void CRenderDevice::UpdateMatrixView()
{
	if (dwPrecacheFrame)
	{
		float factor = float(dwPrecacheFrame) / float(dwPrecacheTotal);
		float angle = PI_MUL_2 * factor;
		vCameraDirection.set(_sin(angle), 0, _cos(angle));	vCameraDirection.normalize();
		vCameraTop.set(0, 1, 0);
		vCameraRight.crossproduct(vCameraTop, vCameraDirection);

		mView.build_camera_dir(vCameraPosition, vCameraDirection, vCameraTop);
	}

	// Matrices
	mFullTransform.mul(mProject, mView);
	m_pRender->SetCacheXform(mView, mProject);
	mInvFullTransform.invert44(mFullTransform);

	mView_hud_old = mView_hud;
	mProject_hud_old = mProject_hud;
	mFullTransform_hud_old = mFullTransform_hud;

	mView_old = mView_saved;
	mProject_old = mProject_saved;
	mFullTransform_old = mFullTransform_saved;

	m_pRender->SetCacheXformOld(mView_old, mProject_old);

	mProject_hud.build_projection(deg2rad(psHUD_FOV * Device.fFOV), Device.fASPECT, Device.fHUDViewportNear, g_pGamePersistent->Environment().CurrentEnv->far_plane);

	mView_hud.set(mView);
	mFullTransform_hud.mul(mProject_hud, mView_hud);

	mView_saved = mView;
	mProject_saved = mProject;
	mFullTransform_saved = mFullTransform;

    vCameraPosition_saved = vCameraPosition;
    vCameraDirection_saved = vCameraDirection;
    vCameraRight_saved = vCameraRight;
    vCameraTop_saved = vCameraTop;
}

void UpdateFPS()
{
 	// calc FPS & TPS
	if (Device.fTimeDelta > EPS_S)
	{
		float fps = 1.f / Device.fTimeDelta;
 		float fOne = 0.3f;
		float fInv = 1.f - fOne;
		Device.Statistic->fFPS = fInv * Device.Statistic->fFPS + fOne * fps;
 		if (Device.Statistic->RenderTOTAL.result > EPS_S)
		{
			u32	rendered_polies = Device.m_pRender->GetCacheStatPolys();
			Device.Statistic->fTPS = fInv * Device.Statistic->fTPS + fOne * float(rendered_polies) / (Device.Statistic->RenderTOTAL.result * 1000.f);
			Device.Statistic->fRFPS = fInv * Device.Statistic->fRFPS + fOne * 1000.f / Device.Statistic->RenderTOTAL.result;
		}
 	}
}

#include "FPSLocker.h"
FPS_Locker FPSLimitter;

extern bool g_dedicated_enable_60_fps = false;

void CRenderDevice::on_deffered()
{
	if (Device.ModelDefferClear)
	{
		OPTICK_EVENT("IGamePersistent:: ModelDefferClear");
		Device.ModelDefferClear();
	}

	if (g_pGamePersistent)
	{
		g_pGamePersistent->UpdateParticlesDeffer();
	}

	if (g_pGameLevel)
	{
		g_pGameLevel->BeforeFrame(); // Script GC OFF

		OPTICK_EVENT("Objects Relcase");
		g_pGameLevel->DefferedDestroy();
	}
}

extern bool process_in_one_thread = false;

void CRenderDevice::on_idle		()
{
  	OPTICK_FRAME("X-Ray Main Thread");
  
 	if (!b_is_Ready) { Sleep(100); return; }

 	g_bEnableStatGather	= (psDeviceFlags.test(rsStatistic) || psDeviceFlags.test(rsStatistic_fps) || psDeviceFlags.test(rsStatistic_Advanced) );
 
	if(g_loading_events.size())
	{
		if( g_loading_events.front()() )
			g_loading_events.pop_front();
		pApp->LoadDraw				();
		return;
	}
	 		
	// se7kills : Удаление всего отлажено !
	on_deffered();

	// se7kills : Запускаем таски в начале кадра !
	if (!process_in_one_thread)
 		secondary_tasks.run(&XRay::Threading::RunTasksPreRender);
 	else
 		XRay::Threading::RunTasksPreRender();
 
	// Se7kills : Обновлятор OnFrame, UpdateCL и тд
 	FrameMove						( );
	UpdateMatrixView				( );
		
	// se7kills: Запускаем Таски когда есть Render !
	if (!process_in_one_thread)
 		secondary_tasks.run(&XRay::Threading::RunTasksOnRender);
 	else
 		XRay::Threading::RunTasksOnRender();
  
	if (b_is_Active && !g_dedicated_server)
	{
		Device.Statistic->RenderTOTAL_Real.Begin();
 		if (Begin())
		{
			{
				OPTICK_EVENT("seq->OnRender");
				seqRender.Process(rp_Render);
			}

			{
				OPTICK_EVENT("Statistic Show");
				Statistic->Show();
			}

  			End();
 		}
		Device.Statistic->RenderTOTAL_Real.End();
	}

	// se7kills : ждем задачи
	if (!process_in_one_thread)
	{
		OPTICK_EVENT("WAIT TASK");
		Device.Statistic->EngineMTFrame.Begin();
		secondary_tasks.wait();
		Device.Statistic->EngineMTFrame.End();
	}

	if (g_dedicated_server)	
		FPSLimitter.Wait();
}

extern bool StartCapture = false;
void CaptureEvents()
{
	static bool isCaputer = false;

	if (StartCapture && !isCaputer)
	{
		StartCapture = false;
		isCaputer = true;
		OPTICK_START_CAPTURE();
		Msg("* Optick capture started !");
	}

	if (StartCapture && isCaputer)
	{
		StartCapture = false;
		isCaputer = false;
		OPTICK_STOP_CAPTURE();
		OPTICK_SAVE_CAPTURE("optick_capture");

		Msg("$ Optick capture saved !");
	}
}

void CRenderDevice::message_loop()
{
	MainThreadID = GetCurrentThreadId();
	 
#ifndef DEDICATED_SERVER
	MSG						msg;
    PeekMessage				(&msg, NULL, 0U, 0U, PM_NOREMOVE );

	while (msg.message != WM_QUIT)
	{
		if (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
			continue;
		}

		CaptureEvents();
		on_idle();
	}
#else 
	while(DeviceIsPlaying)
 	{
		CaptureEvents();
   		on_idle();
    }
#endif

	
	OPTICK_STOP_THREAD();
}

void CRenderDevice::Run			()
{
 	g_bLoaded		= FALSE;
	Log				("Starting engine...");
	log_vminfo();
 	
	// Startup timers and calculate timer delta
	dwTimeGlobal				= 0;
	Timer_MM_Delta				= 0;
	{
		u32 time_mm			= timeGetTime	();
		while (timeGetTime()==time_mm);			// wait for next tick
		u32 time_system		= timeGetTime	();
		u32 time_local		= TimerAsync	();
		Timer_MM_Delta		= time_system-time_local;
	}

	// Message cycle
	seqAppStart.Process			(rp_AppStart);

 	// m_pRender->ClearTarget		();
	message_loop				();

	seqAppEnd.Process		(rp_AppEnd);

	secondary_tasks.wait();
	details_tasks.wait();
}

u32 app_inactive_time		= 0;
u32 app_inactive_time_start = 0;

void CRenderDevice::FrameMove()
{
	// ImGUI NewFrame
	ImGui_NewFrame();
 
	OPTICK_EVENT("FrameMove")
 
	{
		dwFrame++;

		Core.dwFrame = dwFrame;

		dwTimeContinual = TimerMM.GetElapsed_ms() - app_inactive_time;

		// Timer
		float fPreviousFrameTime = Timer.GetElapsed_sec();
		Timer.Start();	// previous frame
		fTimeDelta = 0.1f * fTimeDelta + 0.9f * fPreviousFrameTime;			// smooth random system activity - worst case ~7% error

		if (fTimeDelta>.1f)    
			fTimeDelta = .1f;							// limit to 15fps minimum

		if (fTimeDelta <= 0.f) 
			fTimeDelta = EPS_S + EPS_S;					// limit to 15fps minimum

		if(Paused())	
			fTimeDelta = 0.0f;

 		fTimeGlobal		= TimerGlobal.GetElapsed_sec();  
		
		u32	_old_global	= dwTimeGlobal;
		dwTimeGlobal	= TimerGlobal.GetElapsed_ms();
		dwTimeDelta		= dwTimeGlobal-_old_global;

		dwTimeGlobalTick = TimerGlobal.GetElapsed_ticks();
	}

	// Frame move
	Statistic->EngineFrame.Begin	(); 	
	Device.seqFrame.Process(rp_Frame);
 	g_bLoaded = TRUE;
 	Statistic->EngineFrame.End	();
 
	// Update FPS
	UpdateFPS();
}

extern int LoadedLevel;
extern int LoadedGame;
 
ENGINE_API BOOL bShowPauseString = TRUE;
#include "IGame_Persistent.h"

void CRenderDevice::Pause(BOOL bOn, BOOL bTimer, BOOL bSound, LPCSTR reason)
{
	static int snd_emitters_ = -1;
  
	if (!g_dedicated_server)
	{
		if (bOn)
		{
			if (!Paused())
				bShowPauseString = !xr_strcmp(reason, "li_pause_key_no_clip") ? FALSE : TRUE;

			if (bTimer && (!g_pGamePersistent || g_pGamePersistent->CanBePaused()))
			{
				g_pauseMngr.Pause(TRUE);
			}

			if (bSound && ::Sound) {
				snd_emitters_ = ::Sound->pause_emitters(true);
			}
		}
		else
		{
			if (bTimer && g_pauseMngr.Paused())
			{
				fTimeDelta = EPS_S + EPS_S;
				g_pauseMngr.Pause(FALSE);
			}

			if (bSound)
			{
				if (snd_emitters_ > 0) //avoid crash
				{
					snd_emitters_ = ::Sound->pause_emitters(false);
				}
			}
		}
	}
}

BOOL CRenderDevice::Paused()
{
	return g_pauseMngr.Paused();
};

extern int gAlvaysActive;

void DeactivateWindow()
{
	Device.b_is_Active = false;
	Device.seqAppDeactivate.Process(rp_AppDeactivate);
	ShowCursor(TRUE);
}

extern void HW_OnAppActivate(HWND& hwnd);
extern void HW_OnAppDeactivate(HWND& hwnd);

void CRenderDevice::OnWM_Activate(WPARAM wParam, LPARAM lParam)
{
	u16 fActive						= LOWORD(wParam);
	BOOL fMinimized					= (BOOL) HIWORD(wParam);
	BOOL bActive					= ((fActive != WA_INACTIVE) && (!fMinimized)) ? TRUE : FALSE;
	
	if (bActive!=Device.b_is_Active)
	{
  		Device.b_is_Active = bActive; 
 
		if (Device.b_is_Active)
		{
			Device.seqAppActivate.Process(rp_AppActivate);
#ifndef DEDICATED_SERVER
			HW_OnAppActivate(Device.m_hWnd);
#endif
			app_inactive_time += TimerMM.GetElapsed_ms() - app_inactive_time_start;
			ShowCursor(FALSE);
		}
		else	
		{
			app_inactive_time_start	= TimerMM.GetElapsed_ms();
			Device.seqAppDeactivate.Process(rp_AppDeactivate);
#ifndef DEDICATED_SERVER
			HW_OnAppDeactivate(Device.m_hWnd);
#endif
			ShowCursor				(TRUE);
		}
	}
}

CLoadScreenRenderer::CLoadScreenRenderer() : b_registered(false) { }

void CLoadScreenRenderer::start(bool b_user_input) 
{
	Device.seqRender.Add			(this, 0);
	b_registered					= true;
	b_need_user_input				= b_user_input;
}

void CLoadScreenRenderer::stop()
{
	if(!b_registered)				return;
	Device.seqRender.Remove			(this);
	pApp->destroy_loading_shaders	();
	b_registered					= false;
	b_need_user_input				= false;
}

void CLoadScreenRenderer::OnRender() 
{
	pApp->load_draw_internal();
}

