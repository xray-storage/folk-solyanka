#include "StdAfx.h"
#include "UILeaderPanel.h"
#include "ui/UIXmlInit.h"
#include "ui/UIStatic.h"
#include "ui/UIFrameWindow.h"
#include "ui/UI3tButton.h"
#include "ui/UIListBox.h"
#include "ui/UIEditBox.h"
#include "ui/UIListBoxItem.h"

#include "game_cl_mp.h"
#include "Level.h"
#include "UIAdminSpawner.h"
#include "dinput.h"

CUILeaderPanel::CUILeaderPanel() 
{
	Init();
}

CUILeaderPanel::~CUILeaderPanel() {}

void CUILeaderPanel::Init()
{
	CUIXml uiXml;
	uiXml.Load(CONFIG_PATH, UI_PATH, "ui_dashboard.xml");

	SetWndRect(UI().is_widescreen() ? Frect().set(0, 0, 1920, 1080) : Frect().set(0, 0, 1024, 768));

	m_pBack = xr_new<CUIStatic>();
	m_pBack->SetAutoDelete(true);
	AttachChild(m_pBack);
	CUIXmlInit::InitStatic(uiXml, "background", 0, m_pBack);

	//right = xr_new<CUIFrameWindow>();
	//right->SetAutoDelete(true);
	//AttachChild(right);
	//CUIXmlInit::InitFrameWindow(uiXml, "right_frame", 0, right);

	//left = xr_new<CUIFrameWindow>();
	//left->SetAutoDelete(true);
	//AttachChild(left);
	//CUIXmlInit::InitFrameWindow(uiXml, "left_frame", 0, left);

	list = xr_new<CUIListBox>();
	list->SetAutoDelete(true);
	m_pBack->AttachChild(list);
	CUIXmlInit::InitListBox(uiXml, "list_box", 0, list);

	textbox = xr_new<CUIEditBox>();
	textbox->SetAutoDelete(true);
	m_pBack->AttachChild(textbox);
	CUIXmlInit::InitEditBox(uiXml, "edit_box", 0, textbox);

	btn_add = xr_new<CUI3tButton>();
	btn_add->SetAutoDelete(true);
	m_pBack->AttachChild(btn_add);
	CUIXmlInit::Init3tButton(uiXml, "add_player", 0, btn_add);

	btn_remove = xr_new<CUI3tButton>();
	btn_remove->SetAutoDelete(true);
	m_pBack->AttachChild(btn_remove);
	CUIXmlInit::Init3tButton(uiXml, "remove_player", 0, btn_remove);

	btn_update = xr_new<CUI3tButton>();
	btn_update->SetAutoDelete(true);
	m_pBack->AttachChild(btn_update);
	CUIXmlInit::Init3tButton(uiXml, "update_list", 0, btn_update);

	btn_spawner = xr_new<CUI3tButton>();
	btn_spawner->SetAutoDelete(true);
	m_pBack->AttachChild(btn_spawner);
	CUIXmlInit::Init3tButton(uiXml, "open_spawner", 0, btn_spawner);

	(this->*(&CUILeaderPanel::UpdateList))(this, nullptr);

	Register	(list);
	AddCallback	(list,			LIST_ITEM_CLICKED,			CUIWndCallback::void_function( this, &CUILeaderPanel::Select) );
	
	Register	(btn_add);
	AddCallback	(btn_add,		BUTTON_CLICKED,				CUIWndCallback::void_function( this, &CUILeaderPanel::Add) );

	Register	(btn_remove);
	AddCallback	(btn_remove,	BUTTON_CLICKED,				CUIWndCallback::void_function( this, &CUILeaderPanel::Remove) );

	Register	(btn_update);
	AddCallback	(btn_update,	BUTTON_CLICKED,				CUIWndCallback::void_function( this, &CUILeaderPanel::UpdateList ) );

	Register	(btn_spawner);
	AddCallback	(btn_spawner,	BUTTON_CLICKED,				CUIWndCallback::void_function( this, &CUILeaderPanel::OpenSpawner ) );
}

void CUILeaderPanel::Select(CUIWindow* w, void* d)
{
}

void CUILeaderPanel::Add(CUIWindow* w, void* d)
{
	game_cl_mp* mp = smart_cast<game_cl_mp*>(&Game());
	if (!mp)
		return;

	if (textbox->GetText() && strlen(textbox->GetText()) == 0)
		return;

	const u8 leader_team = Game().local_player->team_leading;

	auto it = std::find(mp->community_cache_members[leader_team].begin(), mp->community_cache_members[leader_team].end(), textbox->GetText());

	if (it != mp->community_cache_members[leader_team].end())
		return;

	NET_Packet P;
	Game().u_EventGen(P, GE_GAME_EVENT, -1);
	P.w_u16(GAME_EVENT_LEADER_CHANGE_MEMBER);
	P.w_u8(static_cast<u8>(EVENT_VALUE::ADD_MEMBER));
	P.w_u8(Game().local_player->team_leading);
	P.w_stringZ(textbox->GetText());
	Game().u_EventSend(P);

	list->AddTextItem(textbox->GetText());
	textbox->ClearText();

	mp->community_cache_members[leader_team].push_back(textbox->GetText());
	//UpdateList(w, d);
}

void CUILeaderPanel::Remove(CUIWindow* w, void* d)
{
	game_cl_mp* mp = smart_cast<game_cl_mp*>(&Game());
	if (!mp)
		return;

	CUIListBoxItem* itm = list->GetSelectedItem();
	if (!itm) return;

	const u8 leader_team = Game().local_player->team_leading;

	if (leader_team == u8(-1))
		return;

	auto it = std::find(mp->community_cache_members[leader_team].begin(), mp->community_cache_members[leader_team].end(), itm->GetText());

	if (it == mp->community_cache_members[leader_team].end())
		return;

	NET_Packet P;
	Game().u_EventGen(P, GE_GAME_EVENT, -1);
	P.w_u16(GAME_EVENT_LEADER_CHANGE_MEMBER);
	P.w_u8(static_cast<u8>(EVENT_VALUE::REMOVE_MEMBER));
	P.w_u8(leader_team);
	P.w_stringZ(itm->GetText());
	Game().u_EventSend(P);

	mp->community_cache_members[leader_team].erase(it);

	UpdateList(w, d);
}

void CUILeaderPanel::UpdateList(CUIWindow* w, void* d)
{
	game_cl_mp* mp = smart_cast<game_cl_mp*>(&Game());
	if (!mp)
		return;

	list->Clear();

	for (const auto& member : mp->community_cache_members[Game().local_player->team_leading])
	{
		list->AddTextItem(member.c_str());
	}
}

void CUILeaderPanel::OpenSpawner(CUIWindow* w, void* d)
{
	game_cl_mp* tmp_game = smart_cast<game_cl_mp*>(&Game());
	if (!tmp_game)
		return;

	if (tmp_game->m_pAdminSpawnerWindow)
	{
		tmp_game->m_pAdminSpawnerWindow->Init();
		tmp_game->m_pAdminSpawnerWindow->ShowDialog(true);
		this->HideDialog();
	}
}

void CUILeaderPanel::SendMessage(CUIWindow* pWnd, s16 msg, void* pData)
{
	CUIWndCallback::OnEvent(pWnd, msg, pData);
}

bool CUILeaderPanel::OnKeyboardAction(int dik, EUIMessages keyboard_action)
{
	if (keyboard_action == WINDOW_KEY_PRESSED && (dik == DIK_ESCAPE || is_binded(kQUIT, dik)))
	{
		HideDialog();
		return true;
	}
	return CUIDialogWnd::OnKeyboardAction(dik, keyboard_action);
}
