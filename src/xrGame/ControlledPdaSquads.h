#pragma once

struct SquadData
{
	Fvector Position;
	u32 ID_Squad;
	bool RushMode;

	shared_str m_squad_section;
 	shared_str m_level_name;
	shared_str m_faction;

	u32 ID_AssignedTarget;
	u32 ID_CurrentTarget;
	u8 Population;

	void Serialize(NET_Packet& P)
	{
		P.w_u32(ID_Squad);
		P.w_u32(ID_AssignedTarget);
		P.w_u32(ID_CurrentTarget);
		P.w_u8(Population);
		P.w_u8(RushMode);

		P.w_vec3(Position);
		P.w_stringZ(m_squad_section);
		P.w_stringZ(m_level_name);
		P.w_stringZ(m_faction);
	}

	void DeSerialize(NET_Packet& P)
	{
		P.r_u32(ID_Squad);
		P.r_u32(ID_AssignedTarget);
		P.r_u32(ID_CurrentTarget);
		P.r_u8(Population);
		P.r_u8((u8&)RushMode);

		P.r_vec3(Position);
		P.r_stringZ(m_squad_section);
		P.r_stringZ(m_level_name);
		P.r_stringZ(m_faction);
	}
};

struct SmartTerrainData
{
	u32 ID;
	Fvector Position;

	shared_str custom_name;
	shared_str smart_name;

	u32 count_npc;
 	xr_vector<u16> squad_ids;
	shared_str CommunityControlled;

	void Serialize(NET_Packet& P)
	{
		P.w_u32(ID);
		P.w_u32(count_npc);
  		P.w_stringZ(custom_name);
		P.w_stringZ(smart_name);
 		P.w_stringZ(CommunityControlled);
	}

	void DeSerialize(NET_Packet& P)
	{
		P.r_u32(ID);
		P.r_u32(count_npc);
		P.r_stringZ(custom_name);
		P.r_stringZ(smart_name);
		P.r_stringZ(CommunityControlled);
	}
};

class ControlledSquads
{
// squads:
	xr_vector<SquadData> list_squads_selected;
	xr_vector<SquadData> list_squads_online;
	xr_vector<SquadData> list_squads_offline;

// smarts:
	xr_vector<SmartTerrainData> list_smarts;
	u64 LastDwTimeUpdate = 0;
// squads:
public:
	void AddToSquads(SquadData& Squad);
	void RemoveFromSquads(SquadData& SquadID);
 
 


// All together
public:
	void SyncronizeAlifeSM_SQ();
	void Syncronize_client(NET_Packet& P);

	ControlledSquads::ControlledSquads()  { LastDwTimeUpdate = 0; };
	ControlledSquads::~ControlledSquads() 
	{
		//destructor 
	};
 	// ControlledSquads::~ControlledSquads() = delete;
};