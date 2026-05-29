#pragma once

struct AccountData
{
	string256 login;
	string256 password;
	bool admin;
	int Leader;
	u8 Team;
};

struct GamePLayerStateInfo
{
	Fvector pos;
	u32 GameID;
	u8  team;
	u32 Money;
	
	// NEW 
	u32 MPSquadID;
	bool is_speaking;
	bool is_leader;
	bool team_leading;
	bool isReady;
	bool isDead;

 
	string256 m_player_id;
	string256 m_player_name;
	string256 m_player_login;
	string256 m_player_save;
	string256 m_player_password;
	string256 GameID_RealSection;
};