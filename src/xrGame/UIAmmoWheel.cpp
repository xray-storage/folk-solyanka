#include "StdAfx.h"
#include "UIAmmoWheel.h"
#include "ui/UIXmlInit.h"
#include "ui/UIStatic.h"
#include "ui/UIHelper.h"
#include "ui/UI3tButton.h"
#include "Weapon.h"
#include "Level.h"
#include "Inventory.h"
#include "Actor.h"
#include "WeaponMagazined.h"
#include "dinput.h";

CUIAmmoWheel::CUIAmmoWheel() 
{
	nums_dik[DIK_1] = 1;
	nums_dik[DIK_NUMPAD1] = 1;

	nums_dik[DIK_2] = 2;
	nums_dik[DIK_NUMPAD2] = 2;

	nums_dik[DIK_3] = 3;
	nums_dik[DIK_NUMPAD3] = 3;

	nums_dik[DIK_4] = 4;
	nums_dik[DIK_NUMPAD4] = 4;

	nums_dik[DIK_5] = 5;
	nums_dik[DIK_NUMPAD5] = 5;

	nums_dik[DIK_6] = 6;
	nums_dik[DIK_NUMPAD6] = 6;

	nums_dik[DIK_7] = 7;
	nums_dik[DIK_NUMPAD7] = 7;

	nums_dik[DIK_8] = 8;
	nums_dik[DIK_NUMPAD8] = 8;

	nums_dik[DIK_9] = 9;
	nums_dik[DIK_NUMPAD9] = 9;

	Init();
}

CUIAmmoWheel::~CUIAmmoWheel() {}

void CUIAmmoWheel::Init()
{
	SetWndRect({ 0.0f ,0.0f ,1024.0f ,768.0f });

	CUIXml uiXml;
	uiXml.Load( CONFIG_PATH, UI_PATH, "ui_wheel_ammo.xml");
	
	//CUIXmlInit xml_init;
	//xml_init.InitWindow(uiXml, "wheel_main", 0, this);

	dialog = xr_new<CUIStatic>();
	dialog->SetAutoDelete(true);
	AttachChild(dialog);
	CUIXmlInit::InitStatic(uiXml, "wheel", 0, dialog);

	background = xr_new<CUIStatic>();
	background->SetAutoDelete(true);
	dialog->AttachChild(background);
	CUIXmlInit::InitStatic(uiXml, "wheel:background", 0, background);

	extended = xr_new<CUIStatic>();
	extended->SetAutoDelete(true);
	dialog->AttachChild(extended);
	CUIXmlInit::InitStatic(uiXml, "wheel:extended", 0, extended);
	
	box_r = xr_new<CUIStatic>();
	box_r->SetAutoDelete(true);
	dialog->AttachChild(box_r);
	CUIXmlInit::InitStatic(uiXml, "wheel:result", 0, box_r);
	
	box_icon_tmp_r = xr_new<CUIStatic>();
	box_icon_tmp_r->SetAutoDelete(true);
	box_r->AttachChild(box_icon_tmp_r);
	CUIXmlInit::InitStatic(uiXml, "ammo:icon", 0, box_icon_tmp_r);

	for (u8 i = 1; i <= ammo_max; ++i)
	{
		string256 str;
		xr_sprintf(str, sizeof(str), "wheel:alt:box_%d", i);

		box[i]          = UIHelper::CreateStatic(uiXml, str, dialog);
		box_hl_1[i]     = UIHelper::CreateStatic(uiXml, "ammo:highlight", box[i]);
		box_hl_2[i]     = UIHelper::CreateStatic(uiXml, "ammo:highlight", box[i]);
		box_icon[i]     = UIHelper::CreateStatic(uiXml, "ammo:icon", box[i]);
		box_icon_tmp[i] = UIHelper::CreateStatic(uiXml, "ammo:icon", box[i]);
		box_num[i]      = UIHelper::CreateTextWnd(uiXml, "ammo:num", box[i]);
		box_txt[i]      = UIHelper::CreateTextWnd(uiXml, "ammo:text", box[i]);
		box_btn[i]      = UIHelper::Create3tButton(uiXml, "ammo:btn", box[i]);

		string128 s1;
		xr_sprintf(s1, sizeof(s1 ), "btn_%d", i);
		box_btn[i]->SetWindowName(s1);
		Register		(box_btn[i]);
		AddCallbackStr	(s1, BUTTON_CLICKED, CUIWndCallback::void_function( this, &CUIAmmoWheel::OnAmmoClicked));
		box_icon_r[i]   = UIHelper::CreateStatic(uiXml, "ammo:icon", box_r);
		box_txt_r[i]    = UIHelper::CreateTextWnd(uiXml, "ammo:text_r", box_r);
	}
}

void CUIAmmoWheel::OnAmmoClicked(CUIWindow* w, void* d)
{
    for (int i = 1; i <= ammo_max; ++i)
    {
        if (w == box_btn[i]) {
            OnAmmo(i);
            break;
        }
    }
}

void CUIAmmoWheel::Close()
{
	if (IsShown())
	{
		HideDialog();
		Show(false);
	}
}
xr_vector<std::string> CUIAmmoWheel::get_ammo(LPCSTR section, u16 id)
{	
	xr_vector<std::string> ammo_list = {};
	
	CObject* obj = Level().Objects.net_Find(id);

	if (obj)
	{
		CWeapon* weapon = smart_cast<CWeapon*>(obj);

		if (!weapon)
			return {};
		
		for (const auto& ammo_sect : weapon->m_ammoTypes)
			ammo_list.push_back(ammo_sect.c_str());
	}

	return ammo_list;
}

xr_vector<shared_str> get_grenades(LPCSTR section)
{
	LPCSTR S = pSettings->r_string(section, "grenade_class");

	xr_vector<shared_str> grenades_types = {};

	if (S && S[0])
	{
		string128		_ammoItem;
		int				count = _GetItemCount(S);
		for (int it = 0; it < count; ++it)
		{
			_GetItem(S, it, _ammoItem);
			grenades_types.push_back(_ammoItem);
		}
	}

	return grenades_types;
}

u32 get_colore_vec(Fvector4& vec)
{
	return color_argb(vec.x, vec.y, vec.z, vec.w);
}

void CUIAmmoWheel::set_icon( LPCSTR sec, bool hidden, CUIWindow* XML_temp, CUIStatic* XML_box, CUIStatic* XML_box_small)
{
    const float ico_width = UI().is_widescreen() ? 0.8f : 1.0f;

    if (!XML_temp || !XML_box) {
        Msg("!ERROR utils_xml.set_icon | XML_box or XML_temp doesn't exist");
        return;
    }

    if (!sec || !pSettings->section_exist(sec)) {
        XML_box->Show(false);
        Msg("!ERROR utils_xml.set_icon | section [%s] doesn't exist in system ini", sec ? sec : "null");
        return;
    }

    IconAxis ico = get_item_axis(sec);

    if (ico.x2 == 0.0f) ico.w = ico.x2 - ico.x1;
    if (ico.h == 0.0f) ico.h = ico.y2 - ico.y1;

    XML_box->InitTexture("ui\\ui_icon_equipment");
    Frect tex_rect; tex_rect.set( ico.x1, ico.y1, ico.x2, ico.y2 );
    XML_box->SetTextureRect(tex_rect);
    XML_box->SetTextureColor( hidden ? get_colore_vec(clr_icon_2) : get_colore_vec(clr_icon_1) );
    XML_box->SetStretchTexture(true);
    XML_box->Show(true);

    // размеры и позиция контейнера (шаблона)
    Fvector2 pos = XML_temp->GetWndPos();
    float _w = XML_temp->GetWidth();
    float _h = XML_temp->GetHeight();

    float ratio = (ico.h != 0.0f) ? (ico.w / ico.h) : 1.0f;
    ico.w = ico.w * ico_size * ico_width;
    ico.h = ico.h * ico_size;

    float w = 0.0f, h = 0.0f;
    for (int i = 0; i < 2; ++i) {
        float w_t = 0.0f, h_t = 0.0f;
        bool resize = false;
        if (ico.w > _w) { w_t = ico.w - _w; resize = true; }
        if (ico.h > _h) { h_t = ico.h - _h; resize = true; }

        if (resize) {
            if (w_t >= h_t) {
                w = _w;
                h = (ratio != 0.0f) ? (w / ratio) : _h;
            } else {
                h = _h;
                w = h * ratio;
            }
        } else {
            w = ico.w;
            h = ico.h;
        }
    }

    float offset_x = (_w - w) * 0.5f;
    float offset_y = (_h - h) * 0.5f;

    XML_box->SetWndSize( Fvector2().set(w, h) );
    XML_box->SetWndPos( Fvector2().set(pos.x + offset_x, pos.y + offset_y) );

    shared_str ico_layer = nullptr;
    if (pSettings->line_exist(sec, "1icon_layer"))
        ico_layer = pSettings->r_string(sec, "1icon_layer");

    if (XML_box_small && ico_layer.size()) {
        float ico_layer_x = pSettings->line_exist(sec, "1icon_layer_x") ? pSettings->r_float(sec, "1icon_layer_x") : 0.0f;
        float ico_layer_y = pSettings->line_exist(sec, "1icon_layer_y") ? pSettings->r_float(sec, "1icon_layer_y") : 0.0f;
        float ico_layer_scale = pSettings->line_exist(sec, "1icon_layer_scale") ? pSettings->r_float(sec, "1icon_layer_scale") : 1.0f;

        if (ico_layer_x == 0.0f && ico_layer_y == 0.0f && ico_layer_scale == 1.0f) {
            set_icon(ico_layer.c_str(), hidden, XML_temp, XML_box_small, nullptr);
        }
    }
}

void CUIAmmoWheel::Update()
{
	CUIWindow::Update();

	for (u8 i = 1; i <= ammo_max; ++i)
	{
		if (box_btn[i])
		{
			if (box_btn[i]->CursorOverWindow())
			{
				box_icon_r[i]->Show(true);
				box_txt_r[i]->Show(true);
			}
			else
			{
				box_icon_r[i]->Show(false);
				box_txt_r[i]->Show(false);
			}
		}
	}
}

void CUIAmmoWheel::ResetWheel(u8 i)
{
	ammo_list.clear();

	avail[i] = false;
	box[i]->Show(false);
	box_hl_1[i]->Show(false);
	box_hl_2[i]->Show(false);
	box_num[i]->SetText("");
	box_txt[i]->SetText("");
	box_txt_r[i]->SetText("");
}

void CUIAmmoWheel::ResetWheel()
{
	ammo_list.clear();

	for (int i = 1, j = 0; j < ammo_max; ++i, ++j)
	{
		avail[i] = false;
		box[i]->Show(false);
		box_hl_1[i]->Show(false);
		box_hl_2[i]->Show(false);
		box_num[i]->SetText("");
		box_txt[i]->SetText("");
		box_txt_r[i]->SetText("");
	}
}

void CUIAmmoWheel::Reset(CWeapon* wpn)
{
	if (!wpn) return;

	CActor* actor = smart_cast<CActor*>(Level().CurrentViewEntity());

	if (!actor)
		return;

	u8 ammo_type = wpn->GetAmmoType();
	section_curr = wpn->m_section_id;
	bool gmode = wpn->IsGrenadeMode();

	const u16 m_id = wpn->ID();

	ResetWheel();

	ammo_list = gmode ? get_grenades(wpn->m_section_id.c_str()) : wpn->m_ammoTypes;

	if (ammo_list.empty())
		Close();
	
	ammo_inv.clear();

	for (const auto& it : actor->inventory().m_ruck)
	{
		CWeaponAmmo* pAmmo = it->cast_weapon_ammo();

		if (pAmmo)
			ammo_inv[it->m_section_id.c_str()] += pAmmo->m_boxCurr; //sporno
	}
    extended->Show((ammo_list.size() > 9));// && ( xr_strcmp(ammo_list[9].c_str(), "ammo_12x70_buck_self") != 0 ));

	u8 cnt = 0;
	key.clear();

	for (int i = 1, j = 0; j < ammo_max; ++i, ++j)
	{
		if (ammo_list.size() <= j)
			break;

		std::string section = ammo_list[j].c_str();

		if (!section.empty())/* && (section ~= "ammo_12x70_buck_self") and (self.show_verybad or ((not self.show_verybad))))*/
		{
			bool is_curr_ammo = (ammo_type == j); //(i - 1));
			box[i]->Show(true);
			box_hl_1[i]->Show(is_curr_ammo);
			box_hl_2[i]->Show(is_curr_ammo);
			
			avail[i] = ammo_inv[section] && (ammo_inv[section] > 0);
			set_icon(section.c_str(), (!avail[i]), box_icon[i], box_icon_tmp[i]);
			set_icon(section.c_str(), false, box_icon_tmp_r, box_icon_r[i]);
			
			cnt++;
			key[cnt] = i;
			if (avail[i] && i <= 9)
			{
				string64 ita;
				xr_sprintf(ita, sizeof(ita), "%d", cnt);
				box_num[i]->SetText(ita);
			}
			else
				box_num[i]->SetText("");
			
			string256 str = {};
			xr_sprintf(str, sizeof(str), "x%d", avail[i] ? ammo_inv[section] : 0);
			box_txt[i]->SetText(str);
			box_txt_r[i]->SetTextST(section.c_str());
		}
		else
		{
			//avail[i] = false;
			//box[i]->Show(false);
			ResetWheel(i);
		}
	}
}

void CUIAmmoWheel::SwitchNextAmmo()
{
    CActor* actor = smart_cast<CActor*>(Level().CurrentViewEntity());
    if (!actor)
        return;

    CWeaponMagazined* wpn = smart_cast<CWeaponMagazined*>(actor->inventory().ActiveItem());
	if (!wpn)
	{
		Close();
		return;
	}

    if (section_curr.size() > 0 && xr_strcmp(wpn->m_section_id.c_str(), section_curr.c_str()) == 0)
    {
        u8 ammo_type = wpn->GetAmmoType();
        int new_type = -1;

        for (u8 i = ammo_type + 2; i <= ammo_max; ++i)
        {
            if (avail[i])
            {
                new_type = i;
                break;
            }
        }

        if (new_type == -1)
        {
            for (u8 i = 1; i <= ammo_type; ++i)
            {
                if (avail[i])
                {
                    new_type = i;
                    break;
                }
            }
        }

        if (new_type != -1)
        {
            wpn->UnloadMagazine(true);
            wpn->SetAmmoType(new_type - 1);
			wpn->Action(kWPN_RELOAD, CMD_START);
        }
    }

    Close();
}

void CUIAmmoWheel::OnAmmo(u16 n)
{
	CActor* actor = smart_cast<CActor*>(Level().CurrentViewEntity());
	if (!actor)
		return;

	CWeaponMagazined* wpn = smart_cast<CWeaponMagazined*>(actor->inventory().ActiveItem());

	if (!wpn)
	{
		Close();
		return;
	}

	if (section_curr.size() > 0 && (xr_strcmp(section_curr.c_str(), wpn->m_section_id.c_str()) == 0) && avail[n])
	{	
		u8 ammo_type = wpn->GetAmmoType();
		if (ammo_type != n - 1)
		{
			wpn->UnloadMagazine(true);
			wpn->SetAmmoType(n - 1); // -- ammo type starts from 0
			wpn->Action(kWPN_RELOAD, CMD_START);
		}
	}

	Close();
}


bool CUIAmmoWheel::OnKeyboardAction(int dik, EUIMessages keyboard_action)
{
	bool res = CUIWindow::OnKeyboardAction(dik, keyboard_action);

	if (keyboard_action == WINDOW_KEY_HOLD && is_binded(kFWD, dik) || is_binded(kBACK, dik) || is_binded(kLEFT, dik) || is_binded(kRIGHT, dik))
	{
		CActor* actor = smart_cast<CActor*>(Level().CurrentViewEntity());
		if (actor)
		{
			actor->IR_OnKeyboardHold(dik);
			return false;
		}
	}

	if (!res && WINDOW_KEY_PRESSED == keyboard_action)
	{
		if (Device.dwTimeGlobal < aw_cooldown + 100)
			return false;

		auto bind = get_binded_action(dik);
		u8 num = nums_dik[dik];
		if (bind == kWPN_NEXT)
		{
			ui_delay = Device.dwTimeGlobal + 200;
			SwitchNextAmmo();
		}
		else if (num && key[num])
			OnAmmo(key[num]);
		else if (bind == kQUIT || bind == kUSE)
			Close();

		return true;
	}

	return res;
}

void CUIAmmoWheel::start_ui_wheel()
{
	CActor* actor = smart_cast<CActor*>(Level().CurrentViewEntity());
	if (!actor)
		return;

	CWeapon* wpn = smart_cast<CWeapon*>(actor->inventory().ActiveItem());

	if (!wpn)
		return;
	
	if (!IsShown())
	{
		ShowDialog(true);
		Reset(wpn);
			
		aw_cooldown = Device.dwTimeGlobal;
	}
}

void CUIAmmoWheel ::SendMessage(CUIWindow* pWnd, s16 msg, void* pData)
{
	CUIWndCallback::OnEvent(pWnd, msg, pData);
}
