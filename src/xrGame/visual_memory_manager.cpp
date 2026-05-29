////////////////////////////////////////////////////////////////////////////
//	Module 		: visual_memory_manager.cpp
//	Created 	: 02.10.2001
//  Modified 	: 19.11.2003
//	Author		: Dmitriy Iassenev
//	Description : Visual memory manager
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "visual_memory_manager.h"
#include "ai/stalker/ai_stalker.h"
#include "memory_space_impl.h"
#include "../Include/xrRender/Kinematics.h"
#include "ai_object_location.h"
#include "level_graph.h"
#include "stalker_movement_manager_smart_cover.h"
#include "../xrEngine/gamemtllib.h"
#include "agent_manager.h"
#include "agent_member_manager.h"
#include "ai_space.h"
#include "actor.h"
#include "../xrEngine/camerabase.h"
#include "gamepersistent.h"
#include "actor_memory.h"
#include "client_spawn_manager.h"
#include "memory_manager.h"
#include "ai/monsters/basemonster/base_monster.h"

#ifndef MASTER_GOLD
#	include "ai_debug.h"
#endif // MASTER_GOLD

#include "actor_mp_client.h"

void SetActorVisibility(u16 who, float value);

struct SRemoveOfflinePredicate 
{
	bool		operator()						(const CVisibleObject &object) const
	{
		VERIFY	(object.m_object);
		return	(!!object.m_object->getDestroy() || object.m_object->H_Parent());
	}
	
	bool		operator()						(const CNotYetVisibleObject &object) const
	{
		try
		{
			return	(!!object.m_object->getDestroy() || object.m_object->H_Parent());
		}
		catch(...)
		{
			Msg("Object FOR REMOVE NOT FIND [%s]", object.m_object ? "true" : "false");
			return true;
		}
	}
};

struct CVisibleObjectPredicate {
	u32			m_id;
				CVisibleObjectPredicate			(u32 id) : 
					m_id(id)
	{
	}

	bool		operator()						(const CObject *object) const
	{
		VERIFY	(object);
	
		try 
		{
			return	(object->ID() == m_id);
		}
		catch (...)
		{
			Msg("Object NOT FIND [%s]", object ? "true" : "false");
			return false;
		}
		
	}
};

struct CNotYetVisibleObjectPredicate{
	const CGameObject *m_game_object;

	IC				CNotYetVisibleObjectPredicate(const CGameObject *game_object)
	{
		m_game_object	= game_object;
	}

	IC		bool	operator()	(const CNotYetVisibleObject& object) const
	{
		try {
			return		(object.m_object->ID() == m_game_object->ID());
		}
		catch (...)
		{
			Msg("Object NOT YET VISIBLE FIND [%s]", object.m_object ? "true" : "false");
			return true;
		}
	}
};

CVisualMemoryManager::CVisualMemoryManager		(CCustomMonster *object)
{
	m_object			= object;
	m_stalker			= 0;
	m_client			= 0;
	initialize			();
}

CVisualMemoryManager::CVisualMemoryManager		(CAI_Stalker *stalker)
{
	m_object			= stalker;
	m_stalker			= stalker;
	m_client			= 0;
	initialize			();
}

CVisualMemoryManager::CVisualMemoryManager		(vision_client *client)
{
	m_object			= 0;
	m_stalker			= 0;
	m_client			= client;
	initialize			();
	
	m_objects			= xr_new<VISIBLES>();
}

void CVisualMemoryManager::initialize			()
{
	m_max_object_count	= 128;
	m_enabled			= true;
	m_objects			= 0;
}

CVisualMemoryManager::~CVisualMemoryManager		()
{
	clear_delayed_objects	();

	if (!m_client)
		return;

	xr_delete			(m_objects);
}

void CVisualMemoryManager::reinit					()
{
	if (!m_client)
		m_objects						= 0;
	else {
 
		if (m_objects) m_objects->clear				();
	}

	m_visible_objects.clear				();
 	m_not_yet_visible_objects.clear		();
 
	if (m_object)
		m_object->feel_vision_clear		();

	m_last_update_time					= u32(-1);
}

void CVisualMemoryManager::reload				(LPCSTR section)
{
//	m_max_object_count			= READ_IF_EXISTS(pSettings,r_s32,section,"DynamicObjectsCount",1);

	if (m_stalker) {
		m_free.Load		(pSettings->r_string(section,"vision_free_section"),true);
		m_danger.Load	(pSettings->r_string(section,"vision_danger_section"),true);
	}
	else if (m_object) {
		m_free.Load		(pSettings->r_string(section,"vision_free_section"),!!m_client);
		m_danger.Load	(pSettings->r_string(section,"vision_danger_section"),!!m_client);
	}
	else {
		m_free.Load		(section,!!m_client);
	}
}

IC	const CVisionParameters &CVisualMemoryManager::current_state() const
{
	if ( m_stalker ) {
		return			(m_stalker->movement().mental_state() == eMentalStateDanger) ? m_danger : m_free;
	}
	else if ( m_object ) { 
		return			m_object->is_base_monster_with_enemy() ? m_danger : m_free;
	}
	else {
		return			m_free;
	}
}

u32	CVisualMemoryManager::visible_object_time_last_seen	(const CObject *object) const
{
	if (m_objects)
	{
		VISIBLES::iterator	I = std::find(m_objects->begin(), m_objects->end(), object_id(object));
		if (I != m_objects->end())
			return (I->m_level_time);
 	}
	
	return u32(-1);
}

bool CVisualMemoryManager::visible_right_now	(const CGameObject *game_object) const
{
	if ( !m_objects )
	{
		// --> owner is dead
		return						false;
	}

	if ( should_ignore_object(game_object) )
	{
		return						false;
	}

	VISIBLES::const_iterator		I = std::find(objects().begin(),objects().end(), object_id(game_object));
	if ((objects().end() == I))
		return						(false);

	if (!(*I).visible(mask()))
		return						(false);

	if ((*I).m_level_time < m_last_update_time)
		return						(false);

	return							(true);
}

bool CVisualMemoryManager::visible_now	(const CGameObject *game_object) const
{
	if ( !m_objects )
 	{
		// --> owner is dead
 		return							false;
 	}

	if ( should_ignore_object(game_object) )
	{
		return							false;
	}

	VISIBLES::const_iterator		I = std::find(objects().begin(), objects().end(), object_id(game_object));
	return							((objects().end() != I) && (*I).visible(mask()));
}

void CVisualMemoryManager::enable		(const CObject *object, bool enable)
{
	VISIBLES::iterator	J = std::find(m_objects->begin(),m_objects->end(),object_id(object));
	if (J == m_objects->end())
		return;
	(*J).m_enabled					= enable;
}

float CVisualMemoryManager::object_visible_distance(const CGameObject *game_object, float &object_distance) const
{
	Fvector								eye_position = Fvector().set(0.f,0.f,0.f), eye_direction;
	Fmatrix								eye_matrix;
	float								object_range = flt_max, object_fov = flt_max;

	if (m_object) 
	{
		eye_matrix						= 
			smart_cast<IKinematics*>(
				m_object->Visual()
			)
			->LL_GetTransform		(
				u16(m_object->eye_bone)
			);

		Fvector							temp;
		eye_matrix.transform_tiny		(temp,eye_position);
		m_object->XFORM().transform_tiny(eye_position,temp);

		if (m_stalker) {
			eye_direction.setHP				(-m_stalker->movement().m_head.current.yaw, -m_stalker->movement().m_head.current.pitch);
		} else { // if its a monster
			const MonsterSpace::SBoneRotation &head_orient = m_object->head_orientation();
			eye_direction.setHP				(-head_orient.current.yaw, -head_orient.current.pitch);
		}
	} 
	else {
		Fvector							dummy;
		float							_0,_1;
		m_client->camera				(eye_position,eye_direction,dummy,object_fov,_0,_1,object_range);
	}

	Fvector								object_direction;
	game_object->Center					(object_direction);
	object_distance						= object_direction.distance_to(eye_position);
	object_direction.sub				(eye_position);
	object_direction.normalize_safe		();
	
	if (m_object)
		m_object->update_range_fov		(object_range,object_fov,m_object->eye_range,deg2rad(m_object->eye_fov));

	float								fov = object_fov*.5f;
	float								cos_alpha = eye_direction.dotproduct(object_direction);
	clamp								(cos_alpha,-.99999f,.99999f);
	float								alpha = acosf(cos_alpha);
	clamp								(alpha,0.f,fov);

	float								max_view_distance = object_range, min_view_distance = object_range;
	max_view_distance					*= current_state().m_max_view_distance;
	min_view_distance					*= current_state().m_min_view_distance;

	float								distance = (1.f - alpha/fov)*(max_view_distance - min_view_distance) + min_view_distance;

	return								(distance);
}

float CVisualMemoryManager::object_luminocity	(const CGameObject *game_object) const
{
	CGameObject* O = const_cast<CGameObject*>(game_object);
	if (!O ->cast_actor() || !IsGameTypeSingle())
		return	(1.f);

	float		luminocity = O->ROS()->get_luminocity();
	float		power = log(luminocity > .001f ? luminocity : .001f)*current_state().m_luminocity_factor;
	return		(exp(power));
}

float CVisualMemoryManager::get_object_velocity	(const CGameObject *game_object, const CNotYetVisibleObject &not_yet_visible_object) const
{
	if ((game_object->ps_Size() < 2) || (not_yet_visible_object.m_prev_time == game_object->ps_Element(game_object->ps_Size() - 2).dwTime))
		return							(0.f);

	CObject::SavedPosition	pos0 = game_object->ps_Element	(game_object->ps_Size() - 2);
	CObject::SavedPosition	pos1 = game_object->ps_Element	(game_object->ps_Size() - 1);

	return					(
		pos1.vPosition.distance_to(pos0.vPosition)/
		(
			float(pos1.dwTime)/1000.f - 
			float(pos0.dwTime)/1000.f
		)
	);
}

float CVisualMemoryManager::get_visible_value	(float distance, float object_distance, float time_delta, float object_velocity, float luminocity) const
{
	float								always_visible_distance = current_state().m_always_visible_distance;

	if (distance <= always_visible_distance + EPS_L)
		return							(current_state().m_visibility_threshold);

	return								(
		time_delta / 
		current_state().m_time_quant * 
		luminocity *
		(1.f + current_state().m_velocity_factor*object_velocity) *
		(distance - object_distance) /
		(distance - always_visible_distance)
	);
}

CNotYetVisibleObject *CVisualMemoryManager::not_yet_visible_object(const CGameObject *game_object)
{
	START_PROFILE("Memory Manager/visuals/not_yet_visible_object")
	xr_vector<CNotYetVisibleObject>::iterator	I = std::find_if(
		m_not_yet_visible_objects.begin(),
		m_not_yet_visible_objects.end(),
		CNotYetVisibleObjectPredicate(game_object)
		);
	if (I == m_not_yet_visible_objects.end())
		return							(0);
	return								(&*I);
	STOP_PROFILE
}

void CVisualMemoryManager::add_not_yet_visible_object	(const CNotYetVisibleObject &not_yet_visible_object)
{
	m_not_yet_visible_objects.push_back	(not_yet_visible_object);
}

u32	 CVisualMemoryManager::get_prev_time				(const CGameObject *game_object) const
{
	if (!game_object->ps_Size())
		return			(0);
	if (game_object->ps_Size() == 1)
		return			(game_object->ps_Element(0).dwTime);
	return				(game_object->ps_Element(game_object->ps_Size() - 2).dwTime);
}

bool CVisualMemoryManager::visible				(const CGameObject *game_object, float time_delta)
{
	VERIFY						(game_object);

	if ( should_ignore_object(game_object) )
 		return					false;
 
	if (game_object->getDestroy())
		return					(false);

	float						object_distance, distance = object_visible_distance(game_object,object_distance);

	CNotYetVisibleObject		*object = not_yet_visible_object(game_object);

	if (distance < object_distance) {
		if (object) {
			object->m_value		-= current_state().m_decrease_value;
			if (object->m_value < 0.f)
				object->m_value	= 0.f;
			else
				object->m_update_time	= Device.dwTimeGlobal;
			return				(object->m_value >= current_state().m_visibility_threshold);
		}
		return					(false);
	}

	if (!object) {
		CNotYetVisibleObject		new_object;
		new_object.m_object			= game_object;
		new_object.m_prev_time		= 0;
		new_object.m_value			= get_visible_value(distance,object_distance,time_delta,get_object_velocity(game_object,new_object),object_luminocity(game_object));
		clamp						(new_object.m_value,0.f,current_state().m_visibility_threshold + EPS_L);
		new_object.m_update_time	= Device.dwTimeGlobal;
		new_object.m_prev_time		= get_prev_time(game_object);
		add_not_yet_visible_object	(new_object);
		return						(new_object.m_value >= current_state().m_visibility_threshold);
	}

	object->m_update_time		= Device.dwTimeGlobal;
	object->m_value				+= get_visible_value(distance,object_distance,time_delta,get_object_velocity(game_object,*object),object_luminocity(game_object));
	clamp						(object->m_value,0.f,current_state().m_visibility_threshold + EPS_L);
	object->m_prev_time			= get_prev_time(game_object);

	return						(object->m_value >= current_state().m_visibility_threshold);
}

bool   CVisualMemoryManager::should_ignore_object (CObject const* object) const
{
	if ( object == nullptr ) return true;

	CObject* O = const_cast<CObject*>(object);
	if (O == nullptr) return true;

	CActorMP *	actormp = O->cast_actor_mp();
	CActor *	actorsp = O->cast_actor();
	
	if (!actormp && actorsp) return true;
 	if (actormp != nullptr && actormp->MpInvisibility()) return true;
 
	CBaseMonster* monster = O->cast_base_monster();
	if (monster)
	{
		if ( !monster->can_be_seen() )
		{
			return true;
		}
	}

	return false;
}

void CVisualMemoryManager::add_visible_object	(const CObject *object, float time_delta, bool fictitious)
{
	if ( !fictitious && should_ignore_object(object) ) return;
	if (!m_objects) return;

	xr_vector<CVisibleObject>::iterator	J;
	const CGameObject *game_object;
	const CGameObject *self;

	game_object					= const_cast<CObject*>(object)->cast_game_object();
	if (!game_object || (!fictitious && !visible(game_object,time_delta)))		return;

	self						= m_object;
	J							= std::find(m_objects->begin(),m_objects->end(),object_id(game_object));

	if (m_objects->end() == J)
	{
		CVisibleObject			visible_object;

		visible_object.fill		(game_object,self,mask(),mask());

		if (m_max_object_count <= m_objects->size()) {
			xr_vector<CVisibleObject>::iterator	I = std::min_element(m_objects->begin(),m_objects->end(),SLevelTimePredicate<CGameObject>());
			VERIFY				(m_objects->end() != I);
			*I					= visible_object;
		}
		else
			m_objects->push_back(visible_object);
	}
	else
	{
		if (!fictitious)
			(*J).fill			(game_object,self,(*J).m_squad_mask.get() | mask(),(*J).m_visible.get() | mask());
		else {
			(*J).m_visible.assign	((*J).m_visible.get() | mask());
			(*J).m_squad_mask.assign((*J).m_squad_mask.get() | mask());
			(*J).m_enabled			= true;
		}
	}
}

void CVisualMemoryManager::add_visible_object	(const CVisibleObject visible_object)
{
	if ( should_ignore_object(visible_object.m_object) )
	{
		return;
	}

	if (!m_objects) return;

 	xr_vector<CVisibleObject>::iterator			J = std::find(m_objects->begin(),m_objects->end(),object_id(visible_object.m_object));
	if (m_objects->end() != J)
		*J				= visible_object;
	else
		if (m_max_object_count <= m_objects->size()) {
			xr_vector<CVisibleObject>::iterator	I = std::min_element(m_objects->begin(),m_objects->end(),SLevelTimePredicate<CGameObject>());
			VERIFY								(m_objects->end() != I);
			*I									= visible_object;
		}
		else
			m_objects->push_back(visible_object);
}

bool CVisualMemoryManager::visible(u32 _level_vertex_id, float yaw, float eye_fov) const
{
	Fvector					direction;
	direction.sub			(ai().level_graph().vertex_position(_level_vertex_id),m_object->Position());
	direction.normalize_safe();
	float					y, p;
	direction.getHP			(y,p);
	if (angle_difference(yaw,y) <= eye_fov*PI/180.f/2.f)
		return(ai().level_graph().check_vertex_in_direction(m_object->ai_location().level_vertex_id(),m_object->Position(),_level_vertex_id));
	else
		return(false);
}

float CVisualMemoryManager::feel_vision_mtl_transp(CObject* O, u32 element)
{
	float vis				= 1.f;
	if (O){
		IKinematics* V		= smart_cast<IKinematics*>(O->Visual());
		if (0!=V){
			CBoneData& B	= V->LL_GetData((u16)element);
			vis				= GMLib.GetMaterialByIdx(B.game_mtl_idx)->fVisTransparencyFactor;
		}
	}else{
		CDB::TRI* T			= Level().ObjectSpace.GetStaticTris()+element;
		vis					= GMLib.GetMaterialByIdx(T->material)->fVisTransparencyFactor;
	}
	return vis;
}

struct CVisibleObjectPredicateEx 
{
	const CObject *m_object;

	CVisibleObjectPredicateEx	(const CObject *object) : m_object		(object)
	{
	}

	bool		operator()			(const MemorySpace::CVisibleObject &visible_object) const
	{
		if (!m_object)
			return			(!visible_object.m_object);
		if (!visible_object.m_object)
			return			(false);
		return				(m_object->ID() == visible_object.m_object->ID());
	}

	bool		operator()			(const MemorySpace::CNotYetVisibleObject &not_yet_visible_object) const
	{
		if (!m_object)
			return			(!not_yet_visible_object.m_object);
		if (!not_yet_visible_object.m_object)
			return			(false);
		return				(m_object->ID() == not_yet_visible_object.m_object->ID());
	}
};

void CVisualMemoryManager::remove_links_new	()
{
	if (m_objects)
	{
		m_objects->erase(
			std::remove_if(m_objects->begin(), m_objects->end(), [this](CVisibleObject& visible_object)
			{
 				if (!visible_object.m_object)
					return			(true);
 
				CGameObject* Object = const_cast<CGameObject*>(visible_object.m_object);
				if (!Object)
					return true;

 				return				(Object->destroy_relcase);
			}), 
		m_objects->end());
  	}

   	m_not_yet_visible_objects.erase(
		std::remove_if(m_not_yet_visible_objects.begin(), m_not_yet_visible_objects.end(), [this](CNotYetVisibleObject& notVis)
		{
				if (!notVis.m_object)
					return			(true);

				CGameObject* Object = const_cast<CGameObject*>(notVis.m_object);
				if (!Object)
 					return true;
				return (Object->destroy_relcase);
		}), 
	m_not_yet_visible_objects.end());
}

CVisibleObject *CVisualMemoryManager::visible_object	(const CGameObject *game_object)
{
	VISIBLES::iterator			I = std::find_if(m_objects->begin(),m_objects->end(),CVisibleObjectPredicateEx(game_object));
	if (I == m_objects->end())
		return					(0);
	return						(&*I);
}

IC	squad_mask_type CVisualMemoryManager::mask			() const
{
	if (!m_stalker)
		return					(squad_mask_type(-1));

	return						(m_stalker->agent_manager().member().mask(m_stalker));
}

void CVisualMemoryManager::update				(float time_delta)
{
	OPTICK_EVENT("CVisualMemory :: Update");
	clear_delayed_objects				();

	if (!enabled())		return;
	if (!m_objects)		return;

	m_last_update_time					= Device.dwTimeGlobal;

	squad_mask_type						mask = this->mask();
	m_visible_objects.clear				();

 	if (m_object)
		m_object->feel_vision_get		(m_visible_objects);
	else
 		m_client->feel_vision_get		(m_visible_objects);
 
	for (auto& O : *m_objects)
	if (O.m_level_time + current_state().m_still_visible_time < Device.dwTimeGlobal)
		O.visible			(mask,false);

  	for (auto& O : m_visible_objects)
		add_visible_object			(O, time_delta);

	for (auto& O : m_not_yet_visible_objects)
		if (O.m_update_time < Device.dwTimeGlobal)
			O.m_value			= 0.f;

 	// verifying if object is online
	{
		m_objects->erase				(
			std::remove_if(
				m_objects->begin(),
				m_objects->end(),
				SRemoveOfflinePredicate()
			),
			m_objects->end()
		);
	}

	// verifying if object is online
	{
		m_not_yet_visible_objects.erase	(
			std::remove_if(
				m_not_yet_visible_objects.begin(),
				m_not_yet_visible_objects.end(),
				SRemoveOfflinePredicate()
			),
			m_not_yet_visible_objects.end()
		);
	}
  
	if (m_object && g_actor && m_object->is_relation_enemy(Actor())) {
		xr_vector<CNotYetVisibleObject>::iterator	I = std::find_if(
			m_not_yet_visible_objects.begin(),
			m_not_yet_visible_objects.end(),
			CNotYetVisibleObjectPredicate(Actor())
		);
		if (I != m_not_yet_visible_objects.end()) {
			SetActorVisibility				(
				m_object->ID(),
				clampr(
					(*I).m_value/visibility_threshold(),
					0.f,
					1.f
				)
			);
		}
		else
			SetActorVisibility				(m_object->ID(),0.f);
	}
}

// ***** Saving *****

static inline bool is_object_valuable_to_save ( CCustomMonster const* const self, MemorySpace::CVisibleObject const& object )
{
 	CGameObject* GObject = const_cast<CGameObject*>(object.m_object);

	CEntityAlive const* const entity_alive = GObject->cast_entity_alive();
	if ( !entity_alive )			return					false;
 	if ( !entity_alive->g_Alive() ) return					true;

	return						self->is_relation_enemy(entity_alive);
}

void CVisualMemoryManager::save	(NET_Packet &packet) const
{
	if (m_client)		return;
 	if (!m_object->g_Alive())		return;

 	u32 count					= 0;
 	for (const auto& O : objects())
	{
		if ( is_object_valuable_to_save( m_object, O) )
			++count;
	}

	packet.w_u8					((u8)count);
	if ( !count )		return;

	for ( auto& O : objects())
	{
		if ( !is_object_valuable_to_save( m_object, O) )			continue;

		VERIFY					(O.m_object);
		packet.w_u16			(O.m_object->ID());
		// object params		 
		packet.w_u32			(O.m_object_params.m_level_vertex_id);
		packet.w_vec3			(O.m_object_params.m_position);

		// self params			 
		packet.w_u32			(O.m_self_params.m_level_vertex_id);
		packet.w_vec3			(O.m_self_params.m_position);

		packet.w_u32			((Device.dwTimeGlobal >= O.m_level_time) ? (Device.dwTimeGlobal - O.m_level_time) : 0);
		packet.w_u32			((Device.dwTimeGlobal >= O.m_level_time) ? (Device.dwTimeGlobal - O.m_last_level_time) : 0);
		packet.w_u64			(O.m_visible.flags);
	}
}

void CVisualMemoryManager::load	(IReader &packet)
{
	if (m_client)		return;
	if (!m_object->g_Alive())		return;

	typedef CClientSpawnManager::CALLBACK_TYPE	CALLBACK_TYPE;
	CALLBACK_TYPE					callback;
	callback.bind					(&m_object->memory(),&CMemoryManager::on_requested_spawn);

	int								count = packet.r_u8();
	for (int i=0; i<count; ++i) {
		CDelayedVisibleObject		delayed_object;
		delayed_object.m_object_id	= packet.r_u16();

		CVisibleObject				&object = delayed_object.m_visible_object;
		auto CO						= Level().Objects.net_Find(delayed_object.m_object_id);

		object.m_object				= CO?CO->cast_game_object() : nullptr;
		// object params
		object.m_object_params.m_level_vertex_id	= packet.r_u32();
		packet.r_fvector3			(object.m_object_params.m_position);

		// self params
		object.m_self_params.m_level_vertex_id	= packet.r_u32();
		packet.r_fvector3			(object.m_self_params.m_position);

		VERIFY						(Device.dwTimeGlobal >= object.m_level_time);
		object.m_level_time			= packet.r_u32();
		object.m_level_time			+= Device.dwTimeGlobal;

		object.m_last_level_time	= packet.r_u32();
		object.m_last_level_time	+= Device.dwTimeGlobal;

		object.m_visible.assign		(packet.r_u64());

		if (object.m_object) {
			add_visible_object		(object);
			continue;
		}
 		m_delayed_objects.push_back	(delayed_object);

		const CClientSpawnManager::CSpawnCallback	*spawn_callback = Level().client_spawn_manager().callback(delayed_object.m_object_id,m_object->ID());
		if (!spawn_callback || !spawn_callback->m_object_callback)
		if(!g_dedicated_server)
			Level().client_spawn_manager().add	(delayed_object.m_object_id,m_object->ID(),callback);
	}
}

void CVisualMemoryManager::clear_delayed_objects()
{
	if (m_client)		return;
	if (m_delayed_objects.empty())		return;

	CClientSpawnManager						&manager = Level().client_spawn_manager();

	for (const auto& O : m_delayed_objects)
		manager.remove						(O.m_object_id,m_object->ID());

	m_delayed_objects.clear					();
}

void CVisualMemoryManager::on_requested_spawn	(CObject *object)
{
	int ITERATOR = 0;
 	for (auto& O : m_delayed_objects)
	{
 		if (O.m_object_id != object->ID()) 
		{
			ITERATOR++;
			continue;
		}
		if (m_object->g_Alive()) 
		{
			O.m_visible_object.m_object	= object->cast_game_object();
			VERIFY						(O.m_visible_object.m_object);
			add_visible_object			(O.m_visible_object);
		}

		m_delayed_objects.erase			(m_delayed_objects.begin() + ITERATOR);
		return;
	}
}
