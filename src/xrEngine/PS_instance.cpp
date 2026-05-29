//----------------------------------------------------
// file: TempObject.cpp
//----------------------------------------------------
#include "stdafx.h"
#include "ps_instance.h"
#include "IGame_Persistent.h"

CPS_Instance::CPS_Instance			(bool destroy_on_game_load)	:	 m_destroy_on_game_load	(destroy_on_game_load)
{
 	dwTimeOfNextExecute = Device.dwTimeGlobal;
	dwTimeOfLastExecute = Device.dwTimeGlobal;

	g_pGamePersistent->csCopy.lock();
 	g_pGamePersistent->ps_active.insert		(this);
 	g_pGamePersistent->csCopy.unlock();

	renderable.pROS_Allowed					= FALSE;

	m_iLifeTime								= int_max;
	m_bAutoRemove							= TRUE;
	m_bDead									= FALSE;

	SpatialComponent->spatial.type			= 0;  // —брос типа SpatialComponent!
}

//----------------------------------------------------
CPS_Instance::~CPS_Instance					()
{
 	g_pGamePersistent->csCopy.lock();
	auto it = g_pGamePersistent->ps_active.find(this);
   	if (it != g_pGamePersistent->ps_active.end())
		g_pGamePersistent->ps_active.erase		(it);
	g_pGamePersistent->csCopy.unlock();
}

//----------------------------------------------------
void CPS_Instance::shedule_Update	(u32 dt)
{
   	m_iLifeTime						-= dt;

 	if (m_bDead)					return;

	if (m_bAutoRemove && m_iLifeTime <= 0)
  		PSI_destroy();
}

//----------------------------------------------------
void CPS_Instance::PSI_destroy		()
{
	m_bDead								= TRUE;
	m_iLifeTime							= 0;

	g_pGamePersistent->csCopy.lock();
	g_pGamePersistent->ps_destroy.push_back	(this);
	g_pGamePersistent->csCopy.unlock();
}

//----------------------------------------------------
void CPS_Instance::PSI_internal_delete		()
{
	CPS_Instance*	self = this;
	xr_delete		(self);
}
