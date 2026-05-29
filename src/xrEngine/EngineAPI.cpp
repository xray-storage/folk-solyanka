// EngineAPI.cpp: implementation of the CEngineAPI class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "EngineAPI.h"
#include "../xrcdb/xrXRC.h"
 
#pragma comment(lib, "OptickCore.lib")
#pragma comment(lib, "xrScripts.lib") // luabind

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "vfw32.lib")
 
#pragma	comment(lib, "libvorbis_static.lib")
#pragma comment(lib, "libvorbisfile_static.lib") 
#pragma comment(lib, "libogg_static.lib")
#pragma comment(lib, "libtheora_static.lib")
#pragma comment(lib, "oalib.lib")
#pragma comment(lib, "xrCPU_Pipe.lib")
#pragma comment(lib, "openal32.lib")

#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")

// Base LIBS
// Compression Librarys
#pragma comment(lib, "zlibstatic-ng.lib")
#pragma comment(lib, "ode.lib")

#pragma comment(lib, "xrCore.lib")
#pragma comment(lib, "xrCDB.lib")

#pragma comment(lib, "xrNetServer.lib")
#pragma comment(lib, "xrParticles.lib")
#pragma comment(lib, "xrSound.lib")
#pragma comment(lib, "xrXMLParser.lib")
#pragma comment(lib, "xrPhysics.lib")
#pragma comment(lib, "GameNetworkingSockets.lib")
// GameNetworkingSockets static-build transitive deps
#pragma comment(lib, "libprotobuf.lib")
#pragma comment(lib, "libcrypto_static.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "bcrypt.lib")

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "vfw32.lib")
  

// SOUNDS 
#pragma comment(lib, "opus.lib")
#pragma comment(lib, "libspeexdsp.lib")

// GAMES
#pragma comment(lib, "xrGame.lib")
#pragma comment(lib, "SDL3.lib")
// SDL3 static-build Windows system deps (winmm also linked via x_ray.cpp/xrCore;
// ole32/oleaut32/uuid/advapi32/shell32/gdi32/user32 are MSVC defaults)
#pragma comment(lib, "imm32.lib")
#pragma comment(lib, "setupapi.lib")
#pragma comment(lib, "version.lib")

#include "factory_type.h"

extern xr_token* vid_quality_token;

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

void __cdecl dummy		(void)	{
};
CEngineAPI::CEngineAPI	()
{
	hGame			= 0;
	hRender			= 0;
	hTuner			= 0;
	pCreate			= 0;
	pDestroy		= 0;
	tune_pause		= dummy	;
	tune_resume		= dummy	;
}

CEngineAPI::~CEngineAPI()
{
}
 
extern u32 renderer_value; //con cmd
ENGINE_API int g_current_renderer = 0;

ENGINE_API bool is_enough_address_space_available	()
{
	SYSTEM_INFO		system_info;
	GetSystemInfo	( &system_info );
	return			(*(u32*)&system_info.lpMaximumApplicationAddress) > 0x90000000;	
}

void CEngineAPI::InitializeNotDedicated()
{
	#ifdef STATICRENDER_R4
 		LPCSTR			r4_name = "xrRender_R4.dll";
 
 		// try to initialize R2
		psDeviceFlags.set(rsR2, FALSE);
		psDeviceFlags.set(rsR3, FALSE);
		Log("Loading DLL:", r4_name);
		RENDER_API_GAME(NULL, DLL_PROCESS_ATTACH, NULL);
		g_current_renderer = 4;
		renderer_value = 5;
	#endif
}

void CEngineAPI::InitializeDedicated()
{
#ifdef DEDICATED_SERVER
	LPCSTR			r1_name = "DedicatedRenderer.dll";
 	if (0 == hRender)
	{
		// try to initialize R1
		psDeviceFlags.set(rsR2, FALSE);
		psDeviceFlags.set(rsR3, FALSE);
		psDeviceFlags.set(rsR4, FALSE);
		Log("Loading DLL:", r1_name);
		RENDER_API_GAME(NULL, DLL_PROCESS_ATTACH, NULL);
		g_current_renderer = 1;
		renderer_value = 0;
	}
#endif
}



extern BOOL DllMainXrGame(HANDLE hModule, u32 ul_reason_for_call, LPVOID lpReserved);
extern "C" DLL_Pure * __cdecl xrFactory_Create(CLASS_ID clsid);
extern "C" void __cdecl xrFactory_Destroy(DLL_Pure * O);

#include "IGame_Persistent.h"

void CEngineAPI::Initialize(void)
{
	//////////////////////////////////////////////////////////////////////////
	// render
	if (!g_dedicated_server)
		InitializeNotDedicated();
	else
		InitializeDedicated();     

	Device.ConnectToRender();

	// game	
	{
		LPCSTR g_name = "xrGame.dll";
		Log("Loading DLL:", g_name);
		DllMainXrGame(NULL, DLL_PROCESS_ATTACH, NULL);
		pCreate = xrFactory_Create;
		R_ASSERT(pCreate);
		pDestroy = xrFactory_Destroy;
		R_ASSERT(pDestroy);
	}
}

void CEngineAPI::Destroy	(void)
{
	if (hGame)				{ FreeLibrary(hGame);	hGame	= 0; }
	if (hRender)			{ FreeLibrary(hRender); hRender = 0; }
	pCreate					= 0;
	pDestroy				= 0;
	Engine.Event._destroy	();
	XRC.r_clear_compact		();
}

void CEngineAPI::CreateRendererList()
{
	if (g_dedicated_server)
	{
		vid_quality_token = xr_alloc<xr_token>(2);

		vid_quality_token[0].id = 0;
		vid_quality_token[0].name = xr_strdup("renderer_r1");

		vid_quality_token[1].id = -1;
		vid_quality_token[1].name = NULL;

		return;
	}
	 	
	//	TODO: ask renderers if they are supported!
	if (vid_quality_token != NULL)		
		return;

	bool	bSupports_r4 = false;
 	LPCSTR	r4_name = "xrRender_R4.dll";
 
#ifdef STATICRENDER_R4
		// try to initialize R4
		Log("Loading DLL:", r4_name);
		SetErrorMode(SEM_FAILCRITICALERRORS);
		RENDER_API_GAME(NULL, DLL_PROCESS_ATTACH, NULL);

		// Restore error handling
		SetErrorMode(0);
		{
			bSupports_r4 = true;  
 			Msg("Support R4: %d", bSupports_r4);
		}
#endif
  
	hRender = 0;

	u32 _cnt								= 2;
	vid_quality_token						= xr_alloc<xr_token>(_cnt);

	if (bSupports_r4)
	{
		vid_quality_token[0].id				= 5;
		vid_quality_token[0].name			= _strdup("renderer_r4");
	}
	else 
	{
		vid_quality_token[0].id				= 0;
		vid_quality_token[0].name			= _strdup("renderer_r1");
	}
 
	vid_quality_token[_cnt - 1].id = -1;
	vid_quality_token[_cnt - 1].name = NULL;
	
	vid_quality_token[1].id = -1;
	vid_quality_token[1].name = NULL;
}

// Skining Mode

thread_local int SkinningMode = -1;

int CEngineAPI::GetSkinningMode() const
{
	return SkinningMode;
}

void CEngineAPI::SetSkinningMode(int Mode)
{
	SkinningMode = Mode;
}