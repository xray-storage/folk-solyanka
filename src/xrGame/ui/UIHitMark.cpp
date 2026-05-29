#include "StdAfx.h"
#include "UIHitMark.h"
#include "Actor.h"
#include "UIGameCustom.h"
#include "../xrEngine/bone.h"
#include "../Include/xrRender/Kinematics.h"

CUIHitMark::CUIHitMark() : time (u32(-1)), head_bid (BI_NONE)
{
    InitTexture("ui\\ui_hit_mark");
    SetStretchTexture(true);
    SetWndSize(Fvector2().set(16, 16));
    float screen_cx = UI_BASE_WIDTH  * 0.5f;
    float screen_cy = UI_BASE_HEIGHT * 0.5f;
    float w = GetWidth();
    float h = GetHeight();

    Fvector2 pos;
    pos.x = screen_cx - w * 0.5f;
    pos.y = screen_cy - h * 0.5f;

    SetWndPos(pos);
    Show(false);
    sndHitFeedback[0].create("affects\\headshot_hit", st_Effect, 0);
    sndHitFeedback[1].create("affects\\headshot_hit2", st_Effect, 0);
}

Fvector3 CUIHitMark::GetHitColorByBone(u16 bid)
{
	if (bones_vector.empty()) return { 1.0f, 1.0f, 1.0f };

	auto it = std::find_if(bones_vector.begin(), bones_vector.end(),
		[bid](const BonesColor& p) -> bool
		{
			return p.bid == bid;
		});

	if (it == bones_vector.end())return { 1.0f, 1.0f, 1.0f };

	return it->color;
}

void CUIHitMark::ResetHitParams()
{
	//sndHitFeedback->stop();
	time = u32(-1);
	Show(false);
}
void CUIHitMark::InitializeBonesColors()
{
	if (!Actor()) return;

	bones_vector.clear();

	IKinematics* K = smart_cast<IKinematics*>(Actor()->Visual());

	std::pair<const char*, Fvector3> single[] = {
		{ "bip01_neck",         {0.529f, 0.051f, 0.529f} },
		{ "bip01_spine2",       {1.0f, 0.5725f, 0.0f} },
		{ "bip01_spine1",       {1.0f, 0.5725f, 0.0f} },
		{ "bip01_spine",        {1.0f, 0.5725f, 0.0f} },
		{ "bip01_r_clavicle",   {1.0f, 0.5725f, 0.0f} },
		{ "bip01_l_clavicle",   {1.0f, 0.5725f, 0.0f} },

		//right arm
		{ "bip01_r_upperarm",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_r_forearm",	{0.0f, 0.522f, 0.0f} },
		{ "bip01_r_hand",		{0.0f, 0.522f, 0.0f} },
		{ "bip01_r_finger0",	{0.0f, 0.522f, 0.0f} },
		{ "bip01_r_finger01",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_r_finger02",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_r_finger1",	{0.0f, 0.522f, 0.0f} },
		{ "bip01_r_finger11",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_r_finger12",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_r_finger2",	{0.0f, 0.522f, 0.0f} },
		{ "bip01_r_finger21",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_r_finger22",   {0.0f, 0.522f, 0.0f} },

		//left arm
		{ "bip01_l_upperarm",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_l_forearm",	{0.0f, 0.522f, 0.0f} },
		{ "bip01_l_hand",		{0.0f, 0.522f, 0.0f} },
		{ "bip01_l_finger0",	{0.0f, 0.522f, 0.0f} },
		{ "bip01_l_finger01",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_l_finger02",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_l_finger1",	{0.0f, 0.522f, 0.0f} },
		{ "bip01_l_finger11",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_l_finger12",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_l_finger2",	{0.0f, 0.522f, 0.0f} },
		{ "bip01_l_finger21",   {0.0f, 0.522f, 0.0f} },
		{ "bip01_l_finger22",   {0.0f, 0.522f, 0.0f} },
	};

	auto oi = K->LL_Bones();

	for (auto i = oi->begin(); i != oi->end(); ++i)
	{
		if (xr_strcmp("bip01_head", i->first.c_str()) == 0)
		{
			BonesColor b_clr;

			b_clr.bid = i->second;
			b_clr.color = { 1.0f, 0.0f, 0.0f }; //red for head
			head_bid = i->second;

			bones_vector.emplace_back(std::move(b_clr));

			auto& data = K->GetBoneData(i->second);
			const u16 child_cnt = data.GetNumChildren();

			for (u16 child = 0; child < child_cnt; child++)
			{
				BonesColor child_color;

				child_color.bid = data.GetChild(child).GetSelfID();
				child_color.color = { 1.0f, 0.0f, 0.0f }; //red for head children too

				bones_vector.emplace_back(std::move(child_color));
			}
		}

		for (const auto& it_single : single)
		{
			if (xr_strcmp(it_single.first, i->first.c_str()) != 0)
				continue;

			BonesColor b_clr;

			b_clr.bid = i->second;
			b_clr.color = it_single.second;

			bones_vector.emplace_back(std::move(b_clr));
		}
	}
}
void CUIHitMark::DrawHitMark(u16 t, u16 bid)
{
	if (t == u16(-1))
		return;

	if (bid == u16(-1))
		return;

	ResetHitParams();

	Fvector3 color = GetHitColorByBone(bid);
	SetTextureColor(color_argb_f(1.0f, color.x, color.y, color.z));

	Show(true);

	if (head_bid != BI_NONE && bid == head_bid)
	{
		s32 snd_idx = ::Random.randI(0, 2);
		sndHitFeedback[snd_idx].play(NULL, sm_2D);
	}
	time = Device.dwTimeGlobal + t;
}

void CUIHitMark::UpdateHitMarker()
{
	if (time != u32(-1) && Device.dwTimeGlobal >= time)
	{
		ResetHitParams();
	}
}