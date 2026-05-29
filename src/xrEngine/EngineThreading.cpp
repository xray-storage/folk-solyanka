#include "stdafx.h"

#include "Engine.h"
#include "EngineThreading.h"
#include "IGame_Persistent.h"
#include "IGame_Level.h"
#include "Rain.h"

void XRay::Threading::RunTasksPreRender()
{
	if (!g_dedicated_server)
	{
		if (g_pGamePersistent)
		{
			g_pGamePersistent->Environment().eff_Rain->UpdateItems();
			g_pGamePersistent->UpdateParticles();
		}
	}
}

void XRay::Threading::RunTasksOnRender()
{
	OPTICK_PUSH("SoundEvent Dispatch");
	if (g_pGameLevel)
		g_pGameLevel->SoundEvent_Dispatch();
	OPTICK_POP();
 
	if (g_pGameLevel)
		g_pGameLevel->ProcessingMT();
 	Engine.Sheduler.Update();

	OPTICK_PUSH("_SoundProcess OnFrame");
	::Sound->update(Device.dwFrame, Device.vCameraPosition, Device.vCameraDirection, Device.vCameraTop);
	OPTICK_POP();
}
