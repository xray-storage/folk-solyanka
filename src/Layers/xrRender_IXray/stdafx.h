// stdafx.h : include file for standard system include files,
// or project specific include files that are used frequently, but
// are changed infrequently

#pragma once

#include "../../xrEngine/stdafx.h"
#include <d3d9.h>

// Original Render
#include <d3d11_1.h>
#include <D3DCompiler.h>

#include "xrRenderDX10//DxgiFormat.h"
#include "xrRenderDX10//DXCommonTypes.h"


#pragma warning(disable: 4995)
#pragma warning(disable: 4996)
// DXGI joke
#define DXGI_RGBA D3DCOLORVALUE


#include "imgui.h"

#define		R_R1	1
#define		R_R2	2
#define		R_R4	4
#define		RENDER	R_R4

#include "../../xrParticles/psystem.h"

#include "HW.h"
#include "Shader.h"
#include "R_Backend.h"
#include "R_Backend_Runtime.h"

#include "ResourceManager.h"

#include "../../xrEngine/vis_common.h"
#include "../../xrEngine/Render.h"
#include "../../xrEngine/_d3d_extensions.h"
#include "../../xrEngine/IGame_Level.h"
#include "blenders/Blender.h"
#include "blenders/Blender_CLSID.h"
#include "xrRender_console.h"
#include "r4.h"

IC	void jitter(CBlender_Compile& C) {
	C.r_dx10Texture("jitter0", JITTER(0));
	C.r_dx10Texture("jitter1", JITTER(1));
	C.r_dx10Texture("jitter2", JITTER(2));

	C.r_dx10Sampler("smp_jitter");
}
