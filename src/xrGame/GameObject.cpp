#include "stdafx.h"

#pragma warning(disable:4995)

#include "GameObject.h"
#include "../Include/xrRender/RenderVisual.h"
#include "../xrphysics/PhysicsShell.h"
#include "ai_space.h"
#include "CustomMonster.h" 
#include "physicobject.h"
#include "HangingLamp.h"
#include "../xrphysics/PhysicsShell.h"
#include "game_sv_single.h"
#include "level_graph.h"
#include "ph_shell_interface.h"
#include "script_game_object.h"
#include "xrserver_objects_alife.h"
#include "xrServer_Objects_ALife_Items.h"
#include "game_cl_base.h"
#include "object_factory.h"
#include "../Include/xrRender/Kinematics.h"
#include "ai_object_location_impl.h"
#include "game_graph.h"
#include "ai_debug.h"
#include "../xrEngine/igame_level.h"
#include "level.h"
#include "script_callback_ex.h"
#include "../xrphysics/MathUtils.h"

#include "game_cl_mp.h"
#include "game_level_cross_table.h"
#include "ai_obstacle.h"
#include "magic_box3.h"
#include "animation_movement_controller.h"
#include "../xrengine/xr_collide_form.h"

// For Shaduler
#include "InventoryBox.h"

#include "actor_mp_client.h"
#include "Spectator.h"

#include "CustomZone.h"
#include "helicopter.h"
#include "Actor.h"

#include "smart_zone.h"
#include "Weapon.h"
#include "PHDestroyable.h"
#include "eatable_item.h"
#include "PhysicObject.h"


#include <malloc.h>

extern MagicBox3 MagicMinBox (int iQuantity, const Fvector* akPoint);
 
CGameObject::CGameObject		()
{
	m_ai_obstacle				= 0;

	init						();
	//-----------------------------------------
	m_bCrPr_Activated			= false;
	m_dwCrPr_ActivationStep		= 0;
	m_spawn_time				= 0;
	m_ai_location				= xr_new<CAI_ObjectLocation>();
	m_server_flags.one			();

	m_callbacks					= xr_new<CALLBACK_MAP>();
	m_anim_mov_ctrl				= 0;
}

CGameObject::~CGameObject		()
{
	VERIFY						( !animation_movement( ) );
	VERIFY						(!m_ini_file);
	VERIFY						(!m_lua_game_object);
	VERIFY						(!m_spawned);
	xr_delete					(m_ai_location);
	xr_delete					(m_callbacks);
	xr_delete					(m_ai_obstacle);
}

void CGameObject::init			()
{
	m_lua_game_object			= 0;
	m_script_clsid				= -1;
	m_ini_file					= 0;
	m_spawned					= false;
}

void CGameObject::Load(LPCSTR section)
{
	inherited::Load			(section);
	SpatialComponent->spatial.type	&= ~STYPE_REACTTOSOUND;
}

void CGameObject::reinit	()
{
	m_visual_callback.clear	();
    ai_location().reinit	();

	// clear callbacks	
	for (CALLBACK_MAP_IT it = m_callbacks->begin(); it != m_callbacks->end(); ++it) it->second.clear();
}

void CGameObject::reload	(LPCSTR section)
{
	m_script_clsid				= object_factory().script_clsid(CLS_ID);
}

void CGameObject::net_Destroy	()
{
#ifdef DEBUG
	if (psAI_Flags.test(aiDestroy))
		Msg					("Destroying client object [%d][%s][%x]",ID(),*cName(),this);
#endif

	VERIFY					(m_spawned);
	if( m_anim_mov_ctrl )
					destroy_anim_mov_ctrl	();

	xr_delete				(m_ini_file);

	m_script_clsid			= -1;
	if (Visual() && smart_cast<IKinematics*>(Visual()))
		smart_cast<IKinematics*>(Visual())->Callback	(0,0);

	inherited::net_Destroy						();
	setReady									(FALSE);
	g_pGameLevel->Objects.net_Unregister		(this);
	
	if (this == Level().CurrentEntity())
	{
		Level().SetControlEntity				(0);
		Level().SetEntity						(0);	// do not switch !!!
	}

	Level().RemoveObject_From_4CrPr(this);

//.	Parent									= 0;

	CScriptBinder::net_Destroy				();

	xr_delete								(m_lua_game_object);
	m_spawned								= false;
}

void CGameObject::OnEvent		(NET_Packet& P, u16 type)
{
	switch (type)
	{
	case GE_HIT:
	case GE_HIT_STATISTIC:
		{
			SHit	HDS;
			HDS.PACKET_TYPE = type;
			HDS.Read_Packet_Cont(P);
			CObject*	Hitter = Level().Objects.net_Find(HDS.whoID);
			CObject*	Weapon = Level().Objects.net_Find(HDS.weaponID);
			HDS.who		= Hitter;
			if (!HDS.who)
			{
				Msg("! ERROR: hitter object [%d] is NULL on client.", HDS.whoID);
			}
			//-------------------------------------------------------
 			SetHitInfo(Hitter, Weapon, HDS.bone(), HDS.p_in_bone_space, HDS.dir);
			Hit				(&HDS);
			//---------------------------------------------------------------------------
		}
		break;
	case GE_DESTROY:
		{
			if ( H_Parent() )
			{
				Msg( "! ERROR (GameObject): GE_DESTROY arrived to object[%d][%s], that has parent[%d][%s], frame[%d]",
					ID(), cNameSect().c_str(),
					H_Parent()->ID(), H_Parent()->cName().c_str(), Device.dwFrame );
				
				// This object will be destroy on call function <H_Parent::Destroy>
				// or it will be call <H_Parent::Reject>  ==>  H_Parent = NULL
				// !!! ___ it is necessary to be check!
				break;
			}
#ifdef MP_LOGGING
			Msg("--- Object: GE_DESTROY of [%d][%s]", ID(), cNameSect().c_str());
#endif // MP_LOGGING

			setDestroy		(TRUE);
		}
		break;
	}
}

void VisualCallback(IKinematics *tpKinematics);

// u32 RealID = 0;

BOOL CGameObject::net_Spawn		(CSE_Abstract*	DC)
{
	// Msg("Loading[%u] GameObject: %u | %s", RealID, DC->ID, DC->name_replace());
	// RealID++;

	m_spawned						= true;
	m_spawn_time					= Device.dwFrame;
	m_ai_obstacle					= xr_new<ai_obstacle>(this);

	CSE_Abstract					*E = (CSE_Abstract*)DC;
	const CSE_Visual				*visual	= smart_cast<const CSE_Visual*>(E);
	
	if (visual) {
		cNameVisual_set				(visual_name(E));
		if (visual->flags.test(CSE_Visual::flObstacle)) {
 			SpatialComponent->spatial.type		|=	STYPE_OBSTACLE;
		}
	}

	// Naming
	cName_set						(E->s_name);
	cNameSect_set					(E->s_name);
	if (E->name_replace()[0])
		cName_set					(E->name_replace());
 
 	CObject* ONew = Level().Objects.net_Find(E->ID);
	if (ONew) 
		Msg("Strange Detected (%s) (%u) already in Objects !!!", *ONew->cName(), ONew->ID());
 	// R_ASSERT(Level().Objects.net_Find(E->ID) == NULL);
 	setID							(E->ID);
 
	// XForm
	XFORM().setXYZ					(E->o_Angle);
	Position().set					(E->o_Position);

	CSE_ALifeObject					*O = smart_cast<CSE_ALifeObject*>(E);
	if (O && xr_strlen(O->m_ini_string)) {
#pragma warning(push)
#pragma warning(disable:4238)
		m_ini_file					= xr_new<CInifile>(
			&IReader				(
				(void*)(*(O->m_ini_string)),
				O->m_ini_string.size()
			),
			FS.get_path("$game_config$")->m_Path
		);
#pragma warning(pop)
	}

	m_story_id						= ALife::_STORY_ID(-1);
	if (O)
		m_story_id					= O->m_story_id;

	// Net params
	setLocal						(E->s_flags.is(M_SPAWN_OBJECT_LOCAL));
 	setReady						(TRUE);

 	g_pGameLevel->Objects.net_Register	(this);

	m_server_flags.one				();
	if (O) {
		m_server_flags					= O->m_flags;
		if (O->m_flags.is(CSE_ALifeObject::flVisibleForAI))
			SpatialComponent->spatial.type				|= STYPE_VISIBLEFORAI;
		else
			SpatialComponent->spatial.type				= (SpatialComponent->spatial.type | STYPE_VISIBLEFORAI) ^ STYPE_VISIBLEFORAI;
	}

	reload						(*cNameSect());
	CScriptBinder::reload	(*cNameSect());
	
	reinit						();
	CScriptBinder::reinit	();

	//load custom user data from server
	if(!E->client_data.empty())
	{	
		IReader			ireader = IReader(&*E->client_data.begin(), E->client_data.size());
		net_Load		(ireader);
	}

	// if we have a parent
 
	CSE_ALifeObject* alife = smart_cast<CSE_ALifeObject*>(E);

	// x64 FIX
	if ( ai().get_level_graph() && alife && alife->m_tGraphID != 0xffff )
	{
		if ( E->ID_Parent == 0xffff )
		{
			CSE_ALifeObject* l_tpALifeObject	= smart_cast<CSE_ALifeObject*>(E);
			if (l_tpALifeObject && ai().level_graph().valid_vertex_id(l_tpALifeObject->m_tNodeID))
				ai_location().level_vertex		(l_tpALifeObject->m_tNodeID);
			else {
				CSE_Temporary* l_tpTemporary	= smart_cast<CSE_Temporary*>	(E);
				if (l_tpTemporary && ai().level_graph().valid_vertex_id(l_tpTemporary->m_tNodeID))
					ai_location().level_vertex	(l_tpTemporary->m_tNodeID);
			}

			if (l_tpALifeObject && ai().game_graph().valid_vertex_id(l_tpALifeObject->m_tGraphID))
				ai_location().game_vertex		(l_tpALifeObject->m_tGraphID);

			validate_ai_locations				(false);

			// validating position
			if	(
					UsedAI_Locations() && 
					ai().level_graph().inside(
						ai_location().level_vertex_id(),
						Position()
					) &&
					can_validate_position_on_spawn()
				)
				Position().y					= EPS_L + ai().level_graph().vertex_plane_y(*ai_location().level_vertex(),Position().x,Position().z);
		}
		else 
		{
			CSE_ALifeObject* const alife_object	= smart_cast<CSE_ALifeObject*>(E);
			if ( alife_object && ai().level_graph().valid_vertex_id(alife_object->m_tNodeID) ) {
				ai_location().level_vertex		(alife_object->m_tNodeID);
				ai_location().game_vertex		(alife_object->m_tGraphID);
			}
		}
	}

	inherited::net_Spawn		(DC);

	m_bObjectRemoved			= false;

	spawn_supplies				();
	return						(CScriptBinder::net_Spawn(DC));
}

void CGameObject::net_Save		(NET_Packet &net_packet)
{
	u32							position;
	net_packet.w_chunk_open16	(position);
	save						(net_packet);

	// Script Binder Save ---------------------------------------
	CScriptBinder::save			(net_packet);
	// ----------------------------------------------------------
	net_packet.w_chunk_close16	(position);
}

void CGameObject::net_Load		(IReader &ireader)
{
	load					(ireader);
	CScriptBinder::load		(ireader);
}

void CGameObject::save			(NET_Packet &output_packet) 
{
}

void CGameObject::load			(IReader &input_packet)
{
}

void CGameObject::spawn_supplies()
{
	// Так понимаю что было выключено и используется метод в alife
	if (OnClient())
		return;

  	if (!spawn_ini() || ai().get_alife())
		return;

 	if (!spawn_ini()->section_exist("spawn"))
		return;

	LPCSTR					N,V;
	float					p;
	bool bScope				=	false;
	bool bSilencer			=	false;
	bool bLauncher			=	false;
	
 	for (u32 k = 0, j; spawn_ini()->r_line("spawn",k,&N,&V); k++)
	{
  		VERIFY				(xr_strlen(N));
		j					= 1;
		p					= 1.f;
		
		float f_cond						= 1.0f;
		if (V && xr_strlen(V))
		{
			int				n = _GetItemCount(V);
			string16		temp;
			if (n > 0)
				j			= atoi(_GetItem(V,0,temp)); //count
			
			if(NULL!=strstr(V,"prob="))
				p			=(float)atof(strstr(V,"prob=")+5);
			if (fis_zero(p))p = 1.f;
			if (!j)	j		= 1;
			if(NULL!=strstr(V,"cond="))
				f_cond		= (float)atof(strstr(V,"cond=")+5);
			bScope			=	(NULL!=strstr(V,"scope"));
			bSilencer		=	(NULL!=strstr(V,"silencer"));
			bLauncher		=	(NULL!=strstr(V,"launcher"));

		}

		for (u32 i = 0; i < j; ++i)
		{
			if (ai().get_alife() && ai().get_level_graph()->valid_vertex_id(ai_location().level_vertex_id()))
			{
				if (::Random.randF(1.f) < p) 
				{
					CSE_Abstract* A = Level().spawn_item(N, Position(), ai_location().level_vertex_id(), ID(), true);

					CSE_ALifeInventoryItem* pSE_InventoryItem = smart_cast<CSE_ALifeInventoryItem*>(A);
					if (pSE_InventoryItem)
						pSE_InventoryItem->m_fCondition = f_cond;

					CSE_ALifeItemWeapon* W = smart_cast<CSE_ALifeItemWeapon*>(A);
					if (W) {
						if (W->m_scope_status == ALife::eAddonAttachable)
							W->m_addon_flags.set(CSE_ALifeItemWeapon::eWeaponAddonScope, bScope);
						if (W->m_silencer_status == ALife::eAddonAttachable)
							W->m_addon_flags.set(CSE_ALifeItemWeapon::eWeaponAddonSilencer, bSilencer);
						if (W->m_grenade_launcher_status == ALife::eAddonAttachable)
							W->m_addon_flags.set(CSE_ALifeItemWeapon::eWeaponAddonGrenadeLauncher, bLauncher);
					}

					NET_Packet					P;
					A->Spawn_Write(P, TRUE);
					Level().Send(P, net_flags(TRUE));
					F_entity_Destroy(A);
				}
			}
		}
	}

}

void CGameObject::update_ai_locations(bool decrement_reference)
{
 	OPTICK_EVENT("Update AI Locations");
 
 	//SE7Kills 
	u32	 l_dwNewLevelVertexID = new_level_vertex_id();
	if (decrement_reference && (ai_location().level_vertex_id() == l_dwNewLevelVertexID))		return;
	ai_location().level_vertex(l_dwNewLevelVertexID);

	if (!ai().get_game_graph() && ai().get_cross_table())		return;
	ai_location().game_vertex(ai().cross_table().vertex(ai_location().level_vertex_id()).game_vertex_id());
}

void CGameObject::setup_parent_ai_locations(bool assign_position)
{
	CGameObject* l_tpGameObject = static_cast<CGameObject*>(H_Parent());
	// get parent's position
	if (assign_position && use_parent_ai_locations())		Position().set(l_tpGameObject->Position());
	if (OnClient())											return;

	// setup its ai locations
	if (!UsedAI_Locations())								return;
	if (!ai().get_level_graph())							return;

	if (l_tpGameObject->UsedAI_Locations() && ai().level_graph().valid_vertex_id(l_tpGameObject->ai_location().level_vertex_id()))
		ai_location().level_vertex(l_tpGameObject->ai_location().level_vertex_id());
	else
   		validate_ai_locations(false);
	 
	Fvector			center;
	Center(center);
	center.x = Position().x;
	center.z = Position().z;
	u32 vertexID = ai_location().level_vertex_id();

	if (ai().game_graph().valid_vertex_id(l_tpGameObject->ai_location().game_vertex_id()))
		ai_location().game_vertex(l_tpGameObject->ai_location().game_vertex_id());
	else if (ai().level_graph().valid_vertex_id(vertexID))
	{
		// Msg("Last Position of object is invalid {%f, %f, %f}  VertexID: {%u} | name: %s |",
		// 	VPUSH(center), vertexID , *cNameSect());
		ai_location().game_vertex(ai().cross_table().vertex(vertexID).game_vertex_id());
	}
	else
	{
		u32 vertex = new_level_vertex_id();;
		ai_location().game_vertex(ai().cross_table().vertex(vertex).game_vertex_id());
 	//	Msg("Position of object is invalid {%f, %f, %f} name: %s", VPUSH(center), *cNameSect());
	}
}

u32 CGameObject::new_level_vertex_id			() const
{
	Fvector							center;
	Center							(center);
	center.x						= Position().x;
	center.z						= Position().z;
	return							(ai().level_graph().vertex(ai_location().level_vertex_id(),center));
}



#include "ai/stalker/ai_stalker.h"
#include "ai/monsters/basemonster/base_monster.h"
 
void CGameObject::validate_ai_locations			(bool decrement_reference)
{
	if (OnClient())						return;
	if (!ai().get_level_graph())		return;
	if (!UsedAI_Locations())			return;
 	 
	update_ai_locations(decrement_reference);
}

void CGameObject::spatial_move	()
{
	if (H_Parent())
		setup_parent_ai_locations	();
	else
	if (Visual())
		validate_ai_locations	();

	inherited::spatial_move			();
}

void CGameObject::renderable_Render	()
{
	inherited::renderable_Render();
	::Render->set_Transform		(&XFORM());
	::Render->add_Visual		(Visual());
	Visual()->getVisData().hom_frame = Device.dwFrame;
}
 
CObject::SavedPosition CGameObject::ps_Element(u32 ID) const
{
	VERIFY(ID<ps_Size());
	inherited::SavedPosition	SP	=	PositionStack[ID];
	SP.dwTime					+=	Level().timeServer_Delta();
	return SP;
}

void CGameObject::u_EventGen(NET_Packet& P, u32 type, u32 dest)
{
	P.w_begin	(M_EVENT);
	P.w_u32		(Level().timeServer());
	P.w_u16		(u16(type&0xffff));
	P.w_u16		(u16(dest&0xffff));
}

void CGameObject::u_EventSend(NET_Packet& P, u32 dwFlags )
{
	Level().Send(P, dwFlags);
}

#include "bolt.h"
void CGameObject::OnH_B_Chield()
{
	inherited::OnH_B_Chield();
}

void CGameObject::OnH_B_Independent(bool just_before_destroy)
{
	inherited::OnH_B_Independent(just_before_destroy);

	setup_parent_ai_locations	(false);

	CGameObject					*parent = smart_cast<CGameObject*>(H_Parent());
	VERIFY						(parent);
	if (ai().get_level_graph() && ai().level_graph().valid_vertex_id(parent->ai_location().level_vertex_id()))
		validate_ai_locations	(false);
}

BOOL CGameObject::UsedAI_Locations()
{
	return					(m_server_flags.test(CSE_ALifeObject::flUsedAI_Locations));
}

BOOL CGameObject::TestServerFlag(u32 Flag) const
{
	return					(m_server_flags.test(Flag));
}

void CGameObject::add_visual_callback		(visual_callback *callback)
{
  	if (m_visual_callback.empty())
		SetKinematicsCallback(true);
 	m_visual_callback.push_back	(callback);
}

void CGameObject::remove_visual_callback	(visual_callback *callback)
{
	CALLBACK_VECTOR_IT			I = std::find(m_visual_callback.begin(),m_visual_callback.end(),callback);
	m_visual_callback.erase		(I);
	if (m_visual_callback.empty())
		SetKinematicsCallback(false);
}

void CGameObject::SetKinematicsCallback		(bool set)
{
	if(!Visual())	return;

	if (set)
		smart_cast<IKinematics*>(Visual())->Callback(VisualCallback,this);
	else
		smart_cast<IKinematics*>(Visual())->Callback(0,0);
};

void VisualCallback	(IKinematics *tpKinematics)
{
	CGameObject						*game_object = static_cast<CGameObject*>(static_cast<CObject*>(tpKinematics->GetUpdateCallbackParam()));
	if (!game_object)				return;		// Удаленый обьект я так понимаю

   	for (auto Function : game_object->visual_callbacks())
		Function(tpKinematics);
}

CScriptGameObject *CGameObject::lua_game_object		() const
{
 	if (!m_lua_game_object)
		m_lua_game_object			= xr_new<CScriptGameObject>(const_cast<CGameObject*>(this));
	return							(m_lua_game_object);
}

bool CGameObject::NeedToDestroyObject()	const
{
	return false;
}

void CGameObject::DestroyObject()			
{
	if(m_bObjectRemoved)	return;
	m_bObjectRemoved		= true;
	if (getDestroy())		return;

	if (Local())
	{	
		NET_Packet		P;
		u_EventGen		(P,GE_DESTROY,ID());
 		u_EventSend		(P);
	}
}

void CGameObject::shedule_Update	(u32 dt)
{
 	//уничтожить
	if(NeedToDestroyObject())
		DestroyObject			();
	inherited::shedule_Update(dt);
	CScriptBinder::shedule_Update(dt);
}

void CGameObject::shedule_update_mt(u32 dt)
{
	//уничтожить
	if (NeedToDestroyObject())
		DestroyObject();

	inherited::shedule_Update(dt);
}

void CGameObject::shedule_update_script(u32 dt)
{	
	OPTICK_EVENT("Shedule Script");
	CScriptBinder::shedule_Update(dt);	// Без LUA Обновления
}


BOOL CGameObject::net_SaveRelevant	()
{
	return	(CScriptBinder::net_SaveRelevant());
}

//игровое имя объекта
LPCSTR CGameObject::Name () const
{
	return	(*cName());
}

u32	CGameObject::ef_creature_type		() const
{
	string16	temp; CLSID2TEXT(CLS_ID,temp);
	R_ASSERT3	(false,"Invalid creature type request, virtual function is not properly overridden!",temp);
	return		(u32(-1));
}

u32	CGameObject::ef_equipment_type		() const
{
	string16	temp; CLSID2TEXT(CLS_ID,temp);
	R_ASSERT3	(false,"Invalid equipment type request, virtual function is not properly overridden!",temp);
	return		(u32(-1));
//	return		(6);
}

u32	CGameObject::ef_main_weapon_type	() const
{
	string16	temp; CLSID2TEXT(CLS_ID,temp);
	R_ASSERT3	(false,"Invalid main weapon type request, virtual function is not properly overridden!",temp);
	return		(u32(-1));
//	return		(5);
}

u32	CGameObject::ef_anomaly_type		() const
{
	string16	temp; CLSID2TEXT(CLS_ID,temp);
	R_ASSERT3	(false,"Invalid anomaly type request, virtual function is not properly overridden!",temp);
	return		(u32(-1));
}

u32	CGameObject::ef_weapon_type			() const
{
	string16	temp; CLSID2TEXT(CLS_ID,temp);
	R_ASSERT3	(false,"Invalid weapon type request, virtual function is not properly overridden!",temp);
	return		(u32(-1));
//	return		(u32(0));
}

u32	CGameObject::ef_detector_type		() const
{
	string16	temp; CLSID2TEXT(CLS_ID,temp);
	R_ASSERT3	(false,"Invalid detector type request, virtual function is not properly overridden!",temp);
	return		(u32(-1));
}

void CGameObject::net_Relcase			()
{
	inherited::net_Relcase		();
}

CGameObject::CScriptCallbackExVoid &CGameObject::callback(GameObject::ECallbackType type) const
{
	return ((*m_callbacks)[type]);
}

LPCSTR CGameObject::visual_name		(CSE_Abstract *server_entity)
{
	const CSE_Visual			*visual	= smart_cast<const CSE_Visual*>(server_entity);
	VERIFY						(visual);
	return						(visual->get_visual());
}		
bool		CGameObject::	animation_movement_controlled	( ) const	
{ 
	return	!!animation_movement() && animation_movement()->IsActive();
}

void CGameObject::update_animation_movement_controller	()
{
 	if (!m_anim_mov_ctrl )
		return;

	if (m_anim_mov_ctrl->IsActive())
	{
		m_anim_mov_ctrl->OnFrame	();
		return;
	}

	destroy_anim_mov_ctrl		();
}

bool CGameObject::is_ai_obstacle	() const
{
	return							(false);
}

void	CGameObject::OnChangeVisual	( )
{
	inherited::OnChangeVisual( );
	if ( m_anim_mov_ctrl )
		destroy_anim_mov_ctrl( );
}

bool CGameObject::shedule_Needed( )
{
	return						(!getDestroy());
}
 
float DistanceToActors(Fvector pos)
{
	float distance = 10000.0f;
	for (auto pl : Level().game->players)
	{
		CActorMP* a = smart_cast<CActorMP*>(Level().Objects.net_Find(pl.second->GameID));
		if (a)
		{
			float d = a->Position().distance_to(pos);
			if (d < distance)
			{
				distance = d;
			}
		}
	}


	float distance_server = 10000.0f;
	if (!g_dedicated_server && OnServer())
	{
		if (Actor())
		{
			float d = Actor()->Position().distance_to(pos);
			distance_server = d;
		}
	}

	return distance_server < distance ? distance_server : distance;
}

CActor* CGameObject::GetNearestActor()
{
	float distance = 999999.0;
	CActor* ActorNear = nullptr;
	for (const auto& pl : Level().game->players)
	{
		CActor* test = smart_cast<CActor*>(Level().Objects.net_Find(pl.second->GameID));
		if (test)
		{
			float d = test->Position().distance_to(Position());
			if (d < distance)
			{
				distance = d;
				ActorNear = test;
			}
		}
	}

	if (!ActorNear)
		return Actor();

	return ActorNear;
}
 

// Distance to Actors
float CGameObject::GetDistanceToNearActor()
{
	float distance = 999999.0;
	for (const auto& pl : Level().game->players)
	{
		CActorMP* test = smart_cast<CActorMP*>(Level().Objects.net_Find(pl.second->GameID));
		if (test)
		{
			float d = test->Position().distance_to(Position());
			if (d < distance)
				distance = d;
		}
	}

	return distance;
}


extern float Shedule_Scale_Objects;
extern float Shedule_Scale_AI_Stalker;
extern float Shedule_Scale_Items;
extern float Shedule_Scale_Zone;


float CGameObject::shedule_Scale()
{
	auto actor = smart_cast<CActor*> (this);
	if (actor)		return 0.01f;					// 
	
	auto missile = smart_cast<CMissile*>(this);
	if (missile && !missile->H_Parent())
		return 0.01f;

 	auto npc   = this->cast_custom_monster();
 	auto items = this->cast_inventory_item();
	auto zone  = this->cast_custom_zone();	    // MT shedule_update

 
 	float SheduleMax = Shedule_Scale_Objects;
	if (npc)												 
		SheduleMax	 = Shedule_Scale_AI_Stalker;
 	if (items)
		SheduleMax   = Shedule_Scale_Items;

	if (zone)		
		SheduleMax	 = Shedule_Scale_Zone;					// Нету LUA Кода теперь
	if (SheduleMax > 1.0f)
		SheduleMax = 1.0f;

	if (OnClient())
	{
 		Fvector OPos	= H_Parent() ? H_Parent()->Position() : Position();
		float Distance	= Device.vCameraPosition.distance_to(OPos);
		float scale		= Distance / 200;
  		clamp(scale, 0.01f, SheduleMax);
		return scale;
	}
	else
	{
		float dist = GetDistanceToNearActor();
		float scale = float(dist / 50);
 		clamp(scale, 0.01f, SheduleMax);
		return scale;
	}	
}

shared_str CGameObject::shedule_clsid()
{	  
	string64 text = {0};
	if (smart_cast<CActor*>(this))
		xr_strcat(text, "actor");
	else if (smart_cast<CAI_Stalker*>(this))
		xr_strcat(text, "stalker");
	else if (smart_cast<CBaseMonster*>(this))
		xr_strcat(text, "monster");
	else if (smart_cast<CSmartZone*>(this))
		xr_strcat(text, "smart_terrain");
	else if (smart_cast<CWeapon*>(this))
		xr_strcat(text, "weapon");
	else if (smart_cast<CWeaponAmmo*>(this))
		xr_strcat(text, "weapon_ammo");
	else if (smart_cast<CInventoryItem*>(this))
		xr_strcat(text, "inv_item");
	else if (smart_cast<CPHDestroyable*>(this))
		xr_strcat(text, "destr_physic_object");
	else if (smart_cast<CPhysicObject*>(this))
		xr_strcat(text, "physic_object");
	else if (smart_cast<CEatableItem*>(this))
		xr_strcat(text, "eated item");
	else if (smart_cast<CCustomZone*>(this))
		xr_strcat(text, "custom zone");
	else
	{
		itoa(clsid(), text, 10);
		xr_strcat(text, " _name: ");
		xr_strcat(text, cNameSect().c_str());
	}

	return shared_str(text);

}

bool CGameObject::IsStalker()
{
	return this->cast_stalker();
}

bool CGameObject::IsMonster()
{
	return this->cast_base_monster();
}

bool CGameObject::IsItem()
{
	return  this->cast_inventory_item();
}

bool CGameObject::IsCustomZone()
{
	return  this->cast_custom_zone();
}

bool CGameObject::IsActor()
{
	return  this->cast_actor();
}

bool CGameObject::IsPhysicObject()
{
	return  this->cast_physic_object();
}

bool CGameObject::IsHelicopter()
{
	return  smart_cast<CHelicopter*>(this);
}

void CGameObject::create_anim_mov_ctrl	( CBlend *b, Fmatrix *start_pose, bool local_animation )
{
	if( animation_movement_controlled( ) )
	{
		m_anim_mov_ctrl->NewBlend	(
			b,
			start_pose ? *start_pose : XFORM(),
			local_animation
		);
	}
	else
	{
		if( m_anim_mov_ctrl )
			destroy_anim_mov_ctrl();

		VERIFY2			(
			start_pose,
			make_string(
				"start pose hasn't been specified for animation [%s][%s]",
				smart_cast<IKinematicsAnimated&>(*Visual()).LL_MotionDefName_dbg(b->motionID).first,
				smart_cast<IKinematicsAnimated&>(*Visual()).LL_MotionDefName_dbg(b->motionID).second
			)
		);

		VERIFY2			(
			!animation_movement(),
			make_string(
				"start pose hasn't been specified for animation [%s][%s]",
				smart_cast<IKinematicsAnimated&>(*Visual()).LL_MotionDefName_dbg(b->motionID).first,
				smart_cast<IKinematicsAnimated&>(*Visual()).LL_MotionDefName_dbg(b->motionID).second
			)
		);
		
		VERIFY			(Visual());
		IKinematics		*K = Visual( )->dcast_PKinematics( );
		VERIFY			( K );

		m_anim_mov_ctrl	= xr_new<animation_movement_controller>( &XFORM(), *start_pose, K, b ); 
	}
}

void CGameObject::destroy_anim_mov_ctrl	()
{
	xr_delete			( m_anim_mov_ctrl );
}

IC	bool similar						(const Fmatrix &_0, const Fmatrix &_1, const float &epsilon = EPS)
{
	if (!_0.i.similar(_1.i,epsilon))
		return						(false);

	if (!_0.j.similar(_1.j,epsilon))
		return						(false);

	if (!_0.k.similar(_1.k,epsilon))
		return						(false);

	if (!_0.c.similar(_1.c,epsilon))
		return						(false);

	// note: we do not compare projection here
	return							(true);
}

void CGameObject::UpdateCL			()
{
	// if (OnServer()  && IsActor() && this != Actor())
	// {
	// 	Msg("Actor LVID[%u] | GVID[%u]", 
	// 		Actor()->ai_location().level_vertex_id(),
	// 		Actor()->ai_location().game_vertex_id());
	// }

	OPTICK_EVENT(__FUNCTION__);
	inherited::UpdateCL				();
	
	if (H_Parent() || similar(XFORM(), m_previous_matrix, EPS))
		return;
 
	on_matrix_change				(m_previous_matrix);
	m_previous_matrix				= XFORM();
}

void CGameObject::on_matrix_change	(const Fmatrix &previous)
{
	obstacle().on_move				();
}
