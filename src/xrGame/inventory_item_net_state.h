#pragma once
#include "PHNetState.h"

class CInventoryItem;

struct SnapshotState
{
	SPHNetState State;

	u8 num_sync_items;

	bool has_state_enable = false;
	bool has_linear_speed = false;
	bool has_angular_speed = false;
	bool has_parrent = false;


	bool not_freezed = false;
	u32 m_freeze_time = 0;
};

class CInventoryItemNetState
{
	SnapshotState SNAPSHOT, NET_STATE;
	// Item 
	CInventoryItem* Item = nullptr;


public:
	CInventoryItemNetState(CInventoryItem* I) { Item = I; };
	~CInventoryItemNetState() { Item = nullptr; };

	void state_read(NET_Packet* P);
	void state_write(NET_Packet* P);

	void get_state();
	void fill_state();

	bool isGlobalUpdate = false;

	bool SyncActive();
	bool SyncGlobal();
};