#include "stdafx.h"
#include "../../xrEngine/HudPositionType.h"

class hud_transform_helper
{
	bool b_auto_setup;

	Fmatrix Pold;
	Fmatrix FTold;
	Fmatrix Vold;

public:
	hud_transform_helper(bool setup = true)
	{
		b_auto_setup = setup;
		 
		// Change projection
		Pold	= Device.mProject;
		FTold	= Device.mFullTransform;
		Vold	= Device.mView;

		if (!b_auto_setup) return;

		SetHudMode();
	}

	~hud_transform_helper()
	{
		if (!b_auto_setup) return;
 		SetDefaultMode();
	}

 
	void SetHudMode()
	{
#ifdef USE_POSITION_ZERO
		extern ENGINE_API float psHUD_FOV;
		Device.mView.build_camera_dir(Fvector().set(0.f, 0.f, 0.f), Device.vCameraDirection, Device.vCameraTop);
		Device.mProject.build_projection(deg2rad(psHUD_FOV * Device.fFOV), Device.fASPECT, VIEWPORT_NEAR_HUD, g_pGamePersistent->Environment().CurrentEnv->far_plane);
 		Device.mFullTransform.mul(Device.mProject, Device.mView);
#else 
		Device.mView.set(Device.mView_hud);
		Device.mProject.set(Device.mProject_hud);
		Device.mFullTransform.set(Device.mFullTransform_hud);
#endif

		if (Device.m_pRender)
		{
			Device.m_pRender->SetCacheXform(Device.mView, Device.mProject);
			Device.m_pRender->SetCacheXformOld(Device.mView_hud_old, Device.mProject_hud_old);
		}
  	}

	void SetDefaultMode()
	{

		RImplementation.rmNormal();

#ifdef USE_POSITION_ZERO
		// Restore projection
		Device.mView			= Vold;
		Device.mProject			= Pold;
		Device.mFullTransform	= FTold;
#else 
		Device.mView.set(Vold);
		Device.mProject.set(Pold);
		Device.mFullTransform.set(FTold);
#endif

		if (Device.m_pRender) {
			Device.m_pRender->SetCacheXform(Device.mView, Device.mProject);
			Device.m_pRender->SetCacheXformOld(Device.mView_old, Device.mProject_old);
		}
	}
};