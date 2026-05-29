#include "stdafx.h"

#define RENDER_FACTORY_INTERFACE(Class)\
I ## Class* dxRenderFactory::Create ## Class()\
{\
	return static_cast<I ## Class*>(new CDS0_ ## Class());\
}\
void dxRenderFactory::Destroy##Class(I ## Class *pObject)\
{\
	xr_delete( static_cast< CDS0_ ## Class*>(pObject));\
}

dxRenderFactory RenderDedicatedInterface;
 
RENDER_FACTORY_INTERFACE(UISequenceVideoItem)
RENDER_FACTORY_INTERFACE(UIShader)
RENDER_FACTORY_INTERFACE(RenderDeviceRender)
RENDER_FACTORY_INTERFACE(WallMarkArray)
RENDER_FACTORY_INTERFACE(EnvironmentRender)
RENDER_FACTORY_INTERFACE(EnvDescriptorMixerRender)
RENDER_FACTORY_INTERFACE(EnvDescriptorRender)
RENDER_FACTORY_INTERFACE(RainRender)
RENDER_FACTORY_INTERFACE(LensFlareRender)
RENDER_FACTORY_INTERFACE(ThunderboltRender)
RENDER_FACTORY_INTERFACE(ThunderboltDescRender)
RENDER_FACTORY_INTERFACE(FlareRender)
RENDER_FACTORY_INTERFACE(FontRender)
 