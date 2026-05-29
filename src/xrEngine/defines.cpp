#include "stdafx.h"

u32			psCurrentVidMode[2] = { 1920, 1080 };
u32			psCurrentBPP		= 32;
// release version always has "mt_*" enabled
Flags32		psDeviceFlags		= {rsFullscreen|rsDetails|mtPhysics|mtSound|mtNetwork|rsDrawStatic|rsDrawDynamic|rsRefresh60hz|rsFullscreen};

u32 VERSION = 2022 * 12 * 13;
// textures 
int			psTextureLOD		= 1;
