#pragma once

#include "ui/UIDialogWnd.h"
#include "ui/UIWndCallback.h"

class CUIWindow;
class CUIStatic;
class CUIListBox;
class CUIFrameWindow;
class CUIEditBox;
class CUI3tButton;

class CUILeaderPanel : public CUIDialogWnd, public CUIWndCallback
{
private:
	typedef CUIWindow	inherited;

	CUIStatic* m_pBack			= nullptr;
	//CUIFrameWindow* right		= nullptr;
	//CUIFrameWindow* left		= nullptr;
	CUIListBox* list			= nullptr;
	CUIEditBox* textbox			= nullptr;
	CUI3tButton* btn_add		= nullptr;
	CUI3tButton* btn_remove		= nullptr;
	CUI3tButton* btn_update		= nullptr;
	CUI3tButton* btn_spawner	= nullptr;

public:
						CUILeaderPanel();
	virtual				~CUILeaderPanel();

	virtual void		SendMessage(CUIWindow* pWnd, s16 msg, void* pData = NULL);
	virtual bool 		OnKeyboardAction(int dik, EUIMessages keyboard_action);

	void				Init();

	void	xr_stdcall		Add					(CUIWindow* w, void* d);
	void	xr_stdcall		Remove				(CUIWindow* w, void* d);
	void	xr_stdcall		Select				(CUIWindow* w, void* d);
	void	xr_stdcall		UpdateList			(CUIWindow* w, void* d);
	void	xr_stdcall		OpenSpawner			(CUIWindow* w, void* d);

	enum class EVENT_VALUE : u8
	{
		REMOVE_MEMBER = 0,
		ADD_MEMBER = 1
	};
};