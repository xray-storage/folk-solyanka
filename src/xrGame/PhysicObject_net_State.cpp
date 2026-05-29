#include "StdAfx.h"
#include "PhysicObject_net_State.h"

#include "script_game_object.h"
#include "doors.h"

#include "Level.h"
#include "GameObject.h"
#include "..\xrPhysics\PhysicsShell.h"
#include "PhysicObject.h"
#include "xrServer_Objects_ALife.h"
 
#include "../xrServerEntities/PHNetState.h"
#include "../xrServerEntities/PHSynchronize.h"

#define XFORM_VPUSH_1(FORM) \
FORM._11, FORM._12, FORM._13, FORM._14 \

#define XFORM_VPUSH_2(FORM) \
FORM._21, FORM._22, FORM._23, FORM._24 \

#define XFORM_VPUSH_3(FORM) \
FORM._31, FORM._32, FORM._33, FORM._34 \

#define XFORM_VPUSH_4(FORM) \
FORM._41, FORM._42, FORM._43, FORM._44 \

#include "HUDManager.h"

void GetPlayerHUD_Selected(CGameFont* font)
{
	font->SetColor(color_rgba(128, 128, 255, 255));

	CObject* O = HUD().GetCurrentRayQuery().O;
	if (!O)
		return;

	font->OutNext("Object: %s", O->cName());
	font->OnRender();

	CPhysicObject* ph_object = smart_cast<CPhysicObject*>(O);
	if (!ph_object)
		return;

	CPhysicsShell* shell = ph_object->m_pPhysicsShell;
	if (!shell)
		return;

	font->OutNext("Active: %d", shell->isActive());
	// DOOOR STATE
	font->OutNext("Door: %d, DoorPSize: %d", ph_object->state_network.DoorState, ph_object->state_network.door_packet.B.count);

	font->OnRender();

	int count = shell->get_ElementsNumber();
	if (count == 0)
		return;

	for (auto SyncID = 0; SyncID < count; SyncID++)
	{
		SPHNetState state;
		shell->get_ElementSync(SyncID)->get_State(state);

		font->OutNext("--SYNC[%d]--", SyncID);
		font->OutNext("PH_Sync Pos[%.2f, %.2f, %.2f], Q[%.2f, %.2f, %.2f, %.2f] \n", VPUSH(state.position), VPUSH(state.quaternion), state.quaternion.w);
		font->OutNext("PH_Sync Force[%.2f, %.2f, %.2f], Torque[%.2f, %.2f, %.2f]  \n", VPUSH(state.force), VPUSH(state.torque));
		font->OutNext("PH_Sync Speed Linear[%.2f, %.2f, %.2f], Angular[%.2f, %.2f, %.2f]  \n", VPUSH(state.linear_vel), VPUSH(state.angular_vel));

		//font->OutNext("--XFORM[%d] --", SyncID);

		// Fmatrix M = shell->get_ElementByStoreOrder(SyncID)->mXFORM;
		// 
		// font->OutNext("1[%.3f,%.3f,%.3f,%.3f] \n", XFORM_VPUSH_1(M));
		// font->OutNext("2[%.3f,%.3f,%.3f,%.3f] \n", XFORM_VPUSH_2(M));
		// font->OutNext("3[%.3f,%.3f,%.3f,%.3f] \n", XFORM_VPUSH_3(M));
		// font->OutNext("4[%.3f,%.3f,%.3f,%.3f] \n", XFORM_VPUSH_4(M));
	}
}

// State
void CPhysicStorage::SyncPhysic::WritePacket(NET_Packet* Packet)
{
  	bool  angular  = !fis_zero(angular_vel.square_magnitude());
	bool  lieanear = !fis_zero(linear_vel.square_magnitude());
	Packet->w_bits(enabled, 1);
	Packet->w_bits(angular, 1);
	Packet->w_bits(lieanear, 1);

	if (angular)
	{
		Packet->w_bits_float_q8(linear_vel.x, -32, 32);
		Packet->w_bits_float_q8(linear_vel.y, -32, 32);
		Packet->w_bits_float_q8(linear_vel.z, -32, 32);
 	}

	if (lieanear)
	{
		Packet->w_bits_float_q8(angular_vel.x, -32, 32);
		Packet->w_bits_float_q8(angular_vel.y, -32, 32);
		Packet->w_bits_float_q8(angular_vel.z, -32, 32);
 	}

	Packet->w_bits_float_q8(quaternion.x, -1, 1);
	Packet->w_bits_float_q8(quaternion.y, -1, 1);
	Packet->w_bits_float_q8(quaternion.z, -1, 1);
	Packet->w_bits_float_q8(quaternion.w, -1, 1);

	Packet->w_vec3_bits(position);
}

void CPhysicStorage::SyncPhysic::ReadPacket(NET_Packet* Packet)
{
 	bool  angular, lieanear;
	Packet->r_bits(enabled, 1);
	Packet->r_bits(angular, 1);
	Packet->r_bits(lieanear, 1);
  
	if (lieanear)
	{
		Packet->r_bits_float_q8(linear_vel.x, -32, 32);
		Packet->r_bits_float_q8(linear_vel.y, -32, 32);
		Packet->r_bits_float_q8(linear_vel.z, -32, 32);
 	}
	else
	{
		linear_vel.set(0, 0, 0);
	}

	if (angular)
	{
		Packet->r_bits_float_q8(angular_vel.x, -32, 32);
		Packet->r_bits_float_q8(angular_vel.y, -32, 32);
		Packet->r_bits_float_q8(angular_vel.z, -32, 32);
 	}
	else
	{
		angular_vel.set(0, 0, 0);
	}

	Packet->r_bits_float_q8(quaternion.x, -1, 1);
	Packet->r_bits_float_q8(quaternion.y, -1, 1);
	Packet->r_bits_float_q8(quaternion.z, -1, 1);
	Packet->r_bits_float_q8(quaternion.w, -1, 1);
	Packet->r_vec3_bits(position);
 
	force.set(0.f, 0.f, 0.f);
	torque.set(0.f, 0.f, 0.f);
}


void CPhysicStorage::state_write(NET_Packet* P)
{
	// Выключено на сингле 
	P->w_bits(SyncActive, 1);
	P->w_bits(DoorState, 1);
	P->w_bits(current_state.count, 1);
	 
 	// BONES
	if (SyncActive && current_state.count > 0)
		current_state.State.WritePacket(P);

	P->w_bit_flush();
}
 
void CPhysicStorage::state_read(NET_Packet* P)
{
	P->r_bits(SyncActive, 1);
	P->r_bits(DoorState, 1);
	P->r_bits(current_state.count, 1);

  	if (SyncActive && current_state.count > 0)
	{
		current_state.State.ReadPacket(P);
		current_state.dwTimeStamp = Device.dwTimeGlobal;

		current_state.State.previous_position = current_state.State.position;
		current_state.State.previous_quaternion = current_state.State.quaternion;
	}

	P->r_bit_align();
}


// TODO NOT USED ))) (IN ORIGINAL GAME)
void CPhysicStorage::CalculateInterpolationParams()
{
	if (physic_object->m_pPhysicsShell)
		physic_object->m_pPhysicsShell->NetInterpolationModeON();
}

void CPhysicStorage::Interpolate()
{
	//simple linear interpolation...

	if (!(physic_object && physic_object->PPhysicsShell()))
		return;

	bool has_door = physic_object->PPhysicsShell()->get_Joint("door");

	if (!has_door)
		if (!physic_object->H_Parent() && physic_object->getVisible() && physic_object->m_pPhysicsShell && OnClient() && NET_IItem.size())
		{
			SyncPhysic newState = NET_IItem.front().State;
			if (NET_IItem.size() >= 2)
			{
				float ret_interpolate = interpolate_states(NET_IItem.front(), NET_IItem.back(), newState);

				if (ret_interpolate >= 1.f)
				{
					NET_IItem.pop_front();
					if (physic_object->m_activated)
					{
						physic_object->processing_deactivate();
						physic_object->m_activated = false;
					}
				}
			}

			// APPLY POS
			physic_object->PHGetSyncItem(0)->set_State(newState.GetPhysicState());
		}
}

float CPhysicStorage::interpolate_states(net_update_PItem const& first, net_update_PItem const& last, SyncPhysic& current)
{
	float ret_val = 0.f;
	u32 CurTime = Device.dwTimeGlobal;

	if (CurTime == last.dwTimeStamp)
		return 0.f;

	float factor = float(CurTime - last.dwTimeStamp) / float(last.dwTimeStamp - first.dwTimeStamp);

	ret_val = factor;
	if (factor > 1.f)
	{
		factor = 1.f;
	}
	else if (factor < 0.f)
	{
		factor = 0.f;
	}

	{
		current.position.x = first.State.position.x + (factor * (last.State.position.x - first.State.position.x));
		current.position.y = first.State.position.y + (factor * (last.State.position.y - first.State.position.y));
		current.position.z = first.State.position.z + (factor * (last.State.position.z - first.State.position.z));
		current.previous_position = current.position;

		current.quaternion.slerp(first.State.quaternion, last.State.quaternion, factor);
		current.previous_quaternion = current.quaternion;
	}

	return ret_val;
}

// CLIENT DATA
extern int OFF_PHYSIC_SYNC = 0;

void CPhysicStorage::fill_state()
{
	// Выключено на сингле 
	if (physic_object->H_Parent() || !physic_object->m_pPhysicsShell || OFF_PHYSIC_SYNC)
	{
		// NO SYNC
		SyncActive = false;
		return;
	}

	// SYNC	
	SyncActive = true;

	if (auto DoorJoint = physic_object->PPhysicsShell()->get_Joint("door"))
	{
		DoorState = true;
		//door_packet.write_start();
		//physic_object->PPhysicsShell()->net_ExportDoor(door_packet);

		current_state.count = 0;
		return;
	}

	current_state.count = physic_object->PPhysicsShell()->get_ElementsNumber();
	if (current_state.count > 1)
		current_state.count = 1;

	if (auto sync = physic_object->PHGetSyncItem(0))
	{
		SPHNetState State;
		sync->get_State(State);
		current_state.State.GetFromPhysicState(State);
	}
	else
	{
		current_state.State.position.set(physic_object->Position());
	}
}

void CPhysicStorage::get_state()
{
	if (physic_object->Local())	// Считать все о то будет плохо
		return;

	if (DoorState)
	{
		if (!physic_object->m_activated)
		{
			physic_object->processing_activate();
			physic_object->m_activated = true;
		}

		return;
	}

	if (current_state.count > 0)
	{
		Level().AddObject_To_Objects4CrPr(physic_object);
		NET_IItem.push_back(current_state);

		while (NET_IItem.size() > 2)
		{
			NET_IItem.pop_front();
		}
	}


	if (!physic_object->m_activated)
	{
		physic_object->processing_activate();
		physic_object->m_activated = true;
	}
}

bool CPhysicStorage::GetActive()
{
	// Выключено на сингле 
	if (physic_object->H_Parent() || !physic_object->m_pPhysicsShell)
  		return false;
 
	// SYNC
	bool EnableSync = false;
	if (LastUpdated < Device.dwTimeGlobal)
	{
		EnableSync = true;
		LastUpdated = Device.dwTimeGlobal + Random.randI(6000, 10000);
	}
	
  	return physic_object->PPhysicsShell()->isEnabled() || EnableSync;
}
