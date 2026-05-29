#include "StdAfx.h"
#include "inventory_item_net_state.h"

#include "inventory_item.h"
#include "Level.h"
#include "../xrPhysics/PhysicsShell.h"

void CInventoryItemNetState::state_write(NET_Packet* P)
{
	SNAPSHOT = NET_STATE;

	P->w_bits(SNAPSHOT.num_sync_items, 4);

	bool any_state = SNAPSHOT.has_state_enable || SNAPSHOT.has_angular_speed || SNAPSHOT.has_linear_speed;
	bool StateWrite = any_state && SNAPSHOT.num_sync_items != 0 && !SNAPSHOT.has_parrent;
	P->w_bits(StateWrite, 1);

	if (StateWrite)
	{
		bool magnitude = fis_zero(_sqrt(SNAPSHOT.State.quaternion.magnitude()));

		P->w_bits(SNAPSHOT.has_state_enable, 1);
		P->w_bits(SNAPSHOT.has_angular_speed, 1);
		P->w_bits(SNAPSHOT.has_linear_speed, 1);
		P->w_bits(magnitude, 1);

		P->w_vec3_bits(SNAPSHOT.State.position);

		if (!magnitude)
		{
			P->w_bits_float_q8(SNAPSHOT.State.quaternion.x, -1, 1);
			P->w_bits_float_q8(SNAPSHOT.State.quaternion.y, -1, 1);
			P->w_bits_float_q8(SNAPSHOT.State.quaternion.z, -1, 1);
			P->w_bits_float_q8(SNAPSHOT.State.quaternion.w, -1, 1);
		}

		if (SNAPSHOT.has_angular_speed)
		{
			P->w_bits_float_q8(SNAPSHOT.State.angular_vel.x, -32, 32);
			P->w_bits_float_q8(SNAPSHOT.State.angular_vel.y, -32, 32);
			P->w_bits_float_q8(SNAPSHOT.State.angular_vel.z, -32, 32);
		}

		if (SNAPSHOT.has_linear_speed)
		{
			P->w_bits_float_q8(SNAPSHOT.State.linear_vel.x, -32, 32);
			P->w_bits_float_q8(SNAPSHOT.State.linear_vel.y, -32, 32);
			P->w_bits_float_q8(SNAPSHOT.State.linear_vel.z, -32, 32);
		}
	}

	// Округление байтов
	P->w_bit_flush();
}

void CInventoryItemNetState::state_read(NET_Packet* P)
{
	P->r_bits(NET_STATE.num_sync_items, 4);

	bool StateRead = false, magnitude = false;
	P->r_bits(StateRead, 1);
	if (StateRead)
	{
		P->r_bits(NET_STATE.has_state_enable, 1);
		P->r_bits(NET_STATE.has_angular_speed, 1);
		P->r_bits(NET_STATE.has_linear_speed, 1);
		P->r_bits(magnitude, 1);

		P->r_vec3_bits(NET_STATE.State.position);

		if (!magnitude)
		{
			P->r_bits_float_q8(NET_STATE.State.quaternion.x, -1, 1);
			P->r_bits_float_q8(NET_STATE.State.quaternion.y, -1, 1);
			P->r_bits_float_q8(NET_STATE.State.quaternion.z, -1, 1);
			P->r_bits_float_q8(NET_STATE.State.quaternion.w, -1, 1);
		}

		if (NET_STATE.has_angular_speed)
		{
			P->r_bits_float_q8(NET_STATE.State.angular_vel.x, -32, 32);
			P->r_bits_float_q8(NET_STATE.State.angular_vel.y, -32, 32);
			P->r_bits_float_q8(NET_STATE.State.angular_vel.z, -32, 32);
		}

		if (NET_STATE.has_linear_speed)
		{
			P->r_bits_float_q8(NET_STATE.State.linear_vel.x, -32, 32);
			P->r_bits_float_q8(NET_STATE.State.linear_vel.y, -32, 32);
			P->r_bits_float_q8(NET_STATE.State.linear_vel.z, -32, 32);
		}
	}

	// Округление байтов
	P->r_bit_align();
 
	NET_STATE.State.previous_position   = NET_STATE.State.position;
	NET_STATE.State.previous_quaternion = NET_STATE.State.quaternion;
 
	NET_STATE.State.force.set(0.f, 0.f, 0.f);
	NET_STATE.State.torque.set(0.f, 0.f, 0.f);
}

void CInventoryItemNetState::get_state()
{
	if (!NET_STATE.num_sync_items)						return;
  
	net_update_IItem			N;
	N.dwTimeStamp = Device.dwTimeGlobal;

 	if (Item->cast_game_object()->Local())		return;

	net_updateInvData* p = Item->NetSync();
	Level().AddObject_To_Objects4CrPr(Item->m_object);

	N.State = NET_STATE.State;
	p->NET_IItem.push_back(N);

	while (p->NET_IItem.size() > 2)
	{
		p->NET_IItem.pop_front();
	}

	if (!Item->m_activated)
	{
		Item->object().processing_activate();
		Item->m_activated = true;
	}
};

void CInventoryItemNetState::fill_state()
{
	//copy from CPhysicObject
	NET_STATE.has_parrent = Item->parent_id() != u16(-1);

	if (Item->object().H_Parent() || IsGameTypeSingle())
	{
		NET_STATE.num_sync_items = 0;
		return;
	}
	
	CPHSynchronize* pSyncObj  = Item->object().PHGetSyncItem(0);
  	if (pSyncObj && !Item->object().H_Parent())
		pSyncObj->get_State(NET_STATE.State);
	else
		NET_STATE.State.position.set(Item->object().Position());
 
	NET_STATE.num_sync_items	  = Item->object().PHGetSyncItemsNumber();
 	NET_STATE.has_state_enable    = NET_STATE.State.enabled;
	NET_STATE.has_angular_speed   = fis_zero(NET_STATE.State.angular_vel.square_magnitude());
	NET_STATE.has_linear_speed    = fis_zero(NET_STATE.State.linear_vel.square_magnitude());
};

// Sync States
bool CInventoryItemNetState::SyncActive()
{
	if (Item->parent_id() != -1)		return FALSE;
 	if (Item->m_just_after_spawn)		return TRUE;

	NET_STATE.not_freezed				= 
		Item->object().PPhysicsShell() &&
		Item->object().PPhysicsShell()->isEnabled();

	if (!NET_STATE.not_freezed)
		NET_STATE.m_freeze_time = Device.dwTimeGlobal ;
	
	if (NET_STATE.not_freezed) return		TRUE;

  	if (Device.dwTimeGlobal >= (NET_STATE.m_freeze_time + 3000) )
		return		FALSE;

	return TRUE; 
}

bool CInventoryItemNetState::SyncGlobal()
{
	return isGlobalUpdate;
}