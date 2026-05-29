#include "StdAfx.h"
#include "inventory_item.h"
#include "Level.h"
#include "../xrPhysics/PhysicsShell.h"


// se7kills: Оригенальный net_export (Нужен для коректной работы с all.spawn, saves)

void CInventoryItem::net_Import_PH_Params(NET_Packet& P, net_update_IItem& N, mask_inv_num_items& num_items)
{
	P.r_vec3(N.State.force);
	P.r_vec3(N.State.torque);
	P.r_vec3(N.State.position);

	P.r_float(N.State.quaternion.x);
	P.r_float(N.State.quaternion.y);
	P.r_float(N.State.quaternion.z);
	P.r_float(N.State.quaternion.w);

	N.State.enabled = num_items.mask & CSE_ALifeInventoryItem::inventory_item_state_enabled;

	if (!(num_items.mask & CSE_ALifeInventoryItem::inventory_item_angular_null))
	{
		N.State.angular_vel.x = P.r_float();
		N.State.angular_vel.y = P.r_float();
		N.State.angular_vel.z = P.r_float();
	}
	else
		N.State.angular_vel.set(0.f, 0.f, 0.f);

	if (!(num_items.mask & CSE_ALifeInventoryItem::inventory_item_linear_null)) {
		N.State.linear_vel.x = P.r_float();
		N.State.linear_vel.y = P.r_float();
		N.State.linear_vel.z = P.r_float();
	}
	else
		N.State.linear_vel.set(0.f, 0.f, 0.f);

	N.State.previous_position = N.State.position;
	N.State.previous_quaternion = N.State.quaternion;
}

void CInventoryItem::net_Export_PH_Params(NET_Packet& P, SPHNetState& State, mask_inv_num_items& num_items)
{
	P.w_vec3(State.force);
	P.w_vec3(State.torque);
	P.w_vec3(State.position);

	float					magnitude = _sqrt(State.quaternion.magnitude());
	if (fis_zero(magnitude))
	{
		magnitude = 1;
		State.quaternion.x = 0.f;
		State.quaternion.y = 0.f;
		State.quaternion.z = 1.f;
		State.quaternion.w = 0.f;
	}

	P.w_float(State.quaternion.x);
	P.w_float(State.quaternion.y);
	P.w_float(State.quaternion.z);
	P.w_float(State.quaternion.w);

	if (!(num_items.mask & CSE_ALifeInventoryItem::inventory_item_angular_null))
	{
		P.w_float(State.angular_vel.x);
		P.w_float(State.angular_vel.y);
		P.w_float(State.angular_vel.z);
	}

	if (!(num_items.mask & CSE_ALifeInventoryItem::inventory_item_linear_null))
	{
		P.w_float(State.linear_vel.x);
		P.w_float(State.linear_vel.y);
		P.w_float(State.linear_vel.z);
	}
}

void CInventoryItem::net_Import(NET_Packet& P)
{
	u8							NumItems = 0;
	NumItems = P.r_u8();
	if (!NumItems) return;

	mask_inv_num_items			num_items;
	num_items.common = NumItems;
	NumItems = num_items.num_items;

	net_update_IItem			N;
	N.dwTimeStamp = Device.dwTimeGlobal;

	net_Import_PH_Params(P, N, num_items);
	////////////////////////////////////////////
	P.r_u8();	//active (not freezed ot not)

	if (this->cast_game_object()->Local())		return;

	net_updateInvData* p = NetSync();
	Level().AddObject_To_Objects4CrPr(m_object);
	p->NET_IItem.push_back(N);

	while (p->NET_IItem.size() > 2)
	{
		p->NET_IItem.pop_front();
	}

	if (!m_activated)
	{
		object().processing_activate();
		m_activated = true;
	}
};

void CInventoryItem::net_Export(NET_Packet& P)
{
	//copy from CPhysicObject
	if (object().H_Parent() || IsGameTypeSingle())
	{
		P.w_u8(0);
		return;
	}

	CPHSynchronize* pSyncObj = NULL;
	SPHNetState								State;
	pSyncObj = object().PHGetSyncItem(0);

	if (pSyncObj && !object().H_Parent())
		pSyncObj->get_State(State);
	else
		State.position.set(object().Position());


	mask_inv_num_items			num_items;
	num_items.mask = 0;
	u16						temp = object().PHGetSyncItemsNumber();
	R_ASSERT(temp < (u16(1) << 5));
	num_items.num_items = u8(temp);

	if (State.enabled)									num_items.mask |= CSE_ALifeInventoryItem::inventory_item_state_enabled;
	if (fis_zero(State.angular_vel.square_magnitude()))	num_items.mask |= CSE_ALifeInventoryItem::inventory_item_angular_null;
	if (fis_zero(State.linear_vel.square_magnitude()))	num_items.mask |= CSE_ALifeInventoryItem::inventory_item_linear_null;

	P.w_u8(num_items.common);
	if (!num_items.common)		return;

	net_Export_PH_Params(P, State, num_items);

	bool not_freezed = object().PPhysicsShell() && object().PPhysicsShell()->isEnabled();
	P.w_u8(not_freezed);	//not freezed
};


// ------------------
void CInventoryItem::SyncWrite(NET_Packet* P)
{
//	state_network.fill_state();
	state_network.state_write(P);
}


void CInventoryItem::SyncRead(NET_Packet* P)
{
	state_network.state_read(P);
	state_network.get_state();
}

bool CInventoryItem::SyncActive()
{
	return state_network.SyncActive();
}