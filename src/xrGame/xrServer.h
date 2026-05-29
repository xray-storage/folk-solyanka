#pragma once
// xrServer.h: interface for the xrServer class.
//
/////////////////////////////////////////////////////////////////////

#include "../xrNetServer/Net_Server.h"
#include "game_sv_base.h"
#include "id_generator.h"
#include "../xrEngine/mp_logging.h"
 
#include "xrClientsPool.h"
#include "script_event.h"

class CSE_Abstract;

const u32	NET_Latency		= 50;		// time in (ms)

// t-defs
typedef xr_hash_map<u16, CSE_Abstract*>	xrS_entities;

enum mapUpdates
{
	eNPC = 1,
	eActor = 2,
	eItem = 3,
	ePh = 4,
	eMonster = 5,
	eExplosivePhysicItem = 6,
	eUnsorted = 7,
	eTotal	  = 8,
	eTotalCmp = 9
};


class xrClientData	: public IClient
{
public:
	struct AdminRights
	{
		BOOL					m_has_admin_rights;
		u32						m_dwLoginTime;
	};

public:
	AdminRights					m_admin_rights;
		
	void						SetAdminRights(bool value);


	CSE_Abstract*				owner;
	BOOL						net_Ready;
	BOOL						net_Accepted;
	
	BOOL						net_PassUpdates;
	u32							net_LastMoveUpdateTime;
	
	game_PlayerState*			ps;
	struct
	{
		u8						m_maxPingWarnings;
		u32						m_dwLastMaxPingWarningTime;
	}m_ping_warn;
	
							xrClientData			();
	virtual					~xrClientData			();
	virtual void			Clear					();
};

// main
struct	svs_respawn
{
	u32		timestamp;
	u16		phantom;
};
IC bool operator < (const svs_respawn& A, const svs_respawn& B)	{ return A.timestamp<B.timestamp; }

class xrServer	: public NET_SERVER_CLASS
{
private:
	typedef NET_SERVER_CLASS inherited;

public:
	// critical-section
	
	xrCriticalSection			csEntity;
	xrCriticalSection			DelayedPackestCS;

	u32 update_30 = 0;
	u32 update_20 = 0;
	u32 update_10 = 0;
	u32 update_5 = 0;
	u32 update_1 = 0;
	u32 update_10sec = 0;

 	struct UpdatePacket
	{
		u16						EntityID;
		NET_Packet				Packet;
	};

public:
	u64		m_last_update_time	= 0;
	void	_stdcall			SendGameUpdateTo(IClient* client);
	void						SendUpdatesToAll();
	void						UpdateObjects();

private:
	// events
	xr_deque<ScriptEvent>				script_server_events;

	// Udates
 	xrS_entities						entities;
 	xr_vector<u16>						conn_spawned_ids;
	xr_vector<UpdatePacket>				m_update_packets;

	void								UpdateTimersUpdate();
	void								MakeUpdatePackets			();
	void								SendUpdatePacketsToAll		();
 
	// Delayed Packets Process ->
	struct DelayedPacket
	{
		ClientID		SenderID;
		NET_Packet		Packet;
		bool operator == (const DelayedPacket& other)
		{
			return SenderID == other.SenderID;
		}
	};

	xr_deque<DelayedPacket>		m_aDelayedPackets;
	void						ProceedDelayedPackets	();
	void						AddDelayedPacket		(NET_Packet& Packet, ClientID Sender);
	u32							OnDelayedMessage		(NET_Packet& P,		 ClientID sender);			// Non-Zero means broadcasting with "flags" as returned

	// <-
private:
	typedef 
		CID_Generator<
			u32,		// time identifier type
			u8,			// compressed id type 
			u16,		// id type
			u8,			// block id type
			u16,		// chunk id type
			0,			// min value
			u16(-2),	// max value
			256,		// block size
			u16(-1)		// invalid id
		> id_generator_type;

private:
	id_generator_type					m_tID_Generator;

protected:
	void					Server_Client_Check				(IClient* CL);
	void					PerformCheckClientsForMaxPing	();
public:
	game_sv_GameState*		game;
 
	void					Export_game_type		(IClient* CL);
	void					Perform_game_export		();
	BOOL					PerformRP				(CSE_Abstract* E);
	void					PerformMigration		(CSE_Abstract* E, xrClientData* from, xrClientData* to);
	
	IC void					clear_ids				()
	{
		m_tID_Generator		= id_generator_type();
	}
	IC u16					PerformIDgen			(u16 ID)
	{
		return				(m_tID_Generator.tfGetID(ID));
	}
	IC void					FreeID					(u16 ID, u32 time)
	{
		return				(m_tID_Generator.vfFreeID(ID, time));
	}

	void					Perform_connect_spawn				(CSE_Abstract* E, xrClientData* to, NET_Packet& P);
	void					Perform_transfer					(NET_Packet &PR, NET_Packet &PT, CSE_Abstract* what, CSE_Abstract* from, CSE_Abstract* to);
	void					Perform_reject						(CSE_Abstract* what, CSE_Abstract* from, int delta);
	void					Perform_destroy						(CSE_Abstract* tpSE_Abstract, u32 net_flags);

	CSE_Abstract*			Process_spawn						(NET_Packet& P, ClientID sender, BOOL bSpawnWithClientsMainEntityAsParent=FALSE, CSE_Abstract* tpExistedEntity=0);
	void					Process_update						(NET_Packet& P, ClientID sender);
	void					Process_save						(NET_Packet& P, ClientID sender);
	void					Process_event						(NET_Packet& P, ClientID sender);
	void					Process_event_ownership				(NET_Packet& P, ClientID sender, u32 time, u16 ID, BOOL bForced = FALSE);
	bool					Process_event_reject				(NET_Packet& P, const ClientID sender, const u32 time, const u16 id_parent, const u16 id_entity, bool send_message = true);
	void					Process_event_destroy				(NET_Packet& P, ClientID sender, u32 time, u16 ID, NET_Packet* pEPack);
	void					Process_event_activate				(NET_Packet& P, const ClientID sender, const u32 time, const u16 id_parent, const u16 id_entity, bool send_message = true);
	
	xrClientData*			SelectBestClientToMigrateTo			(CSE_Abstract* E, BOOL bForceAnother=FALSE);
	void					SendConnectResult					(IClient* CL, u8 res, u8 res1, char* ResultStr);
	void	__stdcall		SendConfigFinished					(ClientID const & clientId);
	void					SendProfileCreationError			(IClient* CL, char const * reason);
	void					AttachNewClient						(IClient* CL);
	virtual void			OnBuildVersionRespond				(IClient* CL, NET_Packet& P);
protected:
	xrClientsPool			m_disconnected_clients; 
 	virtual IClient*		new_client							( SClientConnectData* cl_data );
			void			RequestClientDigest					(IClient* CL);
  	
  
	void					SendConnectionData					(IClient* CL);
	void					OnChatMessage						(NET_Packet* P, xrClientData* CL);
	void					OnProcessClientMapData				(NET_Packet& P, ClientID const & clientID);

public:
	// constr / destr
	xrServer				();
	virtual ~xrServer		();

	// extended functionality
	virtual u32				OnMessage							(NET_Packet& P, ClientID sender);	// Non-Zero means broadcasting with "flags" as returned
			u32				OnMessageSync						(NET_Packet& P, ClientID sender);
	virtual void			OnCL_Connected						(IClient* CL);
	virtual void			OnCL_Disconnected					(IClient* CL);
 
	// Send Data
	virtual void			SendTo								(ClientID ID, NET_Packet& P, u32 dwFlags = DPNSEND_GUARANTEED, u32 dwTimeout = 0);
	virtual void			SendTo_LL							(ClientID ID, void* data, u32 size, u32 dwFlags=DPNSEND_GUARANTEED, u32 dwTimeout=0);
	virtual	void			SendBroadcast						(ClientID exclude, NET_Packet& P, u32 dwFlags=DPNSEND_GUARANTEED);

	// Pool
			void			GetPooledState						(xrClientData* xrCL);
			void			ClearDisconnectedPool				() { m_disconnected_clients.Clear(); };

	// client 
	virtual IClient*		client_Create						();								// create client info
 	virtual IClient*		client_Find_Get						(ClientID ID);					// Find earlier disconnected client
	virtual void			client_Destroy						(IClient* C);					// destroy client info

	// utilities
	CSE_Abstract*			entity_Create						(LPCSTR name);
	void					entity_Destroy						(CSE_Abstract *&P);
	u32						GetEntitiesNum						()			{ return entities.size(); };
	CSE_Abstract*			GetEntity							(u32 Num);
 	xrS_entities*			GetEntitys();

	xrClientData*			ID_to_client						(ClientID ID, bool ScanAll = false ) { return (xrClientData*)(NET_SERVER_CLASS::ID_to_client( ID, ScanAll)); }
	CSE_Abstract*			ID_to_entity						(u16 ID);

	// main
	virtual EConnect		Connect								(shared_str& session_name, GameDescriptionData & game_descr);
	virtual void			Disconnect							();
	virtual void			Update								();
	void					SLS_Default							();
	void					SLS_Clear							();
	void					SLS_Save							(IWriter&	fs);
	void					SLS_Load							(IReader&	fs);	
			shared_str		level_name							(const shared_str &server_options) const;
			shared_str		level_version						(const shared_str &server_options) const;
	static	LPCSTR			get_map_download_url				(LPCSTR level_name, LPCSTR level_version);

	void					create_direct_client				();
	BOOL					IsDedicated							() const	{return m_bDedicated;};
 	virtual bool			HasPassword							()	{ return false; }
	virtual bool			HasProtected						()	{ return false; }
   
	virtual void			GetServerInfo						( CServerInfo* si );
 public:
 	void					OnVoiceMessage						(NET_Packet& P, ClientID sender);

	// script events
private:
	void					OnScriptEvent(NET_Packet & P, ClientID sender);

public:
	ScriptEvent*			GetLastServerScriptEvent();
	void					PopLastServerScriptEvent();
	u32						GetSizeServerScriptEvent();
};
