// xrAPI.cpp : Defines the entry point for the DLL application.
// 
#include "stdafx.h"

#include "../../Include/xrApi/xrAPI.h"

dxRenderFactory* RenderFactory	= nullptr;
IRender_interface* Render		= nullptr;
CDUInterface* DU				= nullptr;
xr_token* vid_mode_token		= nullptr;
IUIRender* UIRender				= nullptr;
CGameMtlLibrary* PGMLib			= nullptr;

#ifdef DEBUG
XRAPI_API IDebugRender* DRender = NULL;
#endif // DEBUG
