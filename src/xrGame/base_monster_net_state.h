#pragma once
#include "xrServer_Space.h"

struct ThreadSafeMonsterState
{
	// Sync Stuff
	bool isAlive = false;
	bool HasPhysicSync = false;
	bool HasAnimNoLoop = false;
	bool HasCustomFlag = false;
	bool HasSoundToPlay = false;
	bool HasSoundToPlayDelay = false;

	u8 custom_flag;
	u8  SoundType;
	u32 sound_delay = 0;

 	float health;

	Fvector physic_position;
	bool    physic_enabled;
	u32		dwPhysicTime;

	SRotation fv_direction;

	u16 u_motion_idx;
};

class CBaseMonster_Net_State
{
	CBaseMonster* Monster = nullptr;
public:
	ThreadSafeMonsterState NET_STATE;

 	CBaseMonster_Net_State(CBaseMonster* O) { Monster = O; }

	void get_state();
	void fill_state();

	void state_read(NET_Packet* P);
	void state_write(NET_Packet* P);

	bool isGlobalUpdate= false;

	bool SyncActive();
	bool SyncGlobal();
};