#pragma once
#include "NET_Common.h"
#include "GameNetworkingSockets/steam/steamnetworkingtypes.h"

// Direct Play defines

#define DPNSEND_SYNC							DPNOP_SYNC
#define DPNSEND_NOCOPY							0x0001
#define DPNSEND_NOCOMPLETE						0x0002
#define DPNSEND_COMPLETEONPROCESS				0x0004
#define DPNSEND_GUARANTEED						0x0008
#define DPNSEND_NONSEQUENTIAL					0x0010
#define DPNSEND_NOLOOPBACK						0x0020
#define DPNSEND_PRIORITY_LOW					0x0040
#define DPNSEND_PRIORITY_HIGH					0x0080

#pragma pack(push,1)

#define	DPNSEND_IMMEDIATELLY				0x0100

IC u32	net_flags	(BOOL bReliable=FALSE, BOOL bSequental=TRUE, BOOL bHighPriority=FALSE, 
					 BOOL bSendImmediatelly = FALSE)
{
	return 
		(bReliable?DPNSEND_GUARANTEED:DPNSEND_NOCOMPLETE) | 
		(bSequental?0:DPNSEND_NONSEQUENTIAL) | 
		(bHighPriority?DPNSEND_PRIORITY_HIGH:0) |
		(bSendImmediatelly?DPNSEND_IMMEDIATELLY:0)
		;
}

IC int convert_flags_for_steam(u32 flags)
{
	int steam_flags;
	bool bReliable = (flags & DPNSEND_GUARANTEED);
	bool bHighPriority = (flags & DPNSEND_PRIORITY_HIGH);

	if (bReliable)
	{
		steam_flags = (!bHighPriority) ? k_nSteamNetworkingSend_Reliable : k_nSteamNetworkingSend_ReliableNoNagle | k_nSteamNetworkingSend_NoDelay;
	}
	else
	{
		steam_flags = k_nSteamNetworkingSend_UnreliableNoDelay;
 	}

	// Ignore
	//bool bSequental = !(flags & DPNSEND_NONSEQUENTIAL);
	// Ignore because it is a custom realization
	//bool bSendImmediatelly = (flags & DPNSEND_IMMEDIATELLY);

	return steam_flags;
}

struct	MSYS_CONFIG
{
	u32			sign1;
	u32			sign2;

	u32 tmp;		// Для смены размера пакета
};

struct	MSYS_PING
{
	u32			sign1;
	u32			sign2;
	u32			dwTime_ClientSend;
	u32			dwTime_Server;
	u32			dwTime_ClientReceive;

	u32 tmp;		// Для смены размера пакета
};

#define SIGN1 0x32122321
#define SIGN2 0x23321233

struct	MSYS_CLIENT_DATA
{
 	u32 sign1;
	u32 sign2;

	string64		name;
	string64		pass;
	u32				process_id;

	u64				autorize_key;
};

struct	MSYS_GAME_DESCRIPTION
{
  u32 sign1; 
  u32 sign2; 

  GameDescriptionData data;

  u64				autorize_key;
};

#pragma pack(pop)
