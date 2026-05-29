//----------------------------------------------------
// file: PSObject.cpp
//----------------------------------------------------
#include "stdafx.h"

#include "ParticlesObject.h"
#include "../xrEngine/defines.h"
#include "../Include/xrRender/RenderVisual.h"
#include "../Include/xrRender/ParticleCustom.h"
#include "../xrEngine/render.h"
#include "../xrEngine/IGame_Persistent.h"
#include "../xrEngine/environment.h"
 

CParticlesObject::CParticlesObject(LPCSTR p_name, BOOL bAutoRemove, bool destroy_on_game_load) :  inherited(destroy_on_game_load)
{
	m_bFastUpdate = false;
	m_bPlaying = false;
	m_bLooped  = false;
	m_bAutoRemove = bAutoRemove;

	particle_name = p_name;
	renderable.visual = nullptr;

	float time_limit = 1.0f;
	if (!g_dedicated_server)
	{
		// create visual
		renderable.visual = Render->model_CreateParticles(p_name);
		if (renderable.visual)
		{
			IParticleCustom* V = renderable.visual->dcast_ParticleCustom();
			if (V != nullptr)
				time_limit = V->GetTimeLimit();
		}
	}

	if (time_limit > 0.f)
		m_iLifeTime = iFloor(time_limit * 1000.f);
	else
	{
		if (bAutoRemove)
			R_ASSERT3(!m_bAutoRemove, "Can't set auto-remove flag for looped particle system.", p_name);
		else
		{
			m_iLifeTime = 0;
			m_bLooped = true;
		}
	}

	// spatial
	SpatialComponent->spatial.type = 0;
	SpatialComponent->spatial.sector = nullptr;
	dwLastTime = Device.dwTimeGlobal;
}

//----------------------------------------------------
CParticlesObject::~CParticlesObject()
{
	//	we do not need this since CPS_Instance does it
	//	shedule_unregister		();

	renderable.visual = nullptr;
}

void CParticlesObject::UpdateSpatial()
{
	if (!renderable.visual)		return;
	if (g_dedicated_server)		return;
	// SpatialComponent->spatial.hud_spatial = this->m_bHud;

	// spatial	(+ workaround occasional bug inside particle-system)
	vis_data& vis = renderable.visual->getVisData();
	if (!renderable.visual)		return;
	
	if (_valid(vis.sphere))
	{
		Fvector	P;	float	R;
		renderable.xform.transform_tiny(P, vis.sphere.P);
		R = vis.sphere.R;
		if (0 == SpatialComponent->spatial.type)
		{
			// First 'valid' update - register
			SpatialComponent->spatial.type = STYPE_PARTICLE;
			SpatialComponent->spatial.sphere.set(P, R);
			spatial_register();
		}
		else 
		{
			BOOL	bMove = FALSE;
			if (!P.similar(SpatialComponent->spatial.sphere.P, EPS_L * 10.f))		bMove = TRUE;
			if (!fsimilar(R, SpatialComponent->spatial.sphere.R, 0.15f))			bMove = TRUE;
			if (bMove) 
			{
				SpatialComponent->spatial.sphere.set(P, R);
				spatial_move();
			}
		}
	}
}

const shared_str CParticlesObject::Name()
{
	if (!renderable.visual || g_dedicated_server)	return "";
 
	IParticleCustom* V = renderable.visual->dcast_ParticleCustom();
	return (V) ? V->Name() : "";
}

//----------------------------------------------------
void CParticlesObject::Play(bool bHudMode, bool isFireMode)
{
	if (!renderable.visual)		return;
	if (g_dedicated_server)		return;

	IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual); VERIFY(V);

	// Пока так поченил 
	// if (bHudMode)
	// {
	// 	V->SetHudMode(bHudMode);
	// 	V->SetFirePoint(isFireMode);
	// }

	V->Play();
	dwLastTime = Device.dwTimeGlobal - 33ul;
 	
  	// m_bHud	    = bHudMode;
 
	if (!IsLooped())
		m_iLifeTime = iFloor(V->GetTimeLimit() * 1000.f);

	m_bPlaying = true;
}

void CParticlesObject::play_at_pos(const Fvector& pos, BOOL xform)
{
	if (!renderable.visual || g_dedicated_server)		return;


	IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual); VERIFY(V);
	Fmatrix m; m.translate(pos);
	V->UpdateParent(m, zero_vel, xform);
	V->Play();
	dwLastTime = Device.dwTimeGlobal - 33ul;
  
 	if (!IsLooped())
		m_iLifeTime = iFloor(V->GetTimeLimit() * 1000.f);
 	m_bPlaying = true;
}

void CParticlesObject::Stop(BOOL bDefferedStop)
{
	if (!renderable.visual || g_dedicated_server)		return;
 
	IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual); VERIFY(V);
	V->Stop(bDefferedStop);

	if (!bDefferedStop)
		m_bPlaying = false;
 }

void CParticlesObject::shedule_Update(u32 _dt)
{
	if (m_uLastFrame == Device.dwFrame)				return;
	m_uLastFrame = Device.dwFrame;

	if (!renderable.visual || g_dedicated_server)	return;
 	if (!m_bPlaying && !m_bAutoRemove)				return;

	if (m_bAutoStop && m_bPlaying && !IsPlaying())
 		Stop(FALSE);
 
	inherited::shedule_Update(_dt);

	if (m_bDead) return;
 
 	u32 dt = Device.dwTimeGlobal - dwLastTime;
	if (dt)
	{
 		IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
		V->OnFrame(dt);
		dwLastTime = Device.dwTimeGlobal;
	}
	
 	UpdateSpatial();
}

float CParticlesObject::shedule_Scale()
{	
	return Device.vCameraPosition.distance_to(Position()) / 200;
}

void CParticlesObject::SetXFORM(const Fmatrix& m)
{
	if (!renderable.visual || g_dedicated_server)		return;
 
	IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual); VERIFY(V);
	V->UpdateParent(m, zero_vel, TRUE);
	renderable.xform.set(m);
	UpdateSpatial();
}

void CParticlesObject::UpdateParent(const Fmatrix& m, const Fvector& vel)
{
	if (!renderable.visual || g_dedicated_server)		return;

	IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual); VERIFY(V);
	V->UpdateParent(m, vel, FALSE);
	UpdateSpatial();
}

Fvector& CParticlesObject::Position()
{
	if (!renderable.visual || g_dedicated_server)
	{
		static Fvector _pos = Fvector().set(0, 0, 0);
		return _pos;
	}

	vis_data& vis = renderable.visual->getVisData();
	return vis.sphere.P;
}

void CParticlesObject::renderable_Render()
{
	if (!m_bPlaying || m_bDead) return;

	// Нужно передалть на IXray- v2v3v4 санин вариант с FastUpdate по DT
	if (m_bFastUpdate)
	{
		u32 dt = Device.dwTimeGlobal - dwLastTime;
		if (dt)
		{
			IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
			V->OnFrame(dt);
			dwLastTime = Device.dwTimeGlobal;
 		}
 	}

	m_lastIsRenderabled = true;
 	::Render->set_Transform(&renderable.xform);
	::Render->add_Visual(renderable.visual);
}

bool CParticlesObject::IsAutoRemove()
{
	return m_bAutoRemove;
}

void CParticlesObject::SetAutoRemove(bool auto_remove)
{
 	m_bAutoRemove = auto_remove;
}

void CParticlesObject::SetLiveUpdate(bool value)
{
	if (!renderable.visual || g_dedicated_server)		return;

	IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
	V->SetLiveUpdate(value);
}

bool CParticlesObject::GetLiveUpdate()
{
	if (!renderable.visual || g_dedicated_server)		return false;

	IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
 	return V->GetLiveUpdate();
}

//играются ли партиклы, отличается от PSI_Alive, тем что после
//остановки Stop партиклы могут еще доигрывать анимацию IsPlaying = true
bool CParticlesObject::IsPlaying()
{
	if (!renderable.visual || g_dedicated_server)		return false;
 
	IParticleCustom* V = smart_cast<IParticleCustom*>(renderable.visual);
  	return !!V->IsPlaying();
}
 