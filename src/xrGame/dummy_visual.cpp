#include "StdAfx.h"
#include "dummy_visual.h"


enum {
	flUseSwitches = u32(1) << 0,
	flSwitchOnline = u32(1) << 1,
	flSwitchOffline = u32(1) << 2,
	flInteractive = u32(1) << 3,
	flVisibleForAI = u32(1) << 4,
	flUsefulForAI = u32(1) << 5,
	flOfflineNoMove = u32(1) << 6,
	flUsedAI_Locations = u32(1) << 7,
	flGroupBehaviour = u32(1) << 8,
	flCanSave = u32(1) << 9,
	flVisibleForMap = u32(1) << 10,
	flUseSmartTerrains = u32(1) << 11,
	flCheckForSeparator = u32(1) << 12,
};


CDummyVisual::CDummyVisual()
{
	m_server_flags.set(flUsedAI_Locations, 0);	// вырубление для обновления AI Location !
}

CDummyVisual::~CDummyVisual()
{
	spatial_unregister();		// При удаление убаем из рендера
	cNameVisual_set(0);
}

void CDummyVisual::CreateModel( shared_str Section)
{
	if (!pSettings->section_exist(Section)) return;
	if (!pSettings->line_exist(Section, "visual")) return;

	// возможно не нужно вообще если задавать visual Самому
	Load(*Section);	// spatial react to sound (disable !)
 
	shared_str visual = pSettings->r_string(Section, "visual");
	cNameVisual_set(*visual);
 	spatial_register();			// Регистрация в спейсе рендера

	Position().set(0, 0, 0);
}
 
void CDummyVisual::CreateModelV( shared_str Visual)
{
	cNameVisual_set(*Visual);
 	spatial_register();			// Регистрация в спейсе рендера
}
 
void CDummyVisual::UpdatePosition(Fvector& pos)
{
	Position().set(pos);
	spatial_move();	// Важное место у нас обьект реал тайм двигается это нужно обновлять !!
}

void CDummyVisual::UpdateDirection(Fvector& HPB)
{
	float Yaw	= HPB.x;
	float Pitch = HPB.y;
	float Roll	= HPB.z;
 	XFORM().setHPB(Yaw, Pitch, Roll);
}

void CDummyVisual::UpdateVisual(shared_str visual)
{
	if (!visual.size()) return;
	if (cNameVisual() == visual) return;

	cNameVisual_set(visual);
}
 
void CDummyVisual::Show(bool state)
{
	this->setEnabled(state);
	this->setVisible(state);		// Задает флаг в spatial space | STYPE_RENDERABLE
}