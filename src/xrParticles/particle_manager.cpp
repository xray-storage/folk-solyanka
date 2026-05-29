//---------------------------------------------------------------------------
#include "stdafx.h"

#include "particle_manager.h"
#include "particle_effect.h"
#include "particle_actions_collection.h"


using namespace PAPI;

// system
CParticleManager PM;
PARTICLES_API IParticleManager* PAPI::ParticleManager() { return &PM; }

// 
CParticleManager::CParticleManager()
{
}

CParticleManager::~CParticleManager()
{
}

ParticleEffect* CParticleManager::GetEffectPtr(int effect_id)
{
	R_ASSERT(effect_id >= 0 && effect_id < (int)effect_vec.size());
	return effect_vec[effect_id];
}

ParticleActions* CParticleManager::GetActionListPtr(int a_list_num)
{
	R_ASSERT(a_list_num >= 0 && a_list_num < (int)m_alist_vec.size());
	return m_alist_vec[a_list_num];
}

#include <optick/optick.h>
// create
int CParticleManager::CreateEffect(u32 max_particles)
{
	auto Action = new ParticleEffect(max_particles);
	int effect_id = -1;
	// Первая попытка без лока
	csParticleEffectsLock.lock();

	if (!free_effects_ids.empty())
	{
		effect_id = free_effects_ids.front();
		free_effects_ids.pop_front();
		effect_vec[effect_id] = Action;
	}
	else
	{
		effect_id = effect_vec.size();
		effect_vec.push_back(Action);
	}
	csParticleEffectsLock.unlock();
	return effect_id;
}

void CParticleManager::DestroyEffect(int effect_id)
{
	std::lock_guard lock(csParticleEffectsLock);
	xr_delete(effect_vec[effect_id]);
	effect_vec[effect_id] = nullptr;
	free_effects_ids.push_back(effect_id); // <- вернуть ID
}

int	CParticleManager::CreateActionList()
{
	OPTICK_EVENT("CreateActionList Lock");

	auto* Action = xr_new<ParticleActions>();
	int list_id = -1;

	std::lock_guard lock(csParticleAListLock);

	if (!free_actionlist_ids.empty())
	{
		list_id = free_actionlist_ids.front();
		free_actionlist_ids.pop_front();
		m_alist_vec[list_id] = Action;
	}
	else
	{
		list_id = m_alist_vec.size();
		m_alist_vec.push_back(Action);
	}

	return list_id;
}

void CParticleManager::DestroyActionList(int alist_id)
{
	std::lock_guard lock(csParticleAListLock);
	R_ASSERT(alist_id >= 0 && alist_id < (int)m_alist_vec.size());
	xr_delete(m_alist_vec[alist_id]);
	m_alist_vec[alist_id] = nullptr;
	free_actionlist_ids.push_back(alist_id); // <- вернуть ID
}

// control
void CParticleManager::PlayEffect(int effect_id, int alist_id)
{
	// effect
	ParticleActions* pa = GetActionListPtr(alist_id);
	if (pa == NULL)		return; // ERROR

	pa->lock();
	// Step through all the actions in the action list.

	for (auto& it : *pa)
	{
		if (it)
			switch (it->type)
			{
			case PASourceID:
				static_cast<PASource*>(it)->m_Flags.set(PASource::flSilent, FALSE);
				break;
			case PAExplosionID:
				static_cast<PAExplosion*>(it)->age = 0.f;
				break;
			case PATurbulenceID:
				static_cast<PATurbulence*>(it)->age = 0.f;
				break;
			}
	}

	pa->unlock();
}

void CParticleManager::StopEffect(int effect_id, int alist_id, BOOL deffered)
{
	// Execute the specified action list.
	ParticleActions* pa = GetActionListPtr(alist_id);
	VERIFY(pa);
	if (pa == NULL)			return; // ERROR
	pa->lock();

	// Step through all the actions in the action list.
	for (auto& it : *pa)
	{
		switch (it->type)
		{
		case PASourceID: static_cast<PASource*>(it)->m_Flags.set(PASource::flSilent, TRUE);
			break;
		}
	}

	if (!deffered)
	{
		// effect
		ParticleEffect* pe = GetEffectPtr(effect_id);
		pe->p_count = 0;
	}
	pa->unlock();
}

// update&render
void CParticleManager::Update(int effect_id, int alist_id, float dt)
{
	ParticleEffect* pe = GetEffectPtr(effect_id);
	ParticleActions* pa = GetActionListPtr(alist_id);
	if (!pe || !pa)		return;

	pa->lock();
	// Step through all the actions in the action list.
	float kill_old_time = 1.0f;
	for (auto& it : *pa)
	{
		if (it != nullptr)
			it->Execute(pe, dt, kill_old_time);
	}

	pa->unlock();
}
void CParticleManager::Render(int effect_id)
{
}

void CParticleManager::Transform(int alist_id, const Fmatrix& full, const Fvector& vel)
{
	// Execute the specified action list.
	ParticleActions* pa = GetActionListPtr(alist_id);
	if (pa == NULL)		return; // ERROR
	pa->lock();

	Fmatrix mT;
	mT.translate(full.c);

	// Step through all the actions in the action list.
	for (auto& object : *pa)
	{
		if (nullptr == object)
			continue;

		BOOL r = object->m_Flags.is(ParticleAction::ALLOW_ROTATE);
		const Fmatrix& m = r ? full : mT;

		object->Transform(m);
		switch (object->type)
		{
		case PASourceID:
			static_cast<PASource*>(object)->parent_vel = pVector(vel.x, vel.y, vel.z) * static_cast<PASource*>(object)->parent_motion;
			break;
		}

	}
	pa->unlock();
}

// effect
void CParticleManager::RemoveParticle(int effect_id, u32 p_id)
{
	ParticleEffect* pe = GetEffectPtr(effect_id);
	pe->Remove(p_id);
}
void CParticleManager::SetMaxParticles(int effect_id, u32 max_particles)
{
	ParticleEffect* pe = GetEffectPtr(effect_id);
	pe->Resize(max_particles);
}
void CParticleManager::SetCallback(int effect_id, OnBirthParticleCB b, OnDeadParticleCB d, void* owner, u32 param)
{
	ParticleEffect* pe = GetEffectPtr(effect_id);
	pe->b_cb = b;
	pe->d_cb = d;
	pe->owner = owner;
	pe->param = param;
}
void CParticleManager::GetParticles(int effect_id, Particle*& particles, u32& cnt)
{
	ParticleEffect* pe = GetEffectPtr(effect_id);

	if (pe)
	{
		particles = pe->particles;
		cnt = pe->p_count;
	}

}
u32	CParticleManager::GetParticlesCount(int effect_id)
{
	ParticleEffect* pe = GetEffectPtr(effect_id);
	return 			pe->p_count;
}

// action
ParticleAction* CParticleManager::CreateAction(PActionEnum type)
{
	ParticleAction* pa = 0;
	switch (type) {
	case PAAvoidID:				pa = xr_new<PAAvoid>();				break;
	case PABounceID:    		pa = xr_new<PABounce>();			break;
	case PACopyVertexBID:    	pa = xr_new<PACopyVertexB>();		break;
	case PADampingID:    		pa = xr_new<PADamping>();			break;
	case PAExplosionID:    		pa = xr_new<PAExplosion>();			break;
	case PAFollowID:    		pa = xr_new<PAFollow>();			break;
	case PAGravitateID:    		pa = xr_new<PAGravitate>();			break;
	case PAGravityID:    		pa = xr_new<PAGravity>();			break;
	case PAJetID:    			pa = xr_new<PAJet>();				break;
	case PAKillOldID:    		pa = xr_new<PAKillOld>();			break;
	case PAMatchVelocityID:    	pa = xr_new<PAMatchVelocity>();		break;
	case PAMoveID:    			pa = xr_new<PAMove>();				break;
	case PAOrbitLineID:    		pa = xr_new<PAOrbitLine>();			break;
	case PAOrbitPointID:    	pa = xr_new<PAOrbitPoint>();		break;
	case PARandomAccelID:    	pa = xr_new<PARandomAccel>();		break;
	case PARandomDisplaceID:    pa = xr_new<PARandomDisplace>();	break;
	case PARandomVelocityID:    pa = xr_new<PARandomVelocity>();	break;
	case PARestoreID:    		pa = xr_new<PARestore>();			break;
	case PASinkID:    			pa = xr_new<PASink>();				break;
	case PASinkVelocityID:    	pa = xr_new<PASinkVelocity>();		break;
	case PASourceID:    		pa = xr_new<PASource>();			break;
	case PASpeedLimitID:    	pa = xr_new<PASpeedLimit>();		break;
	case PATargetColorID:    	pa = xr_new<PATargetColor>();		break;
	case PATargetSizeID:    	pa = xr_new<PATargetSize>();		break;
	case PATargetRotateID:    	pa = xr_new<PATargetRotate>();		break;
	case PATargetRotateDID:    	pa = xr_new<PATargetRotate>();		break;
	case PATargetVelocityID:    pa = xr_new<PATargetVelocity>(); 	break;
	case PATargetVelocityDID:   pa = xr_new<PATargetVelocity>();	break;
	case PAVortexID:    		pa = xr_new<PAVortex>();			break;
	case PATurbulenceID:		pa = xr_new<PATurbulence>();		break;
	case PAScatterID:  			pa = xr_new<PAScatter>();			break;
	default: NODEFAULT;
	}
	pa->type = type;
	return pa;
}
u32 CParticleManager::LoadActions(int alist_id, IReader& R)
{
	// Execute the specified action list.
	ParticleActions* pa = GetActionListPtr(alist_id);
	if (!pa)				return 0;
	pa->clear();
	if (R.length())
	{
		u32 cnt = R.r_u32();
		for (u32 k = 0; k < cnt; k++) {
			ParticleAction* act = CreateAction((PActionEnum)R.r_u32());
			act->Load(R);
			pa->append(act);
		}
	}
	return pa->size();
}
void CParticleManager::SaveActions(int alist_id, IWriter& W)
{
	// Execute the specified action list.
	ParticleActions* pa = GetActionListPtr(alist_id);
	pa->lock();
	W.w_u32(pa->size());
	for (auto& it : *pa)
		it->Save(W);
	pa->unlock();
}
