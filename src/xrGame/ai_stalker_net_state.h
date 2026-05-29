#pragma once
#include "../Include/xrRender/animation_motion.h"
#include "sight_manager.h"

class CAI_Stalker;

struct MotionData
{
	u8 ClientApplyID = 0;
	u8 MotionApplyID = 0;
 	u16 idx;
	u16 slot;

	bool Mixing;
	bool Loop;
	bool valid = false;
};

struct StateThreadSafe
{
	// PHysicState
 	Fvector physics_position;
	bool	physics_state_enabled;
	u32		dwTimeStamp;

	u8 phSyncFlag;

	u16 u_active_item;
	u8 u_active_slot;
	bool u_active_strapped;

	bool Alive;
 	float f_health;

	SRotation oTorso;
	SRotation oHead;
	 
  	MotionData m_torso; 
	MotionData m_head;  
	MotionData m_legs;  
 	MotionData m_script;
	MotionData m_global;

	// CSightManager::aiming_type m_aiming_type;
	// shared_str m_aiming_anim;
	// CSightManager::animation_frame_type m_aiming_frame;
};

class CAi_Stalker_net_state
{
	CAI_Stalker* Stalker = nullptr;

public:
 	StateThreadSafe NET_STATE;
 	
 	CAi_Stalker_net_state(CAI_Stalker* st) 
	{
		Stalker = st; 

		NET_STATE.f_health = 1.0f;
		NET_STATE.u_active_slot = 0;
		NET_STATE.physics_position.set(0, 0, 0);
 
		NET_STATE.oTorso = { 0,0,0 };
		NET_STATE.oHead = { 0,0,0 };

		NET_STATE.phSyncFlag = false;
	};

	void    fill_state();
	void	get_state();

	void	state_write(NET_Packet* packet);
	void	state_read(NET_Packet* packet);
	

	bool isGlobalUpdate = false;

	bool SyncActive();
	bool SyncGlobal();
};



