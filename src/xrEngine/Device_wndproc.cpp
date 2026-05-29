#include "stdafx.h"

#include "XR_IOConsole.h"
bool CRenderDevice::on_message	(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &result)
{
	switch (uMsg)
	{
		case WM_SYSKEYDOWN : 
		{
			return true;
		}
		break;

		case WM_ACTIVATE :
		{
			OnWM_Activate	(wParam, lParam);
			return			(false);
		}
		break;

		case WM_SETCURSOR : 
		{
			result			= 1;
			return			(true);
		}
		break;

		case WM_SYSCOMMAND : 
		{
 
			// Prevent moving/sizing and power loss in fullscreen mode
			switch (wParam) 
			{
				case SC_MOVE:
				case SC_SIZE:
				case SC_MAXIMIZE:
				case SC_MONITORPOWER:
					result	= 1;
					return	(true);
			}
			return			(false);
		}
		break;

		case WM_CLOSE : 
		{
			Msg("Close Window");
			exit(-1);
			result			= 0;
			return			(true);
		}
		break;

	}

	return					(false);
}
//-----------------------------------------------------------------------------
// Name: WndProc()
// Desc: Static msg handler which passes messages to the application class.
//-----------------------------------------------------------------------------
LRESULT CALLBACK WndProc( HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam )
{
	LRESULT		result;
	if (Device.on_message(hWnd, uMsg, wParam, lParam, result))
		return	(result);

	return		(DefWindowProc(hWnd, uMsg, wParam, lParam));
}
