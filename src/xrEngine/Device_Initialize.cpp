#include "stdafx.h"
#include "resource.h"

extern LRESULT CALLBACK WndProc( HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam );

#include "IGame_Persistent.h"

void CRenderDevice::Initialize			()
{
	Msg("$ Initializing Engine...");
	TimerGlobal.Start			();
	TimerMM.Start				();
 
    if (g_dedicated_server)        return;

	// Unless a substitute hWnd has been specified, create a window to render into
    if( m_hWnd == NULL)
    {
		const char*	wndclass ="S.T.A.L.K.E.R.: Folk Solyanka";

        // Register the windows class
		HINSTANCE hInstance = (HINSTANCE)GetModuleHandle(0);
        WNDCLASS wndClass = { 0, WndProc, 0, 0, hInstance,
                              LoadIcon( hInstance, MAKEINTRESOURCE(IDI_ICON1) ),
                              LoadCursor( NULL, IDC_ARROW ),
                              (HBRUSH)GetStockObject(BLACK_BRUSH),
                              NULL, wndclass };
        RegisterClass( &wndClass );

        // Set the window's initial style
        m_dwWindowStyle = WS_BORDER | WS_DLGFRAME;

        // Set the window's initial width
        if (g_dedicated_server)
        {
            RECT rc;
            SetRect(&rc, 0, 0, 800, 600);
            AdjustWindowRect( &rc, m_dwWindowStyle, FALSE);
 
            m_hWnd = CreateWindowEx(WS_EX_TOPMOST,
                wndclass, "S.T.A.L.K.E.R.: Folk Solyanka",
                m_dwWindowStyle,
                0, 0,
                800, 600, 0L,
                0, hInstance, 0L);
        }
        else
        {
            RECT rc;
            SetRect(&rc, 0, 0, 1920, 1080);
            AdjustWindowRect(&rc, m_dwWindowStyle, FALSE);

            m_hWnd = CreateWindowEx(WS_EX_TOPMOST,
                wndclass, "S.T.A.L.K.E.R.: Folk Solyanka",
                m_dwWindowStyle,
                0, 0,
                1920, 1080, 0L,
                0, hInstance, 0L);
        }
    }

    // Save window properties
    m_dwWindowStyle = GetWindowLong( m_hWnd, GWL_STYLE );
    GetWindowRect	( m_hWnd, &m_rcWindowBounds );
    GetClientRect	( m_hWnd, &m_rcWindowClient );

    if (!g_dedicated_server)
        SetWindowLong(m_hWnd, GWL_STYLE, m_dwWindowStyle = (WS_POPUP | WS_VISIBLE));
 
}

