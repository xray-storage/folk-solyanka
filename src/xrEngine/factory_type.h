#pragma once
 
// Includer for Render API

// Render API Libs
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "D3DCompiler.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d10.lib")
#pragma comment(lib, "imgui.lib") 
#pragma comment(lib, "DirectXMesh.lib")
#pragma comment(lib, "DirectXTex.lib")
  
// Render IXray
#pragma comment(lib, "nvsdk_ngx_d.lib")
#pragma comment(lib, "ffx_fsr2_api_dx11_x64.lib")
#pragma comment(lib, "ffx_fsr2_api_x64.lib")

// Render API
#ifndef DEDICATED_SERVER

#include "../Layers/xrRender_IXray/dxRenderFactory.h"
#pragma comment(lib, "xrRender_IXRay.lib")

// #include "../Layers/xrRenderPC_DX11/directX/dxRenderFactory.h"
// #pragma comment(lib, "xrRender_DX11.lib")

extern BOOL DllMainRenderR4(HANDLE hModule, DWORD ul_reason_for_call, LPVOID lpReserved);
#define RENDER_API_GAME DllMainRenderR4


#else 
#include "../Layers/xrRenderDS_R0/Interface/XRayRenderFactory.h"
#pragma comment(lib, "xrRender_DS0.lib")
extern BOOL DllMainXrServerRender(HANDLE hModule, DWORD ul_reason_for_call, LPVOID lpReserved);
#define RENDER_API_GAME DllMainXrServerRender
#endif
 