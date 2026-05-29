#pragma once

#include "ui/UIStatic.h"

constexpr u8 HIT_FEEDBACK_COUNT = 2;
class CUIHitMark : public CUIStatic
{
	using inherited = CUIStatic;
	struct BonesColor
	{
		u16 bid = 0xffff;
		Fvector3 color = { 0.0f,0.0f,0.0f };
	};

	xr_vector<BonesColor> bones_vector;

	ref_sound sndHitFeedback[HIT_FEEDBACK_COUNT];

	u32 time;
	u16 head_bid;

	Fvector3 GetHitColorByBone(u16 bid);
	void ResetHitParams();
public:
	CUIHitMark();

	virtual ~CUIHitMark() { }

	u16 get_time_hit() const { return time; }
	u16 get_bone_id() const { return head_bid; }

	void DrawHitMark(u16 t, u16 bid);
	void InitializeBonesColors();
	void UpdateHitMarker();
};
