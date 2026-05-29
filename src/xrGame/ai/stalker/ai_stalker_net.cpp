#include "stdafx.h"
#include "ai_stalker.h"

#include "../../ai_object_location.h"
#include "../../game_graph.h"
#include "../../ai_space.h"
#include "../../CharacterPhysicsSupport.h"

#include "../../inventory.h"
#include "../../stalker_animation_manager.h"
#include "../../stalker_movement_manager_smart_cover.h"

#include "../../Weapon.h"

#include "ai_stalker_net_state.h"
#include "Actor.h"
#include "HUDManager.h"
#include "movement_manager.h"
#include "animation_movement_controller.h"

#include "animation_movement_controller.h"
#include "../xrEngine/SkeletonMotions.h"
#include "sight_manager.h"

u16 MAX_BITS_COUNT = (u32(1) << 10);
 
void CAI_Stalker::net_Save(NET_Packet& P)
{
	inherited::net_Save(P);

	m_pPhysics_support->in_NetSave(P);
}

BOOL CAI_Stalker::net_SaveRelevant()
{
	return (inherited::net_SaveRelevant() || BOOL(PPhysicsShell() != NULL) );
}

// se7kills: Оригенальный net_export (Нужен для коректной работы с all.spawn, saves)

void CAI_Stalker::net_Export(NET_Packet& P)
{
	R_ASSERT(Local());
	 
	// export last known packet
	R_ASSERT(!NET.empty());
	net_update& N = NET.back();
 	P.w_float(GetfHealth());

	P.w_u32(N.dwTimeStamp);
	P.w_u8(0);
	P.w_vec3(N.p_pos);
	P.w_float /*w_angle8*/(N.o_model);
	P.w_float /*w_angle8*/(N.o_torso.yaw);
	P.w_float /*w_angle8*/(N.o_torso.pitch);
	P.w_float /*w_angle8*/(N.o_torso.roll);
	P.w_u8(u8(g_Team()));
	P.w_u8(u8(g_Squad()));
	P.w_u8(u8(g_Group()));


	float					f1 = 0;
	GameGraph::_GRAPH_ID		l_game_vertex_id = ai_location().game_vertex_id();
	P.w(&l_game_vertex_id, sizeof(l_game_vertex_id));
	P.w(&l_game_vertex_id, sizeof(l_game_vertex_id));
	//	P.w						(&f1,						sizeof(f1));
	//	P.w						(&f1,						sizeof(f1));
	if (ai().game_graph().valid_vertex_id(l_game_vertex_id)) {
		f1 = Position().distance_to(ai().game_graph().vertex(l_game_vertex_id)->level_point());
		P.w(&f1, sizeof(f1));
		f1 = Position().distance_to(ai().game_graph().vertex(l_game_vertex_id)->level_point());
		P.w(&f1, sizeof(f1));
	}
	else {
		P.w(&f1, sizeof(f1));
		P.w(&f1, sizeof(f1));
	}

	P.w_stringZ(m_sStartDialog);	 
}

void CAI_Stalker::net_Import(NET_Packet& P)
{
 	Debug.LogStackTrace("CAI_Stalker net_import");

}

// se7kills: Сделать SyncWrite, SyncRead
void CAI_Stalker::SyncWrite(NET_Packet* P)
{
	state_network.fill_state();
	state_network.state_write(P);
}

void CAI_Stalker::SyncRead(NET_Packet* P)
{
	state_network.state_read(P);
	state_network.get_state();
	AnyUpdateRecived = true;
}

bool CAI_Stalker::SyncActive()
{
	return state_network.SyncActive();
}

bool CAI_Stalker::SyncGlobalState()
{
	return state_network.SyncGlobal();
}

// Apply Animation Переделать на евентах !
void CAI_Stalker::OnAnimationChanged(void *pair_manager, MotionID id, bool mix)
{
 	if (!g_Alive()) return;
  
	IKinematicsAnimated* ka = smart_cast<IKinematicsAnimated*>(Visual());
	if (!ka)		return;
	 
	bool isTorso   = pair_manager == &animation().torso();
	bool isHead    = pair_manager == &animation().head();
	bool isLegs    = pair_manager == &animation().legs();
 	bool isScript  = pair_manager == &animation().script();
	bool isGlobal  = pair_manager == &animation().global();

	auto& netState = state_network.NET_STATE;

	u8 StateID = isTorso ? 1 : isHead ? 2 : isLegs ? 3 : isScript ? 4 : isGlobal ? 5 : 0;

	auto CopyAnimation = [&](MotionData& MotionII)
	{	
		auto& st	= MotionII;
 		st.idx		= id.idx;
		st.slot		= id.slot;
		st.Mixing	= mix;
		st.Loop		= ka->LL_GetMotionDef(id) ? ka->LL_GetMotionDef(id)->StopAtEnd() : false;
		st.MotionApplyID++;
		st.valid	= true;

		if (st.MotionApplyID > 254) 
			st.MotionApplyID = 0;

		// NET_Packet P;
		// Game().u_EventGen(P, GE_STALKER_EVENT, ID());
		// P.w_bits(StateID, 3);			// 0-7
		// P.w_bits(st.MotionApplyID, 8);	// 0-255
		// P.w_bits(st.idx, 16);			// 0-16383
		// P.w_bits(st.slot, 16);			// 0-3
		// P.w_bits(st.Mixing, 1);			// 0-1
		// P.w_bits(st.Loop, 1);			// 0-1
 		// P.w_bit_flush();
 		// Game().u_EventSend(P);
	};

	if (isTorso)	CopyAnimation(netState.m_torso);
	if (isHead)		CopyAnimation(netState.m_head);
	if (isLegs)		CopyAnimation(netState.m_legs);
	if (isScript)	CopyAnimation(netState.m_script);
	if (isGlobal)	CopyAnimation(netState.m_global);
}

void CAI_Stalker::OnEventAnimation(NET_Packet& P)
{ 
	if (!getReady() || !AnyUpdateRecived) return;


	Fvector POSITION, HPB;
	u8 StateID;
	P.r_bits(StateID, 3);							// 3 Bits

	auto& netState = state_network.NET_STATE;
	MotionData* State = nullptr;
	switch (StateID)
	{
		case 1:
		{
			State = &netState.m_torso;
		}break;
		case 2:
		{
			State = &netState.m_head;
		}break;
		case 3:
		{
			State = &netState.m_legs;
		}break;
		case 4:
		{
			State = &netState.m_script;
		}break;
		case 5:
		{
			State = &netState.m_global;
		}break;
	}

	if (!State)		return;

	P.r_bits(State->MotionApplyID, 8);				// 1
	P.r_bits(State->idx, 16);						// 
	P.r_bits(State->slot, 16);						// 2
	P.r_bits(State->Mixing, 1);						// 
	P.r_bits(State->Loop, 1);						// 

	P.r_bit_align();

	IKinematicsAnimated* ka = smart_cast<IKinematicsAnimated*>(Visual());
	if (OnServer() || getDestroy() || !g_Alive() || !ka)		return;
 
	auto ApplyAnimation = [&](MotionData& MData, bool isLegs = false)
	{
		MotionID motion;
		motion.idx = MData.idx;
		motion.slot = MData.slot;

		if (!motion.valid()) return;

 		auto D = ka->LL_GetMotionDef(motion);	// Нету моушина
		if (!D) return;

		CBlend* ApplyTo = ka->LL_PlayCycle(
			D->bone_or_part, motion, MData.Mixing,
			D->Accrue(), D->Falloff(), D->Speed(),
			MData.Loop, 0, 0, 0
		);
		MData.ClientApplyID = MData.MotionApplyID;

		if (isLegs)
			CStepManager::on_animation_start(motion, ApplyTo);

		// Cбрасываем
		MData.valid = false;
	};

	ApplyAnimation(*State, StateID == 3);
}
 
void CAI_Stalker::ApplyAnimation()
{
 	if (OnServer() || getDestroy() || !g_Alive())		return;
 
	IKinematicsAnimated* ka = smart_cast<IKinematicsAnimated*>(Visual());
	if (!ka)		return;
 
	auto& legs		= state_network.NET_STATE.m_legs;
	auto& torso		= state_network.NET_STATE.m_torso;
	auto& head		= state_network.NET_STATE.m_head;
	auto& script	= state_network.NET_STATE.m_script;

	auto ApplyAnimation = [&]( MotionData& MData, bool isLegs = false)
	{
  		if (MData.MotionApplyID != MData.ClientApplyID && MData.valid)
		{
			MotionID motion;
			motion.idx = MData.idx;
			motion.slot = MData.slot;

			auto D = ka->LL_GetMotionDef(motion);	// Нету моушина
			if (!D) return;

			CBlend* ApplyTo = ka->LL_PlayCycle(
				D->bone_or_part, motion, MData.Mixing,
				D->Accrue(), D->Falloff(), D->Speed(),
				MData.Loop, 0, 0, 0
			);
			MData.ClientApplyID = MData.MotionApplyID;
			
			if (isLegs)
				CStepManager::on_animation_start(motion, ApplyTo);
		}
  		// Cбрасываем
		MData.valid = false;
	};

	ApplyAnimation(script);
	ApplyAnimation(head);

	ApplyAnimation(legs, true);
	ApplyAnimation(torso);	
}
