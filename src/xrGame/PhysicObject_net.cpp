#include "stdafx.h"
#include "PhysicObject.h"
#include "Level.h"
#include "../xrPhysics/PhysicsShell.h"
#include "xrServer_Objects_ALife.h"

// RENDER
#include "../Include/xrRender/Kinematics.h"
#include "../Include/xrRender/KinematicsAnimated.h"


// network synchronization ----------------------------
void CPhysicObject::net_Export(NET_Packet& P)
{
	if (this->H_Parent() || IsGameTypeSingle())
	{
		P.w_u8(0);
		return;
	}

	CPHSynchronize* pSyncObj = NULL;
	SPHNetState								State;
	pSyncObj = this->PHGetSyncItem(0);

	if (pSyncObj && !this->H_Parent())
		pSyncObj->get_State(State);
	else
		State.position.set(this->Position());
 
	CSE_ALifeObjectPhysic::mask_num_items			num_items;
	num_items.mask = 0;
	u16						temp = this->PHGetSyncItemsNumber();
	R_ASSERT(temp < (u16(1) << 5));
	num_items.num_items = u8(temp);

	if (State.enabled)									num_items.mask |= CSE_ALifeObjectPhysic::inventory_item_state_enabled;
	if (fis_zero(State.angular_vel.square_magnitude()))	num_items.mask |= CSE_ALifeObjectPhysic::inventory_item_angular_null;
	if (fis_zero(State.linear_vel.square_magnitude()))	num_items.mask |= CSE_ALifeObjectPhysic::inventory_item_linear_null;
 
	P.w_u8(num_items.common);

	P.w_vec3(State.force);
	P.w_vec3(State.torque);
	P.w_vec3(State.position);

	float					magnitude = _sqrt(State.quaternion.magnitude());
	if (fis_zero(magnitude)) {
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

	if (!(num_items.mask & CSE_ALifeObjectPhysic::inventory_item_angular_null)) {
		P.w_float(State.angular_vel.x);
		P.w_float(State.angular_vel.y);
		P.w_float(State.angular_vel.z);
	}

	if (!(num_items.mask & CSE_ALifeObjectPhysic::inventory_item_linear_null)) {
		P.w_float(State.linear_vel.x);
		P.w_float(State.linear_vel.y);
		P.w_float(State.linear_vel.z);
	}

	P.w_u8(PPhysicsShell()->isEnabled());	//freezed or not
};

void CPhysicObject::net_Import(NET_Packet& P)
{
	// На серере не вызывается на клиенте теперь своя обработка SyncWrite, SyncRead
	// R_ASSERT(Local());

	Debug.LogStackTrace("CPhysicObject net_import");
}

// Реальная синхронизация обьекта по сети
void CPhysicObject::SyncWrite(NET_Packet* P)
{
	state_network.fill_state();
	state_network.state_write(P);
}

void CPhysicObject::SyncRead(NET_Packet* P)
{
	state_network.state_read(P);
	state_network.get_state();
}

bool CPhysicObject::SyncActive()
{
	return state_network.GetActive();
}


//-----------
void CPhysicObject::PH_B_CrPr()
{
};
void CPhysicObject::PH_I_CrPr()		// actions & operations between two phisic prediction steps
{
};
void CPhysicObject::PH_A_CrPr()
{
	if (m_just_after_spawn)
	{
 		IKinematics* K = Visual()->dcast_PKinematics();
 		if (!PPhysicsShell())  return; 

		if (!PPhysicsShell()->isFullActive())
		{
			K->CalculateBones_Invalidate();
			K->CalculateBones(TRUE);
		}
		PPhysicsShell()->GetGlobalTransformDynamic(&XFORM());
		K->CalculateBones_Invalidate();
		K->CalculateBones(TRUE);

		spatial_move();
		m_just_after_spawn = false;

		PPhysicsShell()->get_ElementByStoreOrder(0)->Fix();
		PPhysicsShell()->SetIgnoreStatic();
	}
};
