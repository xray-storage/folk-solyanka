#include "stdafx.h"
#include "../../Include/xrRender/FactoryPtr.h"

#ifndef DEDICATED_SERVER

#include "../Layers/xrRender_IXray/dxRenderFactory.h"
// #include "../Layers/xrRenderPC_SSS/dxRenderFactory.h"
// #include "../Layers/xrRenderPC_DX11/directX/dxRenderFactory.h"

#define FACTORY_PTR_INSTANCIATE(Class) \
	void FactoryPtr<I##Class>::CreateObject(void) \
{ \
 	m_pObject = RenderFactory->Create##Class(); \
} \
	void FactoryPtr<I##Class>::DestroyObject(void) \
{ \
	RenderFactory->Destroy##Class(m_pObject); \
	m_pObject = NULL; \
}


FACTORY_PTR_INSTANCIATE(UISequenceVideoItem)
FACTORY_PTR_INSTANCIATE(UIShader)
FACTORY_PTR_INSTANCIATE(StatGraphRender)
FACTORY_PTR_INSTANCIATE(RenderDeviceRender)

FACTORY_PTR_INSTANCIATE(WallMarkArray)
FACTORY_PTR_INSTANCIATE(StatsRender);

FACTORY_PTR_INSTANCIATE(FlareRender)
FACTORY_PTR_INSTANCIATE(ThunderboltRender)
FACTORY_PTR_INSTANCIATE(ThunderboltDescRender)
FACTORY_PTR_INSTANCIATE(LensFlareRender)
FACTORY_PTR_INSTANCIATE(RainRender)
FACTORY_PTR_INSTANCIATE(EnvironmentRender)
FACTORY_PTR_INSTANCIATE(EnvDescriptorRender)
FACTORY_PTR_INSTANCIATE(EnvDescriptorMixerRender)

FACTORY_PTR_INSTANCIATE(FontRender)
FACTORY_PTR_INSTANCIATE(ApplicationRender)


#else 

#include "../Layers/xrRenderDS_R0/Interface/XRayRenderFactory.h"

#define FACTORY_PTR_INSTANCIATE(Class) \
	void FactoryPtr<I##Class>::CreateObject(void) \
{ \
	m_pObject = RenderFactory->Create##Class(); \
} \
	void FactoryPtr<I##Class>::DestroyObject(void) \
{ \
	RenderFactory->Destroy##Class(m_pObject); \
	m_pObject = NULL; \
}
 
FACTORY_PTR_INSTANCIATE(UISequenceVideoItem)
FACTORY_PTR_INSTANCIATE(UIShader)
FACTORY_PTR_INSTANCIATE(RenderDeviceRender)
FACTORY_PTR_INSTANCIATE(WallMarkArray)
FACTORY_PTR_INSTANCIATE(FlareRender)
FACTORY_PTR_INSTANCIATE(ThunderboltRender)
FACTORY_PTR_INSTANCIATE(ThunderboltDescRender)
FACTORY_PTR_INSTANCIATE(LensFlareRender)
FACTORY_PTR_INSTANCIATE(RainRender)
FACTORY_PTR_INSTANCIATE(EnvironmentRender)
FACTORY_PTR_INSTANCIATE(EnvDescriptorRender)
FACTORY_PTR_INSTANCIATE(EnvDescriptorMixerRender)
FACTORY_PTR_INSTANCIATE(FontRender)

#endif 



