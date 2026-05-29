#include "stdafx.h"

#include "PHWorld.h"
#include "tri-colliderknoopc/dTriList.h"
#include "PhysicsCommon.h"
#include "ExtendedGeom.h"
#include "draymotions.h"
#include "PHCollideValidator.h"
#include "../xrEngine/gamemtllib.h"
#include "params.h"

#include "../xrserverentities/PHSynchronize.h"
#include "../xrserverentities/phnetstate.h"

#include "geometrybits.h"
#include "console_vars.h"
#include "../xrengine/device.h"
#include "../xrengine/defines.h"
#include "../xrcdb/xr_area.h"
#include "../xrcore/fs_internal.h"

CPHWorld* ph_world = 0;

IPHWorld* __stdcall physics_world()
{
	return ph_world;
}

void	__stdcall create_physics_world( CObjectSpace* os, CObjectList* lo, CRenderDeviceBase* dv) //IPHWorldUpdateCallbck &commander, 
{
	ph_world = xr_new<CPHWorld>(); //&commander
	ph_world->Create(os, lo, dv);
}

void	__stdcall	destroy_physics_world()
{
	ph_world->Destroy();
	xr_delete(ph_world);
}

CObjectSpace* __stdcall create_object_space()
{
	CFileReader* fr  = xr_new<CFileReader>("ActorEditorLevel.cform");
	CObjectSpace* os = xr_new<CObjectSpace>();
	g_SpatialSpace   = xr_new<ISpatial_DB>();
	g_SpatialSpacePhysic = xr_new<ISpatial_DB>();
	os->Load(fr, nullptr, false);
	return os;
}

CObjectSpace* __stdcall	mesh_create_object_space(Fvector* verts, CDB::TRI* tris, const hdrCFORM& H, CDB::build_callback build_callback)
{
	CObjectSpace* os = xr_new<CObjectSpace>();
	g_SpatialSpace = xr_new<ISpatial_DB>();
	g_SpatialSpacePhysic = xr_new<ISpatial_DB>();
	os->Create(verts, tris, H, build_callback, false);
	return os;
}

void			__stdcall	set_mtl_lib(CGameMtlLibrary* l)
{
	PGMLib = l;
}

void __stdcall destroy_object_space(CObjectSpace*& os)
{
	xr_delete(os);
}

void CPHMesh::Create(dSpaceID space, dWorldID world) {
	Geom = dCreateTriList(space, 0, 0);
	CPHGeometryBits::init_geom(*this);
}

void CPHMesh::Destroy() {

	dGeomDestroy(Geom);
	dTriListClass = -1;

}

static struct sempty_update_callback : public IPHWorldUpdateCallbck
{
	void		update_step() {};
	void		phys_shell_relcase() {};
}
empty_update_callback;

CPHWorld::CPHWorld() : m_update_callback(&empty_update_callback),
m_default_contact_shotmark(0), m_default_character_contact_shotmark(0),
physics_step_time_callback(0), m_object_space(0),
m_level_objects(0), m_device(0)
{

	disable_count = 0;
	m_frame_time = 0.f;
	m_previous_frame_time = 0.f;
	b_frame_mark = false;
	m_steps_num = 0;
	m_steps_short_num = 0;
	m_frame_sum = 0.f;
	m_delay = 0;
	m_previous_delay = 0;
	m_reduce_delay = 0;
	m_update_delay_count = 0;
	b_world_freezed = false;
	b_processing = false;
	m_gravity = default_world_gravity;
	b_exist = false;
}

void CPHWorld::SetStep(float s)
{
	fixed_step = s;
	world_cfm = CFM(SPRING_S(base_cfm, base_erp, base_fixed_step), DAMPING(base_cfm, base_erp));
	world_erp = ERP(SPRING_S(base_cfm, base_erp, base_fixed_step), DAMPING(base_cfm, base_erp));
	world_spring = 1.0f * SPRING(world_cfm, world_erp);
	world_damping = 1.0f * DAMPING(world_cfm, world_erp);
	if (ph_world && ph_world->Exist())
	{
		float	frame_time = Device().fTimeDelta;
		u32		it_number = iFloor(frame_time / fixed_step);
		frame_time -= it_number * fixed_step;
		ph_world->m_previous_frame_time = frame_time;
		ph_world->m_frame_time = frame_time;
	}
}

void CPHWorld::Create( CObjectSpace* os, CObjectList* lo, CRenderDeviceBase* dv)
{
	LoadParams();
	
	dWorldID phWorld = 0;
	m_object_space = os;
	m_level_objects = lo;
	m_device = dv;

	dWorldSetAutoEnableDepthSF1(phWorld, 100000000);

	ContactGroup = dJointGroupCreate(0);
	dWorldSetGravity(phWorld, 0, -Gravity(), 0);//-2.f*9.81f
	Mesh.Create(0, phWorld);

	dWorldSetERP(phWorld, ERP(world_spring, world_damping));
	dWorldSetCFM(phWorld, CFM(world_spring, world_damping));

	disable_count = 0;
	m_motion_ray = dCreateRayMotions(0);
	phBoundaries.set(inl_ph_world().ObjectSpace().GetBoundingVolume());
	phBoundaries.y1 -= 30.f;
	CPHCollideValidator::Init();
	b_exist = true;

	StepNumIterations(phIterations);
	SetStep(ph_console::ph_step_time);
}

/////////////////////////////////////////////////////////////////////////////

void CPHWorld::Destroy()
{
	r_spatial.clear();
	Mesh.Destroy();
	dGeomDestroy(m_motion_ray);
	dJointGroupEmpty(ContactGroup);
	dJointGroupDestroy(ContactGroup);
	ContactFeedBacks.clear();
	ContactEffectors.clear();
	dCloseODE();
	dCylinderClassUser = -1;
	dRayMotionsClassUser = -1;
	b_exist = false;
}
void CPHWorld::SetGravity(float g)
{
	m_gravity = g;
	dWorldID phWorld = 0;
	dWorldSetGravity(phWorld, 0, -m_gravity, 0);//-2.f*9.81f
}

#include "optick/optick.h"
void CPHWorld::OnFrame()
{
 	Device().StatPhysics()->Physics.Begin();
	FrameStep(Device().fTimeDelta);
	Device().StatPhysics()->Physics.End();
}
static u32 start_time = 0;

void CPHWorld::Step()
{
	OPTICK_EVENT("PHYSIC STEP");
	VERIFY(b_processing || IsFreezed());

	csWorldUpdate.lock();

	PH_OBJECT_I			i_object;
	PH_UPDATE_OBJECT_I	i_update_object;

#define MSG_EXIT do { Msg("[PHYSIC] FRAME[%u] Break Cycle at line: %u", Device().dwFrame, __LINE__); } while(0);

	if (disable_count == 0)
	{
		disable_count = worldDisablingParams.objects_params.L2frames;
		for (i_object = m_recently_disabled_objects.begin(); m_recently_disabled_objects.end() != i_object;)
		{
			CPHObject* O = (*i_object); 			++i_object;
			if (!O) { MSG_EXIT; break; }
			O->check_recently_deactivated();
		}
	}

	if (!IsFreezed())
		--disable_count;


	++m_steps_num;
	++m_steps_short_num;

	// Collide 
	Device().StatPhysics()->ph_collision.Begin();
	for (auto O : m_objects)
		if (O != nullptr)
			O->Collide();
	Device().StatPhysics()->ph_collision.End();

	// PhTune
	for (auto O : m_objects)
		if (O != nullptr)
			O->PhTune(fixed_step);
	for (auto O : m_update_objects)
		if (O != nullptr)
			O->PhTune(fixed_step);

	// PHS CORE (MAIN WORLD UPDATE) (QUICK_STEP, STEP) etc
	Device().StatPhysics()->ph_core.Begin();
	//////////////////////////////////////////////////////////////////////
	VERIFY(m_update_callback);
	m_update_callback->update_step();

	//	m_commander						->update();
	//////////////////////////////////////////////////////////////////////
	for (auto O : m_objects)
		if (O != nullptr)
			O->IslandStep(fixed_step);
	Device().StatPhysics()->ph_core.End();


	// Update States Physic

	// for (auto O : m_objects) (не работает будет вылет)
	for (i_object = m_objects.begin(); m_objects.end() != i_object;)
	{
		CPHObject* O = (*i_object);		++i_object;
		O->IslandReinit();
		O->PhDataUpdate(fixed_step);
		O->spatial_move();
	}

	// se7kills : в update методе идет вставки !
	auto safe_update = m_update_objects;
	for (auto O : safe_update)
	if (O != nullptr)
		O->PhDataUpdate(fixed_step);

	if (!ContactGroup)
		return;

	dJointGroupEmpty(ContactGroup);//this is to be called after PhDataUpdate!!!-the order is critical!!!
	ContactFeedBacks.empty();
	ContactEffectors.empty();

	if (physics_step_time_callback)
	{
		physics_step_time_callback(start_time, start_time + u32(fixed_step * 1000));
		start_time += u32(fixed_step * 1000);
	};

	csWorldUpdate.unlock();

}

void CPHWorld::StepTouch()
{
	csWorldUpdate.lock();
	for (auto O : m_objects)
		if (O != nullptr)
			O->Collide();

	for (auto O : m_objects)
		if (O != nullptr)
			O->Island().Enable();

	for (auto O : m_objects)
	{
		if (O != nullptr)
		{
			O->IslandReinit();
			O->spatial_move();
		}
	}
	dJointGroupEmpty(ContactGroup);
	ContactFeedBacks.empty();
	ContactEffectors.empty();
	csWorldUpdate.unlock();
}


#pragma optimize("", on)

u32 CPHWorld::CalcNumSteps(u32 dTime)
{
	if (dTime < m_frame_time * 1000) return 0;
	u32 res = iCeil((float(dTime) - m_frame_time * 1000) / (fixed_step * 1000));
	return res;
};

void CPHWorld::FrameStep(dReal step)
{
	if (IsFreezed())	return;

	VERIFY(_valid(step));
	step *= phTimefactor;

	// compute contact joints and forces
	u32 it_number;
	float frame_time = m_frame_time;
	frame_time += step;
	m_frame_sum += step;
	if (!(frame_time < fixed_step))
	{
		it_number = iFloor(frame_time / fixed_step);
		frame_time -= it_number * fixed_step;
		m_previous_frame_time = m_frame_time;
		m_frame_time = frame_time;
		b_frame_mark = !b_frame_mark;
	}
	else
	{
		m_frame_time = frame_time;
		return;
	}

	b_processing = true;

	start_time = Device().dwTimeGlobal;
	
	for (UINT i = 0; i < it_number; ++i)
	{
		Step();
	}

	b_processing = false;
}

template <typename T>
void move_vec(xr_vector<T>& dst, xr_vector<T>& src)
{
	if (!src.empty())
	{
		dst.insert(dst.end(),
			std::make_move_iterator(src.begin()),
			std::make_move_iterator(src.end()));
		src.clear();
	}
}

template <typename T>
void move_list(xr_list<T>& dst, xr_list<T>& src)
{
	dst.splice(dst.end(), src);
}


void CPHWorld::Freeze()
{
	csWorldUpdate.lock();
//	PHYSIC_WARNING2(!b_world_freezed, "already freezed!!!");
	for (auto& O : m_objects)
		O->FreezeContent();

	// Move Back 
	move_list(m_freezed_objects, m_objects);
	move_list(m_freezed_update_objects, m_update_objects);
	b_world_freezed = true;
	csWorldUpdate.unlock();
}

void CPHWorld::UnFreeze()
{
	csWorldUpdate.lock();

	//	PHYSIC_WARNING2(b_world_freezed, "is not freezed!!!");
	for (auto& O : m_freezed_objects)
		O->UnFreezeContent();

	// Move back
	move_list(m_objects, m_freezed_objects);
	move_list(m_update_objects, m_freezed_update_objects);
	b_world_freezed = false;
	csWorldUpdate.unlock();
}

bool CPHWorld::IsFreezed()
{
	return b_world_freezed;
}

void CPHWorld::CutVelocity(float l_limit, float a_limit)
{
	PH_OBJECT_I			i_object;
	for (i_object = m_objects.begin(); m_objects.end() != i_object;)
	{
		CPHObject* obj = (*i_object);
		obj->CutVelocity(l_limit, a_limit);
		++i_object;
	}
}

void CPHWorld::NetRelcase()
{
	VERIFY(m_update_callback);
	m_update_callback->phys_shell_relcase();
	
	PH_UPDATE_OBJECT_I	i_update_object;
	for (i_update_object = m_update_objects.begin(); m_update_objects.end() != i_update_object;)
	{
		CPHUpdateObject* obj = (*i_update_object);
		++i_update_object;

		obj->NetRelcase();
	}
}

u16 CPHWorld::ObjectsNumber()
{
	return m_objects.size();
}

u16 CPHWorld::UpdateObjectsNumber()
{
	return m_update_objects.size();
}

void CPHWorld::GetState(V_PH_WORLD_STATE& state)
{
	state.clear();
	PH_OBJECT_I			i_object;
	for (i_object = m_objects.begin(); m_objects.end() != i_object;)
	{
		CPHObject* obj = (*i_object);
		const u16 els = obj->get_elements_number();
		for (u16 i = 0; els > i; ++i)
		{
			std::pair<CPHSynchronize*, SPHNetState> s;
			s.first = obj->get_element_sync(i);
			s.first->get_State(s.second);
			state.push_back(s);
		}
		++i_object;
	}
}

void CPHWorld::StepNumIterations(int num_it)
{
	dWorldSetQuickStepNumIterations(NULL, num_it);
}

// Add To Pool Objects

void CPHWorld::AddObject(CPHObject* object)
{
	m_objects.push_back(object);
};

void CPHWorld::AddRecentlyDisabled(CPHObject* object)
{
	m_recently_disabled_objects.push_back(object);
}
void CPHWorld::RemoveFromRecentlyDisabled(CPHObject* object)
{
	auto it = std::find(m_recently_disabled_objects.begin(), m_recently_disabled_objects.end(), object);
	if (m_recently_disabled_objects.end() != it)
		m_recently_disabled_objects.erase(it);
}

void CPHWorld::AddUpdateObject(CPHUpdateObject* object)
{
	m_update_objects.push_back(object);
}

void CPHWorld::RemoveUpdateObject(CPHUpdateObject* object)
{
	auto it = std::find(m_update_objects.begin(), m_update_objects.end(), object);
	if (m_update_objects.end() != it)
		m_update_objects.erase(it);
}

void CPHWorld::RemoveObject(CPHObject* object)
{
	auto it = std::find(m_objects.begin(), m_objects.end(), object);
	if (m_objects.end() != it)
		m_objects.erase(it);
};

void CPHWorld::AddFreezedObject(CPHObject* obj)
{
	m_freezed_objects.push_back(obj);
}

void CPHWorld::RemoveFreezedObject(CPHObject* object)
{
	auto it = std::find(m_freezed_objects.begin(), m_freezed_objects.end(), object);
	if (m_freezed_objects.end() != it)
		m_freezed_objects.erase(it);
}