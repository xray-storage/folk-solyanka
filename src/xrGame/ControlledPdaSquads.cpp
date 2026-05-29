#include "StdAfx.h"
#include "ControlledPdaSquads.h"

// Alife - Space
#include "ai_space.h"
#include "alife_simulator.h"
#include "alife_object_registry.h"
#include "xrServer_Objects_ALife.h"
#include "xrServer_Objects_ALife_Monsters.h"

// se7kills: 
// Нужно для больших обьемов по сети перекидывать x5-6 Сжатие 20кб > 4кб
// Хорошо пакует прям большой пакет обновлений в секунду
// Не говоря что можно еще побитовые приколы намутить 
#include "Compressor_ZLIB.h"	
#include "Level.h"
#include "xrServer.h"
#include "game_sv_freemp.h"

// Add - Remove
void ControlledSquads::AddToSquads(SquadData& Squad)
{
 	list_squads_selected.push_back(Squad);
}

void ControlledSquads::RemoveFromSquads(SquadData& Squad)
{
	auto it = std::find_if(list_squads_selected.begin(), list_squads_selected.end(), [&](const SquadData test) { return test.ID_Squad == Squad.ID_Squad; });
	if (it != list_squads_selected.end())
		list_squads_selected.erase(it);
}

enum TypeOfStructure
{
	eSquad = 1,
	eSmartTerrain = 2
};

void ControlledSquads::Syncronize_client(NET_Packet& P)
{
	u32 CmpSize		= P.r_u32();
	u32 PuncSize	= P.r_u32();

	NET_Packet Pcmp(CmpSize);			// Алокация под размер
	Pcmp._read_other(P, CmpSize);	// можно передать предрасчет !
 	 
	NET_Packet steam_packet(PuncSize);  // передаем размер буфера ! 
	steam_packet.B.count  = PuncSize;
 
	if (!CompressZLIB.DecompressPacket(steam_packet, P)) { Msg("Cannot Decompress update packet ! (%u b) ", P.B.count); return; }

	Msg("Packet Recived : cmp: %u b | uncp: %u b", Pcmp.B.count, steam_packet.B.count);
	
	while (!steam_packet.r_eof())
	{
		TypeOfStructure type = (TypeOfStructure)steam_packet.r_u8();

		switch (type)
		{
			case eSquad:
			{
				SquadData data;
				data.DeSerialize(steam_packet);

			}break;
			case eSmartTerrain:
			{
 				SmartTerrainData data;
				data.DeSerialize(steam_packet);


			}break;

			default: 
				Msg("Skipping Reading Steam Packet : %u", type);
		}
 	}
}

void ControlledSquads::SyncronizeAlifeSM_SQ()
{
	if (LastDwTimeUpdate < Device.dwTimeGlobal) return;
	LastDwTimeUpdate = Device.dwTimeGlobal + 1000;


	NET_Packet steam_packet (192 * 1024); // При Сжатии в 3 раза обычно сжимает эти данные (влезет в обычный пакет)
	steam_packet.B.count = 0;

	for (const auto& [ID, AO] : ai().alife().objects().objects())
	{
 		auto Squad			= AO->cast_online_offline_group();
 		if (Squad)
		{
			steam_packet.w_u8(eSquad);

			SquadData data;
			data.ID_Squad = Squad->ID;
			data.Position = Squad->position();
			data.m_squad_section = Squad->s_name.c_str();
			
			// need garbage from script data !!
 			data.ID_CurrentTarget  = Squad->GetCurrentTargetID();
			data.ID_AssignedTarget = Squad->GetAssignedTargetID();
			data.Population = Squad->GetPopulation();
			data.m_faction = Squad->GetFaction();
			data.m_level_name = Squad->GetLevel();
			
			data.Serialize(steam_packet);
 		}
	} 

	for (const auto& [ID, AO] : ai().alife().objects().objects())
	{

		auto SmartTerrain = AO->cast_smart_zone();

		if (SmartTerrain)
		{
			steam_packet.w_u8(eSmartTerrain);

			SmartTerrainData data;
 			data.ID				= SmartTerrain->ID;
 			data.Position		= SmartTerrain->position();
			data.smart_name		= SmartTerrain->s_name.c_str();
			data.custom_name	= SmartTerrain->name_replace();

			// data.count_npc		= SmartTerrain.npc_count();
			 
			data.Serialize(steam_packet);
		}
	}

	NET_Packet cmp;
	CompressZLIB.CompressPacket(steam_packet, cmp);

	Msg("Packet Cmp: %u b | unc: %u b", cmp.B.count, steam_packet.B.count);

	if (!OnServer())return;

	NET_Packet sPacket; 

	// Кидаем сжатый пакеты 
	sPacket.w_begin(M_GAMEMESSAGE);
	sPacket.w_u32(GAME_EVENT_PDA_SQUADS_CONTROLL);
	
	sPacket.w_u32(steam_packet.B.count);	// ucmp
	sPacket.w_u32(cmp.B.count);				// cmp

 	sPacket.w(cmp.B.get_data(), cmp.B.count);
 
	// Sending to Админы и Лидеры
	game_sv_freemp* fmp = smart_cast<game_sv_freemp*>(Level().Server->game);

	for (auto P : Game().players)
	{
		// Скипинг сервера
		if (P.first == fmp->server().GetServerClient()->ID) return;

		// Скипнг без данных 
		xrClientData* data = (xrClientData*)fmp->server().ID_to_client(P.first);
 		if (!data || !data->ps) continue;

		bool isAdmin	= data->m_admin_rights.m_has_admin_rights;
		bool isLeader	= data->ps->is_leader;
		
		// Допускаем админов и лидеров для передачи смартов, и сквадов
		if (isAdmin || isLeader)
		{
			fmp->server().SendTo( P.first, sPacket, net_flags(true, true) );
		}
	}
}
 
