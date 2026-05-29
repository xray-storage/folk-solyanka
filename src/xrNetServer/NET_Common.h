#pragma once
//==============================================================================

struct GameDescriptionData
{
	string128	map_name = "";
	string128	map_version = "";
	string512	download_url = "";
	string512   alifespawn = "";
};

#define	GAMESPY_QR2_BASEPORT				5445

#define START_PORT							0
#define END_PORT							65535
#define START_PORT_LAN						GAMESPY_QR2_BASEPORT
#define START_PORT_LAN_SV					START_PORT_LAN + 1
#define START_PORT_LAN_CL					START_PORT_LAN + 2
#define END_PORT_LAN						START_PORT_LAN + 250//GameSpy only process 500 ports

//==============================================================================

struct SClientConnectData
{
	ClientID		clientID;
	string64		name;
	string64		pass;
	u32				process_id;

	SClientConnectData()
	{
		name[0] = pass[0] = 0;
		process_id = 0;
	}
};
