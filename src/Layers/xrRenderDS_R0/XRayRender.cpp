// xrRender_R2.cpp : Defines the entry point for the DLL application.
//
#include "stdafx.h" 


extern CDS0_RenderInterface GRenderInterface;

extern dxRenderFactory   RenderDedicatedInterface;
CDS0_DUInterface		GDUInterface;

Fvector4 ps_ssfx_wind_trees; 
Fvector4 ps_ssfx_hud_drops_1;
float hemi_multiplayer = 0;

BOOL DllMainXrServerRender(HANDLE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
	Msg("Start Render");

	switch (ul_reason_for_call)
	{
		case DLL_PROCESS_ATTACH	:
 
 			::Render					= &GRenderInterface;
			::RenderFactory				= &RenderDedicatedInterface;
			::DU						= &GDUInterface;

 			UIRender					= &GUIRender;
			break	;
		case DLL_THREAD_ATTACH	:
		case DLL_THREAD_DETACH	:
		case DLL_PROCESS_DETACH	:
			break;
	}
	return TRUE;
}

 