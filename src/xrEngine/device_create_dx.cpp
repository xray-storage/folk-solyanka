#include "stdafx.h"
// Нужно для IXray Render
#include "factory_type.h"


bool CreateD3D11(HWND& hwnd);
bool UpdateBuffersD3D11(HWND& hwnd);
void ResizeBuffersD3D11(HWND& hwnd, u16 Width, u16 Height);
void DestroyD3D11();

extern void* HWRenderDevice;

bool CRenderDevice::InitRenderDevice(HWND& hwnd, APILevel API)
{

#ifdef USE_IXRAY
 	switch (API) 
	{
  		case APILevel::DX11:
			if (!CreateD3D11(hwnd))
			{
				Msg("Create DX11 Aborted");

				return false;
			}
			break;

 		default:
			break;
	}

	if (HWRenderDevice == nullptr) 
	{
		return false;
	}

	current_api = API;

	Msg("Create DX11 Succesful : Width: %u | Height: %u | HTWidth: %f | HTHeight: %f",
		Device.TargetWidth, Device.TargetHeight, Device.HalfTargetWidth, Device.HalfTargetHeight);

	Device.TargetWidth = psCurrentVidMode[0];
	Device.TargetHeight = psCurrentVidMode[1];

	return true;
#else 
 	Device.TargetWidth = psCurrentVidMode[0];
	Device.TargetHeight = psCurrentVidMode[1];
  	return false;
#endif 
}

void CRenderDevice::DestroyRenderDevice()
{

}

void ResizeBuffersD3D11(HWND& hwnd, u16 Width, u16 Height);

void CRenderDevice::ResizeWindow(u32 width, u32 height)
{
#ifdef USE_IXRAY
 	ResizeBuffersD3D11(m_hWnd, width, height);

 	u32		dwWindowStyle = 0;
	if (psDeviceFlags.is(rsFullscreen))
	{
		SetWindowLong(m_hWnd, GWL_STYLE, dwWindowStyle = (WS_POPUP | WS_VISIBLE));
	}
	else
	{
		RECT			m_rcWindowBounds;
		SetRect(&m_rcWindowBounds,
			0,
			0,
			width,
			height);

		AdjustWindowRect(&m_rcWindowBounds, dwWindowStyle, FALSE);

		SetWindowPos(m_hWnd,
			HWND_NOTOPMOST,
			m_rcWindowBounds.left,
			m_rcWindowBounds.top,
			(m_rcWindowBounds.right - m_rcWindowBounds.left),
			(m_rcWindowBounds.bottom - m_rcWindowBounds.top),
			SWP_SHOWWINDOW | SWP_NOCOPYBITS | SWP_DRAWFRAME);
	}

 	ShowCursor(FALSE);
	SetForegroundWindow(m_hWnd);
#endif
}
 
