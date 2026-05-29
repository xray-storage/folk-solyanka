#pragma once

#define RENDER_FACTORY_INTERFACE(Class) \
virtual I ## Class* Create ## Class(); \
virtual void Destroy##Class(I ## Class *pObject);

 
class dxRenderFactory
{
public:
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
};
 
extern dxRenderFactory RenderDedicatedInterface;