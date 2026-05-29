#include "stdafx.h"
#include "dxRenderDeviceRender.h"

#include "ResourceManager.h"

// #include "imgui.h"
// #include "imgui_impl_dx11.h"
 

dxRenderDeviceRender::dxRenderDeviceRender()	:	Resources(0)
{
// se7kills FixMe
//	CImGuiManager& ImUI = CImGuiManager::Instance();

// 	ImUI.HardwareInitCallback		= []() { ImGui_ImplDX11_Init(RDevice, RContext); };
//	ImUI.HardwareDrawDataCallback	= []() { ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData()); };
//	ImUI.HardwareDestroyCallback	= ImGui_ImplDX11_Shutdown;
//	ImUI.HardwareNewFrameCallback	= ImGui_ImplDX11_NewFrame;
 
}


void dxRenderDeviceRender::Copy(IRenderDeviceRender &_in)
{
	*this = *(dxRenderDeviceRender*)&_in;
}

void dxRenderDeviceRender::setGamma(float fGamma)
{
	m_Gamma.Gamma(fGamma);
}

void dxRenderDeviceRender::setBrightness(float fGamma)
{
	m_Gamma.Brightness(fGamma);
}

void dxRenderDeviceRender::setContrast(float fGamma)
{
	m_Gamma.Contrast(fGamma);
}

void dxRenderDeviceRender::updateGamma()
{
 	m_Gamma.Update();
}

void dxRenderDeviceRender::OnDeviceDestroy( BOOL bKeepTextures)
{
	m_WireShader.destroy();
	m_SelectionShader.destroy();

	Resources->OnDeviceDestroy( bKeepTextures);
	RCache.OnDeviceDestroy();
}

void dxRenderDeviceRender::ValidateHW()
{
}

void dxRenderDeviceRender::DestroyHW()
{
 	xr_delete(Resources);
// se7kills FixMe
//	CImGuiManager::Instance().Destroy(true);
}
 
void	dxRenderDeviceRender::Reset(HWND hWnd, u32& dwWidth, u32& dwHeight, float& fWidth_2, float& fHeight_2) 
{
 	Resources->reset_begin	();
	Memory.mem_compact		();
	ResourcesDeferredUnload();

	// se7kills FixMe
  	Device.ResizeWindow(psCurrentVidMode[0], psCurrentVidMode[1]);
	ResourcesDeferredUpload();

	dwWidth = Device.GetSwapchainWidth();
	dwHeight = Device.GetSwapchainHeight();

	fWidth_2 = Device.HalfTargetWidth;
	fHeight_2 = Device.HalfTargetHeight;


	Msg("dwWidth: %u, Height: %u", dwWidth, dwHeight, fWidth_2, fHeight_2);

	Resources->reset_end();
}

void dxRenderDeviceRender::SetupStates()
{
	Caps.Update();
}

void dxRenderDeviceRender::OnDeviceCreate(LPCSTR shName)
{
 	// Signal everyone - device created
	RCache.OnDeviceCreate		();
	m_Gamma.Update				();
	Resources->OnDeviceCreate	(shName);
	::Render->create			();
	Device.Statistic->OnDeviceCreate	();

 	if (!g_dedicated_server)
	{
		m_WireShader.create			("editor\\wire");
		m_SelectionShader.create	("editor\\selection");

	//	DUImpl.OnDeviceCreate			();
	}
}

void dxRenderDeviceRender::Create(HWND window, u32 &dwWidth, u32 &dwHeight, float &fWidth_2, float &fHeight_2, bool move_window)
{
//	se7kills need init IMGUI
// 	CImGuiManager::Instance().InitHardware();

	dwWidth = Device.GetSwapchainWidth();
	dwHeight = Device.GetSwapchainHeight();

	fWidth_2 = Device.HalfTargetWidth;
	fHeight_2 = Device.HalfTargetHeight;

	Resources = new CResourceManager();
}

void dxRenderDeviceRender::UpdateWindow(HWND hWnd, u32 X, u32 Y, u32 SizeX, u32 SizeY)
{
#if defined(USE_DX10) || defined(USE_DX11)
//	HW.updateWindowProps_Position(hWnd, X, Y, SizeX, SizeY);
#endif
}

void dxRenderDeviceRender::SetupGPU( BOOL bForceGPU_SW, BOOL bForceGPU_NonPure, BOOL bForceGPU_REF)
{
}

void dxRenderDeviceRender::overdrawBegin()
{
  	//	TODO: DX10: Implement overdrawBegin
	VERIFY(!"dxRenderDeviceRender::overdrawBegin not implemented.");
}

void dxRenderDeviceRender::overdrawEnd()
{
	//	TODO: DX10: Implement overdrawEnd
	VERIFY(!"dxRenderDeviceRender::overdrawBegin not implemented."); 
}

void dxRenderDeviceRender::DeferredLoad(BOOL E)
{
	Resources->DeferredLoad(E);
}

void dxRenderDeviceRender::ResourcesDeferredUpload()
{
#ifndef _EDITOR
	Resources->DeferredUpload();
#endif
}

void dxRenderDeviceRender::ResourcesDeferredUnload()
{
	Resources->DeferredUnload();
}

void dxRenderDeviceRender::ResourcesGetMemoryUsage(u32& m_base, u32& c_base, u32& m_lmaps, u32& c_lmaps)
{
 	if (Resources)
		Resources->_GetMemoryUsage(m_base, c_base, m_lmaps, c_lmaps);
}

void dxRenderDeviceRender::ResourcesStoreNecessaryTextures()
{
	dxRenderDeviceRender::Instance().Resources->StoreNecessaryTextures();
}

void dxRenderDeviceRender::ResourcesDumpMemoryUsage()
{
 	dxRenderDeviceRender::Instance().Resources->_DumpMemoryUsage();
}

dxRenderDeviceRender::DeviceState dxRenderDeviceRender::GetDeviceState()
{
	return dsOK;
}

BOOL dxRenderDeviceRender::GetForceGPU_REF()
{
	return false;
}

u32 dxRenderDeviceRender::GetCacheStatPolys()
{
	return RCache.stat.polys;
}

void dxRenderDeviceRender::Begin()
{	
	RCache.OnFrameBegin		();
	RCache.set_CullMode		(CULL_CW);
	RCache.set_CullMode		(CULL_CCW);
	RCache.set_Z			(TRUE);

	// Se7kills Render need importing this	
	//	GPUEvents_BeginRendering();
}

void dxRenderDeviceRender::Clear()
{
	RContext->ClearDepthStencilView(RCache.get_ZB(), 
		D3D_CLEAR_DEPTH|D3D_CLEAR_STENCIL, 1.0f, 0);

	if (psDeviceFlags.test(rsClearBB))
	{
		FLOAT ColorRGBA[4] = {0.0f,0.0f,0.0f,0.0f};
		RContext->ClearRenderTargetView(RCache.get_RT(), ColorRGBA);
	}
}

void DoAsyncScreenshot();

void dxRenderDeviceRender::End()
{
	Device.Statistic->RenderDUMP_Wait_S.Begin();

    {
        RImplementation.Target->PhaseGammaApply();
    }

	{
		OPTICK_EVENT("Render::OnFrameEnd");
 		RCache.OnFrameEnd();
		DoAsyncScreenshot();
	}

 
	{
		ID3D11RenderTargetView* RTV = RTarget;
		RContext->OMSetRenderTargets(1, &RTV, RDepth);
		
		OPTICK_EVENT("Render:: Waiting GPU");
		RSwapchain->Present(psDeviceFlags.test(rsVSync) ? 1 : 0, 0);
	}
 
	Device.Statistic->RenderDUMP_Wait_S.End();
}

void dxRenderDeviceRender::ResourcesDestroyNecessaryTextures()
{
	Resources->DestroyNecessaryTextures();
}

void dxRenderDeviceRender::ClearTarget()
{
	FLOAT ColorRGBA[4] = { 0.0f,0.0f,0.0f,0.0f };
  	RContext->ClearRenderTargetView(RCache.get_RT(), ColorRGBA);
}

void dxRenderDeviceRender::SetCacheXform(Fmatrix &mView, Fmatrix &mProject)
{
	RCache.set_xform_view(mView);
	RCache.set_xform_project(mProject);
}

void dxRenderDeviceRender::SetCacheXformOld(Fmatrix &mView, Fmatrix &mProject)
{
	RCache.set_xform_view_old(mView);
	RCache.set_xform_project_old(mProject);
}

bool dxRenderDeviceRender::HWSupportsShaderYUV2RGB()
{
	return true;
}

void  dxRenderDeviceRender::OnAssetsChanged()
{
	Resources->m_textures_description.UnLoad();
	Resources->m_textures_description.Load();
}
