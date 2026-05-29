#include "stdafx.h"

#include "../Include/xrRender/DrawUtils.h"
#include "render.h"
#include "IGame_Persistent.h"
#include "xr_IOConsole.h"

#include "factory_type.h"

void CRenderDevice::_Destroy	(BOOL bKeepTextures)
{
	//	DU->OnDeviceDestroy();

	// before destroy
	b_is_Ready					= FALSE;
	Statistic->OnDeviceDestroy	();
	::Render->destroy			();
	m_pRender->OnDeviceDestroy(bKeepTextures);
 
	Memory.mem_compact			();
}

#if defined(STATICRENDER_R4)  
 
#pragma warning(disable:4995)
#include <imgui.h>
#pragma warning(default:4995)

#endif


extern void ImGUI_DeviceDestroy();
void CRenderDevice::Destroy	(void) 
{
	// se7kills new threading pool
	imgui_stage = EditorStage::None;

	if (!b_is_Ready)				return;

	Log("Destroying Direct3D...");

	ShowCursor	(TRUE);
 	m_pRender->ValidateHW();

	_Destroy					(FALSE);

#if defined(STATICRENDER_R4) 
	ImGUI_DeviceDestroy();
#endif


	// real destroy
	m_pRender->DestroyHW();

	seqRender.R.clear			();
	seqAppActivate.R.clear		();
	seqAppDeactivate.R.clear	();
	seqAppStart.R.clear			();
	seqAppEnd.R.clear			();
	seqFrame. R.clear			();
 	seqDeviceReset.R.clear		();
 


	RenderFactory->DestroyRenderDeviceRender(m_pRender);
	m_pRender = 0;
	xr_delete					(Statistic);
}

#include "IGame_Level.h"
#include "CustomHUD.h"
extern BOOL bNeed_re_create_env;

extern ENGINE_API u32 ps_r_scale_mode			= 1;
extern ENGINE_API float ps_render_scale			= 1;
extern ENGINE_API u32 ps_render_scale_preset	= 0;
extern ENGINE_API u32 ps_proxy_r_scale_mode		= 1;


void ImGUI_DeviceCreate();


void CRenderDevice::Reset		(bool precache)
{
	Msg("CRenderDevice Reset");
	imgui_stage = EditorStage::None;
	u32 tm_start = TimerAsync();

#ifdef USE_IXRAY
	ps_r_scale_mode = ps_proxy_r_scale_mode;

 	u32 dwWidth_before = TargetWidth;
	u32 dwHeight_before = TargetHeight;
	float RenderScale_before = RenderScale;
	if (ps_render_scale > 1.0f && ps_proxy_r_scale_mode > 1)
	{
		ps_render_scale = 1.0f;
	}

	if (ps_render_scale_preset < 5 && ps_proxy_r_scale_mode > 1) {
		static float ScalePresets[] = { 1.0f, 1.5f, 1.724f, 2.0f, 3.0f };
		RenderScale = 1.0f / ScalePresets[ps_render_scale_preset];
		ps_render_scale = RenderScale;
	}
	else 
	{
		RenderScale = ps_render_scale;
	}
#else 
	u32 dwWidth_before  = dwWidth;
	u32 dwHeight_before = dwHeight;
#endif

	m_pRender->Reset( m_hWnd, dwWidth, dwHeight, fWidth_2, fHeight_2);

	if (g_pGamePersistent)
		g_pGamePersistent->Environment().bNeed_re_create_env = TRUE;
	
	_SetupStates			();
	if (precache)
		PreCache			(20, true, false);
	u32 tm_end				= TimerAsync();
	Msg						("*** RESET [%d ms]",tm_end-tm_start);

	//	TODO: Remove this! It may hide crash
	Memory.mem_compact();
 
	if (!g_dedicated_server)
		ShowCursor	(FALSE);
 
	seqDeviceReset.Process(rp_DeviceReset);

#ifndef USE_IXRAY
	Device.TargetWidth = dwWidth;
	Device.TargetHeight = dwHeight;
#endif 

 	if(dwWidth_before!=dwWidth || dwHeight_before!=dwHeight) 
	{
		seqResolutionChanged.Process(rp_ScreenResolutionChanged);

		xr_delete(Console);
		Console = xr_new<CConsole>();
	}


}
