#include "stdafx.h"
#include "Physics.h"
#include "PHObject.h"
#include "PHWorld.h"
#include "PHMoveStorage.h"
#include "dRayMotions.h"
#include "PHCollideValidator.h"
#include "console_vars.h"
#ifdef DEBUG
#include "debug_output.h"
#endif
extern CPHWorld* ph_world;

CPHObject::CPHObject() 
{
	ISpatialOwner::spatial_create(g_SpatialSpacePhysic, this, STYPE_PHYSIC);

	m_flags.flags = 0;
 	m_island.Init();
	m_check_count = 0;
	CPHCollideValidator::InitObject(*this);
}

// #define MSG_PHYSIC_PROBLEM() do { if (ph_world->Processing()) Msg("~~~ [PHysicWorld] Processing!!!  [%s]", __FUNCTION__);} while (0)


void CPHObject::activate()
{
	// MSG_PHYSIC_PROBLEM();

//	PHYSIC_WARNING2(dSpacedGeom(), "trying to activate destroyed or not created object!");
	if (!dSpacedGeom())		return;

	if (m_flags.test(st_activated))return;
	if (m_flags.test(st_freezed)) { UnFreeze(); return; }
	if (m_flags.test(st_recently_deactivated))remove_from_recently_deactivated();

	ph_world->csWorldUpdate.lock();

	ph_world->AddObject(this);
	vis_update_activate();
	m_flags.set(st_activated, TRUE);

	ph_world->csWorldUpdate.unlock();
}

void CPHObject::EnableObject(CPHObject* obj)
{
	activate();
}

void CPHObject::deactivate()
{
	if (!m_flags.test(st_activated))return;
	VERIFY2(m_island.IsActive(), "can not do it during processing");


	ph_world->csWorldUpdate.lock();

	ph_world->RemoveObject(this);
	vis_update_deactivate();
	m_flags.set(st_activated, FALSE);

	ph_world->csWorldUpdate.unlock();
}

void CPHObject::put_in_recently_deactivated()
{
	VERIFY(!m_flags.test(st_activated) && !m_flags.test(st_freezed));
	if (m_flags.test(st_recently_deactivated))return;

	ph_world->csWorldUpdate.lock();

	m_check_count = u8(ph_console::ph_tri_clear_disable_count);
	m_flags.set(st_recently_deactivated, TRUE);
	ph_world->AddRecentlyDisabled(this);

	ph_world->csWorldUpdate.unlock();

}
void CPHObject::remove_from_recently_deactivated()
{
	if (!m_flags.test(st_recently_deactivated))
		return;

	ph_world->csWorldUpdate.lock();

	m_check_count = 0;
	m_flags.set(st_recently_deactivated, FALSE);
	ph_world->RemoveFromRecentlyDisabled(this);

	ph_world->csWorldUpdate.unlock();

}
void CPHObject::check_recently_deactivated()
{
	if (m_check_count == 0) {
		ClearRecentlyDeactivated();
		remove_from_recently_deactivated();
	}
	else m_check_count--;
}
void CPHObject::spatial_move()
{
	get_spatial_params();
	ISpatialOwner::spatial_move();
	m_flags.set(st_dirty, TRUE);
}

void CPHObject::Collide()
{
	if (m_flags.test(fl_ray_motions))
	{
		CPHMoveStorage* tracers = MoveStorage();
		CPHMoveStorage::iterator I = tracers->begin(), E = tracers->end();
		for (; E != I; I++)
		{
			const Fvector* from = 0, * to = 0;
			Fvector dir;
			I.Positions(from, to);
			if (from->x == -dInfinity) continue;
			dir.sub(*to, *from);
			float	magnitude = dir.magnitude();
			if (magnitude < EPS) continue;
			dir.mul(1.f / magnitude);
			g_SpatialSpacePhysic->q_ray(ph_world->r_spatial, 0, STYPE_PHYSIC, *from, dir, magnitude);//|ISpatial_DB::O_ONLYFIRST
			for (auto O : ph_world->r_spatial)
			{
				CPHObject* obj2 = static_cast<CPHObject*>(O->dcast_CPHObject());
				if (obj2 == this || !obj2->m_flags.test(st_dirty))		continue;
				dGeomID	motion_ray = ph_world->GetMotionRayGeom();
				dGeomRayMotionSetGeom(motion_ray, I.dGeom());
				dGeomRayMotionsSet(motion_ray, (const dReal*)from, (const dReal*)&dir, magnitude);
				NearCallback(this, obj2, motion_ray, obj2->dSpacedGeom());
			}
		}
	}

	CollideDynamics();
	if (CPHCollideValidator::DoCollideStatic(*this))
		CollideStatic(dSpacedGeom(), this);

	m_flags.set(st_dirty, FALSE);
}

extern u32 CurrentDW_Frame;
void	CPHObject::CollideDynamics()
{
	g_SpatialSpacePhysic->q_box(ph_world->r_spatial, 0, STYPE_PHYSIC, SpatialComponent->spatial.sphere.P, AABB);
	for (auto O : ph_world->r_spatial)
	{
		CPHObject* obj2 = static_cast<CPHObject*>(O->dcast_CPHObject());
		if (obj2 == this || !obj2->m_flags.test(st_dirty))	continue;
		if (CPHCollideValidator::DoCollide(*this, *obj2))
			NearCallback(this, obj2, dSpacedGeom(), obj2->dSpacedGeom());
	}
}


void	CPHObject::reinit_single()
{
	IslandReinit();
 
	for (auto O: ph_world->r_spatial)
	{
		CPHObject* obj = static_cast<CPHObject*>(O->dcast_CPHObject());
		obj->IslandReinit();
	}
	ph_world->r_spatial.clear();

	dJointGroupEmpty(ContactGroup);
	ContactFeedBacks.empty();
	ContactEffectors.empty();
}

void	CPHObject::step_prediction(float time)
{
	//general idea:
	//perform normal step by time as local as possible for this object then return world to 
	//the pervious state
}

bool	CPHObject::step_single(dReal	step)
{
 	CollideDynamics();
	bool ret = !m_island.IsObjGroun();
	if (ret)
	{
		IslandStep(step);
		reinit_single();
		spatial_move();
		CollideDynamics();
		ret = !m_island.IsObjGroun();
	}
	reinit_single();
	return	ret;
}

void		CPHObject::step(float time) //it is still not a true step for object because it collide the object only not subsequent collision is doing
{
	ph_world->r_spatial.clear();
	reinit_single();
	Collide();
	IslandStep(time);
	reinit_single();
}

bool		CPHObject::DoCollideObj()
{
	CollideDynamics();
	bool ret = m_island.IsObjGroun();
	reinit_single();
	return	ret;
}

void CPHObject::FreezeContent()
{
//	PHYSIC_WARNING(!m_flags.test(st_freezed));
	m_flags.set(st_freezed, TRUE);
	m_flags.set(st_activated, FALSE);
	vis_update_deactivate();
}
void CPHObject::UnFreezeContent()
{
//	PHYSIC_WARNING(m_flags.test(st_freezed));
	m_flags.set(st_freezed, FALSE);
	m_flags.set(st_activated, TRUE);
	vis_update_activate();
}

void CPHObject::spatial_register()
{
	get_spatial_params();
	ISpatialOwner::spatial_register();
	m_flags.set(st_dirty, TRUE);
}

void CPHObject::collision_disable()
{
	ISpatialOwner::spatial_unregister();
}
void CPHObject::collision_enable()
{
	ISpatialOwner::spatial_register();
}

void CPHObject::Freeze()
{
	if (!m_flags.test(st_activated))return;

	ph_world->csWorldUpdate.lock();
	//MSG_PHYSIC_PROBLEM();
	ph_world->RemoveObject(this);
	ph_world->AddFreezedObject(this);
	FreezeContent();

	ph_world->csWorldUpdate.unlock();
}

void CPHObject::UnFreeze()
{
	if (!m_flags.test(st_freezed)) return;
	UnFreezeContent();

	ph_world->csWorldUpdate.lock();

	// MSG_PHYSIC_PROBLEM();
	ph_world->RemoveFreezedObject(this);
	ph_world->AddObject(this);

	ph_world->csWorldUpdate.unlock();

}



CPHUpdateObject::CPHUpdateObject()
{
	b_activated = false;
}

void CPHUpdateObject::Activate()
{
	if (b_activated)return;

	ph_world->csWorldUpdate.lock();
	// MSG_PHYSIC_PROBLEM();
	ph_world->AddUpdateObject(this);
	b_activated = true;
	ph_world->csWorldUpdate.unlock();
}

void CPHUpdateObject::Deactivate()
{
	if (!b_activated)return;

	ph_world->csWorldUpdate.lock();
	// MSG_PHYSIC_PROBLEM();
	ph_world->RemoveUpdateObject(this);
	b_activated = false;
	ph_world->csWorldUpdate.unlock();
}
