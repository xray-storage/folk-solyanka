#include "stdafx.h"
#pragma hdrstop

#include "SoundRender_CoreA.h"

XRSOUND_API xr_token*		snd_devices_token	= NULL;
XRSOUND_API u32				snd_device_id		= u32(-1);

XRSOUND_API extern float			psSoundDistance = 1;

extern bool smdDedicatedServer = false;
XRSOUND_API void SetDedicatedServer(bool isValue)
{
	smdDedicatedServer = isValue;
}

 void CSound_manager_interface::_create(int stage)
{
	if(stage==0)
	{
		SoundRenderA	= xr_new<CSoundRender_CoreA>();
		SoundRender		= SoundRenderA;
		Sound			= SoundRender;

		if ( strstr			( Core.Params,"-nosound") )
		{
			SoundRender->bPresent = FALSE;
			return;
		}
		else
			SoundRender->bPresent = TRUE;

	}

	if(!SoundRender->bPresent)
		return;
	Sound->_initialize	(stage);
}

void CSound_manager_interface::_destroy	()
{
	Sound->_clear		();
    xr_delete			(SoundRender);
    Sound				= 0;
}
