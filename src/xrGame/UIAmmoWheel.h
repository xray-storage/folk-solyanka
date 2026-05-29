#pragma once
#include "ui/UIDialogWnd.h"
#include "ui/UIWndCallback.h"
#include <unordered_map>

constexpr u8 ammo_max = 12;

class CUIStatic;
class CUI3tButton;
class CUITextWnd;

class CUIAmmoWheel : public CUIDialogWnd, public CUIWndCallback
{
	u32 aw_cooldown = 0;
	u32 ui_delay = 0;
	Fvector4 clr_icon_1 = { 255.0f, 255.0f, 255.0f, 255.0f };
	Fvector4 clr_icon_2 = { 70.0f, 255.0f, 255.0f, 255.0f };
	shared_str section_curr = nullptr;
	const float ico_size = 0.7f;

	struct IconAxis {
		float x1, y1, x2, y2;
		float w, h;
	};

	std::unordered_map<std::string, u16> ammo_inv;
	std::unordered_map<u16, u16> key;
	xr_map<int, u8> nums_dik;
	xr_map<u8, bool> avail;
	xr_vector<shared_str> ammo_list;

	CUIStatic* dialog;
	CUIStatic* background;
	CUIStatic* extended;
	CUIStatic* box_r;
	CUIStatic* box_icon_tmp_r;

//
	CUIStatic* box[ammo_max + 1] = {};
	CUIStatic* box_icon[ammo_max + 1] = {};
	CUIStatic* box_icon_r[ammo_max + 1] = {};
	CUIStatic* box_icon_tmp[ammo_max + 1] = {};
	CUITextWnd* box_num[ammo_max + 1] = {};
	CUITextWnd* box_txt[ammo_max + 1] = {};
	CUITextWnd* box_txt_r[ammo_max + 1] = {};
	CUI3tButton* box_btn[ammo_max + 1] = {};
	CUIStatic* box_hl_1[ammo_max + 1] = {};
	CUIStatic* box_hl_2[ammo_max + 1] = {};

	void		ResetWheel();
	void		ResetWheel(u8 i);
public:
	CUIAmmoWheel();
	~CUIAmmoWheel();

	void Init();
	void Reset(CWeapon* wpn);

	virtual void	Update();
	virtual void	SendMessage							(CUIWindow* pWnd, s16 msg, void* pData = NULL);
	virtual bool	OnKeyboardAction					(int dik, EUIMessages keyboard_action);

	u32		get_aw_cooldown() const { return aw_cooldown; }
	void	set_aw_cooldown(u32 value) { aw_cooldown = value; }

	u32		get_ui_delay() const { return ui_delay; }
	void	set_ui_delay(u32 value) { ui_delay = value; }

	void	start_ui_wheel();

	void	xr_stdcall		OnAmmoClicked		(CUIWindow* w, void* d);

private:
	void Close();
	void OnAmmo(u16 n);
	void SwitchNextAmmo();
	xr_vector<std::string> get_ammo(LPCSTR section, u16 id);

	void					set_icon(LPCSTR sec, bool hidden, CUIWindow* XML_temp, CUIStatic* XML_box, CUIStatic* XML_box_small = nullptr);	

	inline IconAxis get_item_axis(LPCSTR section)
	{
		constexpr float grid_size = 50.0f;

		float inv_grid_x      = pSettings->r_float(section, "inv_grid_x");
		float inv_grid_y      = pSettings->r_float(section, "inv_grid_y");
		float inv_grid_width  = pSettings->r_float(section, "inv_grid_width");
		float inv_grid_height = pSettings->r_float(section, "inv_grid_height");

		float x1 = inv_grid_x * grid_size;
		float y1 = inv_grid_y * grid_size;
		float w  = inv_grid_width * grid_size;
		float h  = inv_grid_height * grid_size;
		float x2 = x1 + w;
		float y2 = y1 + h;

		return { x1, y1, x2, y2, w, h };
	}


};
