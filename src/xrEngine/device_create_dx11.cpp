#include "stdafx.h"
#include <d3d11_1.h>

#pragma warning (disable: 4995)

#ifndef DEDICATED_SERVER
#include <imgui.h>
#include "backends\imgui_impl_dx11.h"
#include "backends\imgui_impl_win32.h"		 

#include "factory_type.h"
#endif

ENGINE_API void* g_pAnnotation = nullptr;

 
void* HWSwapchain				= nullptr;

void* HWRenderDevice			= nullptr;
void* HWRenderContext			= nullptr;

void* RenderTexture				= nullptr;
void* RenderSRV					= nullptr;			// Imgui render
void* RenderRTV					= nullptr;

void* RenderDSV					= nullptr;
void* SwapChainRTV				= nullptr;

#ifdef USE_IXRAY


void free_vid_mode_list_ixray()
{
	for (int i = 0; vid_mode_token[i].name; i++) {
		xr_free(vid_mode_token[i].name);
	}

	xr_free(vid_mode_token);
	vid_mode_token = nullptr;
}

struct _uniq_mode
{
	_uniq_mode(LPCSTR v) :_val(v) {}
	LPCSTR _val;
	bool operator() (LPCSTR _other) { return !_stricmp(_val, _other); }
};

bool sort_vid_mode(DXGI_MODE_DESC& left, DXGI_MODE_DESC& right) 
{
	return left.Width < right.Width && left.Height < left.Height;
}

void fill_vid_mode_list_ixray()
{
	if (vid_mode_token != nullptr)		return;
	xr_vector<LPCSTR>	_tmp;
	xr_vector<DXGI_MODE_DESC>	modes;

	IDXGIOutput* pOutput = nullptr;
	IDXGIAdapter* pAdapter = nullptr;
	IDXGIFactory* pFactory = nullptr;
	R_CHK(CreateDXGIFactory(IID_PPV_ARGS(&pFactory)));
	pFactory->EnumAdapters(0, &pAdapter);
	pAdapter->EnumOutputs(0, &pOutput);
	pAdapter->Release();
	pFactory->Release();
	VERIFY(pOutput);

	UINT num = 0;
	DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
	UINT flags = 0;

	// Get the number of display modes available
	pOutput->GetDisplayModeList(format, flags, &num, 0);

	// Get the list of display modes
	modes.resize(num);
	pOutput->GetDisplayModeList(format, flags, &num, &modes.front());

	_RELEASE(pOutput);

	std::sort(modes.begin(), modes.end(), sort_vid_mode);

	for (u32 i = 0; i < num; ++i)
	{
		DXGI_MODE_DESC& desc = modes[i];
		string32 str;

		if (desc.Width < 800)
			continue;

		xr_sprintf(str, sizeof(str), "%dx%d", desc.Width, desc.Height);

		if (_tmp.end() != std::find_if(_tmp.begin(), _tmp.end(), _uniq_mode(str)))
			continue;

		_tmp.push_back(nullptr);
		_tmp.back() = xr_strdup(str);
	}

	u32 _cnt = (u32)_tmp.size() + 1;

	vid_mode_token = xr_alloc<xr_token>(_cnt);

	vid_mode_token[_cnt - 1].id = -1;
	vid_mode_token[_cnt - 1].name = nullptr;

	Msg("Available video modes[%d]:", _tmp.size());

	for (u32 i = 0; i < _tmp.size(); ++i)
	{
		vid_mode_token[i].id = i;
		vid_mode_token[i].name = _tmp[i];
 		Msg("vid [%s]", _tmp[i]);
 	}
}

#endif

D3D_FEATURE_LEVEL FeatureLevel = D3D_FEATURE_LEVEL::D3D_FEATURE_LEVEL_11_0;


D3D_FEATURE_LEVEL CRenderDevice::GetFeatureLevel()
{
	return FeatureLevel;
}

void* CRenderDevice::GetRenderDevice()
{
	return HWRenderDevice;
}

void* CRenderDevice::GetRenderContext()
{
	return HWRenderContext;
}

void* CRenderDevice::GetRenderTexture()
{
#ifdef DEBUG_DRAW
	return RenderRTV;
#else
	return SwapChainRTV;
#endif
	//return RenderTexture;
}

void* CRenderDevice::GetDepthTexture()
{
	return RenderDSV;
}

void* CRenderDevice::GetSwapchainTexture()
{
	return SwapChainRTV;
}

void* CRenderDevice::GetSwapchain()
{
	return HWSwapchain;
}

#ifdef USE_IXRAY

bool UpdateBuffersD3D11(HWND& hwnd)
{
	// HWND hwnd = (HWND) SDL_GetPointerProperty( SDL_GetWindowProperties(g_AppInfo.Window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
	// 
	// Create a render target view
	ID3D11Texture2D* pBuffer = nullptr;
	HRESULT R = ((IDXGISwapChain*)HWSwapchain)->GetBuffer(0, IID_PPV_ARGS(&pBuffer));
	R_CHK(R);
	if (pBuffer == nullptr)
	{
		Msg("pBuffer == nullptr");
		return false;
	}

	R = ((ID3D11Device*)HWRenderDevice)->CreateRenderTargetView(pBuffer, nullptr, (ID3D11RenderTargetView**)&SwapChainRTV);
	pBuffer->Release();
	R_CHK(R);

	DXGI_SWAP_CHAIN_DESC sd = {};
	sd.BufferDesc.Width = psCurrentVidMode[0];
	sd.BufferDesc.Height = psCurrentVidMode[1];
	sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	sd.BufferCount = 1;
	sd.SampleDesc.Count = 1;
	sd.SampleDesc.Quality = 0;
	sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	sd.OutputWindow = hwnd;
	sd.Windowed = !psDeviceFlags.is(rsFullscreen);

	sd.BufferDesc.RefreshRate.Numerator = 0;
	sd.BufferDesc.RefreshRate.Denominator = 0;

	//	Additional set up
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;

	//	Create Depth/stencil buffer
	ID3D11Texture2D* pDepthStencil = nullptr;
	D3D11_TEXTURE2D_DESC descDepth = {};
	descDepth.Width = sd.BufferDesc.Width;			// TODO: render scale
	descDepth.Height = sd.BufferDesc.Height;		// TODO: render scale
	descDepth.MipLevels = 1;
	descDepth.ArraySize = 1;
	descDepth.SampleDesc.Count = 1;
	descDepth.SampleDesc.Quality = 0;
	descDepth.Usage = D3D11_USAGE_DEFAULT;
	descDepth.CPUAccessFlags = 0;
	descDepth.MiscFlags = 0;

	descDepth.Format = DXGI_FORMAT_B8G8R8X8_UNORM;
	descDepth.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
	R = ((ID3D11Device*)HWRenderDevice)->CreateTexture2D(&descDepth, nullptr, (ID3D11Texture2D**)&RenderTexture);
	R_CHK(R);
	
	if (RenderTexture == nullptr)
	{
		Msg("RenderTexture == nullptr");
		return false;
	}

	R = ((ID3D11Device*)HWRenderDevice)->CreateRenderTargetView((ID3D11Resource*)RenderTexture, nullptr, (ID3D11RenderTargetView**)&RenderRTV);
	R_CHK(R);

	R = ((ID3D11Device*)HWRenderDevice)->CreateShaderResourceView((ID3D11Resource*)RenderTexture, nullptr, (ID3D11ShaderResourceView**)&RenderSRV);
	R_CHK(R);

	descDepth.Width = UINT(sd.BufferDesc.Width * Device.RenderScale);
	descDepth.Height = UINT(sd.BufferDesc.Height * Device.RenderScale);

	descDepth.Width += descDepth.Width % 2;
	descDepth.Height += descDepth.Height % 2;

	Device.HalfTargetWidth = descDepth.Width;
	Device.HalfTargetHeight = descDepth.Height;

	Msg("Scale Current : %f", Device.RenderScale);

	descDepth.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	descDepth.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	R = ((ID3D11Device*)HWRenderDevice)->CreateTexture2D(&descDepth, nullptr, &pDepthStencil);
	R_CHK(R);

	if (pDepthStencil == nullptr)
	{
		Msg("pDepthStencil == nullptr");
		return false;
	}

	//	Create Depth/stencil view
	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc = {};
	depthStencilViewDesc.Format = descDepth.Format;
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	depthStencilViewDesc.Texture2D.MipSlice = 0;
	R = ((ID3D11Device*)HWRenderDevice)->CreateDepthStencilView(pDepthStencil, &depthStencilViewDesc, (ID3D11DepthStencilView**)&RenderDSV);
	R_CHK(R);

	pDepthStencil->Release();
	return true;
}
 
bool CreateD3D11(HWND& hwnd)
{
	fill_vid_mode_list_ixray();

	// Set up the presentation parameters
	DXGI_SWAP_CHAIN_DESC sd = {};

	// HWND hwnd = (HWND) SDL_GetPointerProperty(SDL_GetWindowProperties(g_AppInfo.Window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
	sd.BufferDesc.Width = psCurrentVidMode[0];
	sd.BufferDesc.Height = psCurrentVidMode[1];
	sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	sd.BufferCount = 1;
	sd.SampleDesc.Count = 1;
	sd.SampleDesc.Quality = 0;
	sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	sd.OutputWindow = hwnd;
	sd.Windowed = !psDeviceFlags.is(rsFullscreen);

	sd.BufferDesc.RefreshRate.Numerator = 0;
	sd.BufferDesc.RefreshRate.Denominator = 0;

	//	Additional set up
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;

	UINT createDeviceFlags  = 0;
	bool bHasDebugRender	= false;

	if (bHasDebugRender || HWRenderDevice == nullptr)
	{
		if (bHasDebugRender)
		{
			createDeviceFlags |= D3D11_CREATE_DEVICE_DEBUG;
		}

		const D3D_FEATURE_LEVEL pFeatureLevels[] = {
			D3D_FEATURE_LEVEL_11_1,
			D3D_FEATURE_LEVEL_11_0,
			D3D_FEATURE_LEVEL_10_1
		};

		HRESULT R = D3D11CreateDeviceAndSwapChain(
			0, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, pFeatureLevels,
			std::size(pFeatureLevels), D3D11_SDK_VERSION, &sd, (IDXGISwapChain**)&HWSwapchain,
			(ID3D11Device**)&HWRenderDevice, &FeatureLevel, (ID3D11DeviceContext**)&HWRenderContext
		);
 
		auto Device = ((ID3D11Device*)HWRenderDevice);
  		// Device->CreateDeferredContext();



		// main anotation

		if (FeatureLevel == D3D_FEATURE_LEVEL_11_1)
		{
			R_CHK(((ID3D11DeviceContext*)HWRenderContext)->QueryInterface(__uuidof(ID3DUserDefinedAnnotation), (void**)&g_pAnnotation));
		}

		if (FAILED(R))
		{
			Msg("Failed to initialize graphics hardware.\n"
				"Please try to restart the game.\n"
				"CreateDevice returned 0x%08x", R
			);

			FlushLog();
			return false;
		};

		if (bHasDebugRender)
		{
			ID3D11InfoQueue* infoQueue = nullptr;
			if (SUCCEEDED(((ID3D11Device*)HWRenderDevice)->QueryInterface(__uuidof(ID3D11InfoQueue), (void**)&infoQueue)))
			{
				infoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_ERROR, true);

				D3D11_MESSAGE_SEVERITY Severities[] =
				{
					D3D11_MESSAGE_SEVERITY_INFO
				};

				// Suppress individual messages by their ID
				D3D11_MESSAGE_ID DenyIds[] = {
					D3D11_MESSAGE_ID_DEVICE_DRAW_RENDERTARGETVIEW_NOT_SET,
				};

				D3D11_INFO_QUEUE_FILTER NewFilter = {};
				NewFilter.DenyList.NumSeverities = _countof(Severities);
				NewFilter.DenyList.pSeverityList = Severities;
				NewFilter.DenyList.NumIDs = _countof(DenyIds);
				NewFilter.DenyList.pIDList = DenyIds;


				infoQueue->PushStorageFilter(&NewFilter);
				infoQueue->SetBreakOnSeverity(D3D11_MESSAGE_SEVERITY_WARNING, true);
				infoQueue->SetBreakOnID(D3D11_MESSAGE_ID_DEVICE_DRAW_RENDERTARGETVIEW_NOT_SET, false);
			}
		}
	}
 
	if (!UpdateBuffersD3D11(hwnd))
		return false;

 	// Setup Dear ImGui context
	IMGUI_CHECKVERSION();
	ImGui::SetAllocatorFunctions(
		[](size_t size, void* /*user_data*/)
		{
			return xr_malloc(size);
		},
		[](void* ptr, void* /*user_data*/)
		{
			xr_free(ptr);
		}
	);

	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO(); (void)io;


	auto path = FS.get_path("$fs_root$");
	std::string filepath = std::string(path->m_Path) + "bins\\font_imgui.ttf";
	io.FontDefault = io.Fonts->AddFontFromFileTTF(filepath.c_str(), 16.0f, nullptr, io.Fonts->GetGlyphRangesCyrillic());

	// Setup Dear ImGui style
	// ImGui::StyleColorsDark();
	//ImGui::StyleColorsLight();

	extern void ImGui_InitializeStyle();
	ImGui_InitializeStyle();


	// Setup Platform/Renderer backends
	ImGui_ImplDX11_Init((ID3D11Device*) HWRenderDevice, (ID3D11DeviceContext*) HWRenderContext );
	ImGui_ImplWin32_Init(hwnd);
 

	Msg("DX11 Succesfull set device.");

	Msg(" HWSwapchain:    %p ", HWSwapchain);
 	Msg(" HWRenderDevice: %p", HWRenderDevice);
	Msg(" HWRenderContext:%p", HWRenderContext);
 	Msg(" RenderTexture:  %p", RenderTexture);
	Msg(" RenderSRV:	  %p", RenderSRV);
	Msg(" RenderRTV:	  %p", RenderRTV);
 	Msg(" RenderDSV:	  %p", RenderDSV);
	Msg(" SwapChainRTV:	  %p", SwapChainRTV);

	return true;
}

void ResizeBuffersD3D11(HWND& hwnd, u16 Width, u16 Height)
{
	if (RenderDSV != nullptr) {
		((ID3D11DepthStencilView*)RenderDSV)->Release();
		RenderDSV = nullptr;
	}

	if (RenderSRV != nullptr) {
		((ID3D11ShaderResourceView*)RenderSRV)->Release();
		RenderSRV = nullptr;
	}

	if (RenderRTV != nullptr) {
		((ID3D11RenderTargetView*)RenderRTV)->Release();
		RenderRTV = nullptr;
	}

	if (SwapChainRTV != nullptr) {
		((ID3D11RenderTargetView*)SwapChainRTV)->Release();
		SwapChainRTV = nullptr;
	}

	if (RenderTexture != nullptr) {
		((ID3D11Texture2D*)RenderTexture)->Release();
		RenderTexture = nullptr;
	}

	Msg("[DirectX Init] Resize Buffers DX, Targets DX");
	Msg("[DirectX Init] Width: %u, Height: %u", Width, Height);
	DXGI_MODE_DESC Desc = {};
	Desc.Width = Width;
	Desc.Height = Height;
	Desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	Desc.RefreshRate.Numerator = 0;
	Desc.RefreshRate.Denominator = 0;
	
	BOOL	bWindowed = !psDeviceFlags.is(rsFullscreen);
 	((IDXGISwapChain*)HWSwapchain)->SetFullscreenState(!bWindowed, NULL);

	HRESULT R = ((IDXGISwapChain*)HWSwapchain)->ResizeTarget(&Desc);
	R_CHK(R);

	R = ((IDXGISwapChain*)HWSwapchain)->ResizeBuffers(
		0, 
		Width,
		Height,
		DXGI_FORMAT_UNKNOWN,
		DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH
	);
	R_CHK(R);

	UpdateBuffersD3D11(hwnd);
}

void DestroyD3D11()
{

	// Cleanup
	ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();

	if (RenderDSV != nullptr) {
		((ID3D11DepthStencilView*)RenderDSV)->Release();
		RenderDSV = nullptr;
	}

	if (RenderSRV != nullptr) {
		((ID3D11ShaderResourceView*)RenderSRV)->Release();
		RenderSRV = nullptr;
	}

	if (RenderRTV != nullptr) {
		((ID3D11RenderTargetView*)RenderRTV)->Release();
		RenderRTV = nullptr;
	}

	if (SwapChainRTV != nullptr) {
		((ID3D11RenderTargetView*)SwapChainRTV)->Release();
		SwapChainRTV = nullptr;
	}

	if (RenderTexture != nullptr) {
		((ID3D11Texture2D*)RenderTexture)->Release();
		RenderTexture = nullptr;
	}

	if (g_pAnnotation != nullptr)
	{
		((ID3DUserDefinedAnnotation*)g_pAnnotation)->Release();
		g_pAnnotation = nullptr;
	}

	if (HWRenderContext != nullptr) {
		((ID3D11DeviceContext*)HWRenderContext)->Release();
		HWRenderContext = nullptr;
	}

	if (HWRenderDevice != nullptr) {
		((ID3D11Device*)HWRenderDevice)->Release();
		HWRenderDevice = nullptr;
	}

	if (HWSwapchain != nullptr) {
		((IDXGISwapChain*)HWSwapchain)->Release();
		HWSwapchain = nullptr;
	}
}

void HW_OnAppActivate(HWND& hwnd)
{
	auto SwapChain = ((IDXGISwapChain*)HWSwapchain);

	if (SwapChain && psDeviceFlags.is(rsFullscreen))
	{
		ShowWindow(hwnd, SW_RESTORE);
		SwapChain->SetFullscreenState(TRUE, NULL);
	}
}

void HW_OnAppDeactivate(HWND& hwnd)
{
	auto SwapChain = ((IDXGISwapChain*)HWSwapchain);

	if (SwapChain && psDeviceFlags.is(rsFullscreen))
	{
		SwapChain->SetFullscreenState(FALSE, NULL);
		ShowWindow(hwnd, SW_MINIMIZE);
	}
}

#endif

// Важные параметры
u32 CRenderDevice::GetSwapchainWidth()
{
	return TargetWidth;
}

u32 CRenderDevice::GetSwapchainHeight()
{
	return TargetHeight;
}


