#pragma once

#pragma warning(push)
#pragma warning(disable:4995)
#include "GameNetworkingSockets/steam/steamnetworkingsockets.h"
#include "GameNetworkingSockets/steam/isteamnetworkingutils.h"
#pragma warning(pop)

class CSteamMasterServer
{
protected:
 	HSteamNetPollGroup            m_hPollGroupAutorize = k_HSteamListenSocket_Invalid;

public:
	CSteamMasterServer();
	~CSteamMasterServer();

protected:

};

