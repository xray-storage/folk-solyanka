#include "stdafx.h"
#include "ai_stalker_net_state.h"
#include "ai/stalker/ai_stalker.h"

#include "Weapon.h"
#include "Inventory.h"
#include "stalker_movement_manager_smart_cover.h"
#include "stalker_animation_manager.h"
#include "animation_movement_controller.h"
#include "CharacterPhysicsSupport.h"
#include "PHMovementControl.h"

// fiil-get state
void CAi_Stalker_net_state::fill_state()
{
	auto sync = Stalker->PHGetSyncItem(0);

	if (sync)
	{
		NET_STATE.phSyncFlag = true;
		SPHNetState state;
		sync->get_State(state);
 		NET_STATE.physics_position = state.position;
		NET_STATE.physics_state_enabled = state.enabled;
	}
	else
	{
		NET_STATE.phSyncFlag = false;
		NET_STATE.physics_position = Stalker->Position();
		NET_STATE.physics_state_enabled = false;
	}


	u16 u_active_slot, u_active_item;
	bool u_active_strapped = false;
 
	// inventory
	auto ActiveItem = Stalker->inventory().ActiveItem();
	CWeapon* weapon = smart_cast<CWeapon*>(ActiveItem);
 	if (weapon)
	{
		u_active_slot	  = Stalker->inventory().GetActiveSlot();
 		u_active_item	  = ActiveItem->object_id();
		u_active_strapped = weapon->strapped_mode();
	}
	else
	{
		u_active_slot = NO_ACTIVE_SLOT;
		u_active_item = 0;
		u_active_strapped = false;
	}
 
 	// Body Rotation
	NET_STATE.oTorso.yaw = Stalker->movement().m_body.current.yaw;
	NET_STATE.oHead.yaw  = Stalker->movement().m_head.current.yaw;
	
	// 
	NET_STATE.oTorso.pitch = Stalker->movement().m_body.current.pitch;
	NET_STATE.oHead.pitch = Stalker->movement().m_head.current.pitch;

	// GLOBAL PARAMS
	NET_STATE.u_active_item = u_active_item;
	NET_STATE.u_active_slot = u_active_slot;
	NET_STATE.u_active_strapped = u_active_strapped;

	NET_STATE.f_health  = Stalker->GetfHealth();
	NET_STATE.Alive		= Stalker->g_Alive();
}
 
void CAi_Stalker_net_state::get_state()
{
	if (NET_STATE.Alive && NET_STATE.f_health == 0)
		NET_STATE.f_health = 0.1f;

  	Stalker->SetfHealth(NET_STATE.f_health);

	PIItem item = Stalker->inventory().ItemFromSlot(NET_STATE.u_active_slot);

	if (item && item->object_id() != NET_STATE.u_active_item || !item)
	{
		CObject* obj = Level().Objects.net_Find(NET_STATE.u_active_item);
		CInventoryItem* itemINV = smart_cast<CInventoryItem*>(obj);
 		if (itemINV && itemINV->parent_id() == Stalker->ID())
		{
			Stalker->inventory().Slot(NET_STATE.u_active_slot, itemINV, true, true);

			CWeapon* wpn = itemINV->cast_weapon();
			if (wpn)
 				wpn->strapped_mode(NET_STATE.u_active_strapped);
		}
		
	}
	else if (item)
	{
		CWeapon* wpn = item->cast_weapon();
		if (wpn)
			wpn->strapped_mode(NET_STATE.u_active_strapped);
 	}

 	Stalker->inventory().SetActiveSlot(NET_STATE.u_active_slot);
 
	if (NET_STATE.phSyncFlag)
	{
		stalker_interpolation::net_update_A N_A;
		N_A.State.enabled		= NET_STATE.physics_state_enabled;
		N_A.State.linear_vel	= {0,0,0};
		N_A.State.position		= NET_STATE.physics_position;

		N_A.o_torso.yaw			= NET_STATE.oTorso.yaw;
		N_A.o_torso.pitch		= NET_STATE.oTorso.pitch;
											
		N_A.head.yaw			= NET_STATE.oHead.yaw;
		N_A.head.pitch			= NET_STATE.oHead.pitch;

		N_A.dwTimeStamp			= NET_STATE.dwTimeStamp;

		// interpolation
		Stalker->postprocess_packet(N_A);
	}
	else
	{
		Stalker->Position().set(NET_STATE.physics_position);
 		Stalker->NET_A.clear();
		//TODO: disable interpolation?
	}

	// Ситуация когда далеко от игрока
 	Fvector POS = NET_STATE.physics_position;
	float D = POS.distance_to(Stalker->Position());
	if (D > 30.f)
	{
		if (Stalker->animation_movement())
		{
			Stalker->animation_movement()->stop();
			Stalker->destroy_anim_mov_ctrl();
		}

		Stalker->animation().reinit();

		Stalker->Position().set(NET_STATE.physics_position);
		Stalker->character_physics_support()->movement()->SetPosition(NET_STATE.physics_position); // we need it ?

		Stalker->NET_A.clear();
		Stalker->m_bInterpolate = false;
	}
 
	// Pavel: create structure for animation?
	if (NET_STATE.Alive)
		Stalker->ApplyAnimation();
 
	Stalker->setVisible(TRUE);
	Stalker->setEnabled(TRUE);
}

// write-read state

void CAi_Stalker_net_state::state_write(NET_Packet* packet)
{ 
 	// Inventory Item
	packet->w_bits(NET_STATE.u_active_strapped, 1);
	packet->w_bits(NET_STATE.u_active_slot, 4);								//
 	packet->w_bits(NET_STATE.phSyncFlag, 1);
	packet->w_bits(NET_STATE.physics_state_enabled, 1);
 	packet->w_bits(NET_STATE.Alive, 1);										// 7 Bits

	// Position
	packet->w_vec3_bits(NET_STATE.physics_position);							// 9 Byte (- 9 byte Если сделать Pos != Prev)

	// Position
	if (NET_STATE.Alive)
	{
 		packet->w_bits_float_q8(NET_STATE.f_health, 0,  1);					// 10 Byte + 7 Bits
		packet->w_bits_float_q8(NET_STATE.oTorso.yaw, 0, PI_MUL_2);			// 11 Byte + 7 Bits
		packet->w_bits_float_q8(NET_STATE.oTorso.pitch, 0, PI_MUL_2);		// 12 Byte + 7 Bits
		packet->w_bits_float_q8(NET_STATE.oHead.yaw, 0, PI_MUL_2);			// 13 Byte + 7 Bits
		packet->w_bits_float_q8(NET_STATE.oHead.pitch, 0, PI_MUL_2);			// 14 Byte + 7 Bits

		auto write_anim = [packet](MotionData& data)
			{
				packet->w_bits(data.valid, 1);
 				if (!data.valid) return;
				
				bool isValidSlot = data.slot != u16(-1);

				R_ASSERT(data.idx < 4095);
				packet->w_bits(data.MotionApplyID, 8);
  				packet->w_bits(data.idx, 12);
				packet->w_bits(data.Mixing, 1);
				packet->w_bits(data.Loop, 1);
				packet->w_bits(isValidSlot, 1);

				if (isValidSlot)
					packet->w_bits(data.slot, 4);
			};

		write_anim(NET_STATE.m_torso);
		write_anim(NET_STATE.m_head);
		write_anim(NET_STATE.m_legs);
		write_anim(NET_STATE.m_script);
	}

	if (NET_STATE.u_active_slot != 0)
		packet->w_bits(NET_STATE.u_active_item, 16);							// 16 Byte + 7 Bits

 	packet->w_bit_flush();
}

void CAi_Stalker_net_state::state_read(NET_Packet* packet)
{
  	// Inventory Item
	packet->r_bits(NET_STATE.u_active_strapped, 1);
	packet->r_bits(NET_STATE.u_active_slot, 4);
	packet->r_bits(NET_STATE.phSyncFlag, 1);
	packet->r_bits(NET_STATE.physics_state_enabled, 1);
	packet->r_bits(NET_STATE.Alive, 1);

	// Position 
  	packet->r_vec3_bits(NET_STATE.physics_position);
  	
	// Start Animation
	if (NET_STATE.Alive)
	{
		// Parrams torso, health
 		packet->r_bits_float_q8(NET_STATE.f_health, 0, 1);
		packet->r_bits_float_q8(NET_STATE.oTorso.yaw, 0, PI_MUL_2);
		packet->r_bits_float_q8(NET_STATE.oTorso.pitch, 0, PI_MUL_2);
		packet->r_bits_float_q8(NET_STATE.oHead.yaw, 0, PI_MUL_2);
		packet->r_bits_float_q8(NET_STATE.oHead.pitch, 0, PI_MUL_2);
 	
		auto read_anim = [packet](MotionData& data)
		{
			packet->r_bits(data.valid, 1);
			if (!data.valid) return;

			bool isValidSlot = true;
			packet->r_bits(data.MotionApplyID, 8);
  			packet->r_bits(data.idx, 12);
  			packet->r_bits(data.Mixing, 1);
			packet->r_bits(data.Loop, 1);
			packet->r_bits(isValidSlot, 1);


			if (isValidSlot)
				packet->r_bits(data.slot, 4);
			else
				data.slot = u16(-1);
		};

		read_anim(NET_STATE.m_torso);
		read_anim(NET_STATE.m_head);
		read_anim(NET_STATE.m_legs);
		read_anim(NET_STATE.m_script);
	}
 
	if (NET_STATE.u_active_slot != 0)
		packet->r_bits(NET_STATE.u_active_item, 16);
	 
	// bits to u8 align
	packet->r_bit_align(); 
} 
 
// Sync States

bool CAi_Stalker_net_state::SyncActive()
{
	return Stalker->g_Alive();
}

bool CAi_Stalker_net_state::SyncGlobal()
{
	return isGlobalUpdate;
}