#include "stdafx.h"
#include "xrServer.h"

#include "Level.h"
#include "PhysicObject.h"
#include "Artefact.h"
#include "Actor.h"

#include "xrServer_Objects.h"
#include "xrServer_Objects_ALife_Monsters.h"

extern xr_map<mapUpdates, u64> map_updates;

extern void UpdateNetStateInfo();
extern mapUpdates GetTypeUpdate(CGameObject* GO);
/***********************************************************************/
// --------------- CONNECTION SPAWN SYNC -------------------------------
/***********************************************************************/

// se7kills: Todo
// Необхоидмо записать все пакеты в 1 и сжать компрессией !
// GameNotworkingSockets : Сам разобьет на подпакеты      !

void xrServer::Perform_connect_spawn(CSE_Abstract* E, xrClientData* CL, NET_Packet& P)
{
	P.B.count = 0;

	// Затычка чтобы не повторялись ID
	xr_vector<u16>::iterator it = std::find(conn_spawned_ids.begin(), conn_spawned_ids.end(), E->ID);
	if (it != conn_spawned_ids.end())	return;
	conn_spawned_ids.push_back(E->ID);

	if (E->net_Processed)						return;
	if (E->s_flags.is(M_SPAWN_OBJECT_PHANTOM))	return;


	// Connectivity order
	CSE_Abstract* Parent = ID_to_entity(E->ID_Parent);
	if (Parent)
		Perform_connect_spawn(Parent, CL, P);

	// Process
	Flags16			save = E->s_flags;
	//-------------------------------------------------
	E->s_flags.set(M_SPAWN_UPDATE, TRUE);
	if (0 == E->owner)
	{
		// PROCESS NAME; Name this entity
		if (E->s_flags.is(M_SPAWN_OBJECT_ASPLAYER))
		{
			CL->owner = E;
 			E->set_name_replace(CL->ps->getName());
		}

		// Associate
		E->owner = CL;
		E->Spawn_Write(P, TRUE);
		E->UPDATE_Write(P);

		CSE_ALifeObject* object = smart_cast<CSE_ALifeObject*>(E);
 		if (!object->keep_saved_data_anyway())
			object->client_data.clear();
	}
	else
	{
		E->Spawn_Write(P, FALSE);
		E->UPDATE_Write(P);
	}
	//-----------------------------------------------------
	E->s_flags = save;
	SendTo(CL->ID, P, net_flags(TRUE, TRUE));
	E->net_Processed = TRUE;
}
 
void xrServer::SendConnectionData(IClient* _CL)
{
	conn_spawned_ids.clear();
	xrClientData* CL = (xrClientData*)_CL;

	// Replicate current entities on to this client
	for (auto& V : entities)
		V.second->net_Processed = FALSE;
 
	NET_Packet		P;
	for (auto& V : entities)
	{
		Perform_connect_spawn(V.second, CL, P);
	}

	SendConfigFinished(_CL->ID);

	Msg("* Sending Spawns to client");
};

/***********************************************************************/
// --------------- SENDING UPDATES OBJECTS -----------------------------
/***********************************************************************/
void _stdcall xrServer::SendGameUpdateTo(IClient* client)
{
	xrClientData* xr_client = static_cast<xrClientData*>(client);
	R_ASSERT(xr_client);

 	if (!xr_client->net_Ready) 	return;
	if (!HasBandwidth(client))	return;

	NET_Packet				Packet;
	u16 PacketType = M_UPDATE;
	Packet.w_begin(PacketType);
	game->net_Export_Update(Packet, xr_client->ID, xr_client->ID);
	SendTo(xr_client->ID, Packet, net_flags(FALSE, TRUE));
}
 
void xrServer::MakeUpdatePackets()
{
	OPTICK_EVENT("MakeUpdatePackets");

 	u32								position;
	m_update_packets.clear();
	
	// se7kills : Нужно лучше EmplaceBack (Быстрее будет копировать x2)
	// Оригенальный метод жрал 5-6мс (полный онлайн)
	// Убрал вообще memcmp c 3.3ms до 1,8 упало для 500+ нпс + кучи Items
	// При emplace_back() пустышки 40% (memcmp) всего если пихать emplace_back(UpdatePacket()) %70 !
  	for (auto ID = 0; ID < 0xffff; ID++)
	{ 
		CObject* Test = Level().Objects.net_Find(ID);
  		if (!Test)										continue;
		if (!Test->SyncActive())						continue;
		 

		UpdatePacket* NewPacket = &m_update_packets.emplace_back();
 	
		// write specific data
		NewPacket->Packet.w_u16(Test->ID());
		NewPacket->Packet.w_chunk_open8(position);

		Test->SyncWrite( &NewPacket->Packet) ;	// INET_PacketQuantized * Виртуальный метод для создания кастомных пакетов обновления с 256 Byte для 1го обьекта !
 			
		NewPacket->Packet.w_chunk_close8(position);
		NewPacket->EntityID = ID;
	} 
}

void xrServer::UpdateTimersUpdate()
{
	// Срань с временем происходит поэтому и так сделал 
	auto reset_if_invalid = [&](u32& update_time, u32 interval)
		{
			if (update_time <= Device.dwTimeGlobal || update_time - Device.dwTimeGlobal > interval * 2)
				update_time = Device.dwTimeGlobal + interval;
		};

	// send packets to client
	reset_if_invalid(update_30, 1000 / 30);
	reset_if_invalid(update_20, 1000 / 20);
	reset_if_invalid(update_10, 1000 / 10);
	reset_if_invalid(update_5, 1000 / 5);
	reset_if_invalid(update_1, 1000 / 1);

	reset_if_invalid(update_10sec, (1000 * 10));
}


#include "Compressor_ZLIB.h"
extern int CompressionEnabled;
extern void UpdateGameData();

void xrServer::SendUpdatePacketsToAll()
{
	OPTICK_EVENT("SendUpdatePacketsToAll");

	bool isUpdate30 = update_30 <= Device.dwTimeGlobal;	bool isUpdate20 = update_20 <= Device.dwTimeGlobal;
	bool isUpdate10 = update_10 <= Device.dwTimeGlobal;	bool isUpdate5 = update_5 <= Device.dwTimeGlobal;
	bool isUpdate1  = update_1 <= Device.dwTimeGlobal;	bool isUpdate10sec = update_10sec <= Device.dwTimeGlobal;

	for (auto client : net_players.getPlayers())
	{
		if (client->ID == GetServerClient()->ID || !client->flags.bConnected) continue; // 

		xrClientData* CL = static_cast<xrClientData*>(client);
		if (!CL || !CL->net_Accepted || !CL->owner)	continue;

		NET_Packet PacketUpdate;
		for (auto& PacketData : m_update_packets)
		{
			if (PacketData.Packet.B.count == 0) continue; // Для оптмизации на всякий поидее не должно быть !

			CGameObject* GO = (CGameObject*)  ( Level().Objects.net_Find( PacketData.EntityID ) );
			CObject* parent = GO->H_Parent() ? GO->H_Parent() : 0;

			// Distance  
			float distance = CL->owner->Position().distance_to(GO->H_Parent() ? parent->Position() : GO->Position());
			bool need_update = false;

			CActor* Actor = smart_cast<CActor*>(GO);
			if (Actor && !Actor->cast_actor_mp() )										need_update = false;
			else if (Actor && Actor->cast_actor_mp() )									need_update = true;
 			else if (GO->cast_stalker() || GO->cast_base_monster())
				need_update = 
				distance < 90 && isUpdate30 ||
				distance < 200 && isUpdate10 ||
				distance < 250 && isUpdate5 || isUpdate1;
			else if (GO->cast_inventory_item() || smart_cast<CPhysicObject*>(GO))
			{
				need_update = 
				distance < 15 && isUpdate10 || 
				distance < 120 && isUpdate5 ||  isUpdate1;

				if (GO->H_Parent()) need_update = isUpdate10sec;
			}
 			else
				need_update = true;

			if (need_update)
			{
				auto& packet = PacketData.Packet;

				map_updates[GetTypeUpdate(GO)] += packet.B.count;
				PacketUpdate.w(packet.B.get_data(), packet.B.count);
			}
		}
  
		NET_Packet PCmp;
		if (CompressionEnabled && CompressZLIB.CompressPacket(PacketUpdate, PCmp))
		{
			NET_Packet P;
			P.w_begin(M_COMPRESSED_UPDATE_OBJECTS);
			P.w_u16(PacketUpdate.B.count);
			P.w_u16(PCmp.B.count);
			P.w(PCmp.B.get_data(), PCmp.B.count);
			SendTo(client->ID, P, false);

			map_updates[eTotalCmp] += P.B.count;
		}
		else
		{
 			NET_Packet P;
			P.w_begin(M_UPDATE_OBJECTS);
			P.w(PacketUpdate.B.get_data(), PacketUpdate.B.count);
			SendTo(client->ID, P, false);

			map_updates[eTotal] += P.B.count;
		}
	}

	// Обновить таймеры вызова
	UpdateTimersUpdate();
}

void xrServer::SendUpdatesToAll()
{
	OPTICK_EVENT("Send Updates To All");
  	if ((Device.dwTimeGlobal - m_last_update_time) >= u32(1000 / psNET_ServerUpdate))
	{
		MakeUpdatePackets();
		SendUpdatePacketsToAll();
 		
		if (game->sv_force_sync)	
			Perform_game_export();
 		m_last_update_time = Device.dwTimeGlobal;
	}
}

void xrServer::Update()
{
	{
		OPTICK_EVENT("xrServer::Update Objects Info");
		// se7kills : Status
		UpdateNetStateInfo();
		UpdateObjects();
		UpdateGameData();
	}
 
	// Steam Socket Messages Garbager

	{
		OPTICK_EVENT("xrServer::Reciving Message");
  		ProcessMessages();
 	}


	OPTICK_EVENT("xrServer::Update Game");

   	ProceedDelayedPackets();
 
	game->ProcessDelayedEvent();
	game->Update();
	
	// game update
	SendUpdatesToAll();
	
	//sending game_update 
	for (auto& CLIENT : net_players.getPlayers())
 		SendGameUpdateTo(CLIENT);
    
	if (game->sv_force_sync)
		Perform_game_export();

  	//-----------------------------------------------------
	PerformCheckClientsForMaxPing();
 }
