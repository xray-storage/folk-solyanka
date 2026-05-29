#pragma once

class XRNETSERVER_API INetQueue
{
	xrCriticalSection		cs;
	xr_deque<NET_Packet*>	ready;
	xr_vector<NET_Packet*>	unused;
public:
	INetQueue();
	~INetQueue();

	NET_Packet*			CreateNewPacket();
 	NET_Packet*			Retreive();
	void				Release();
	inline void			Lock() { cs.lock(); };
	inline void			Unlock() { cs.unlock(); };
};
