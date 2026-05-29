#include "stdafx.h"
#include "game_sv_single.h"
#include "alife_simulator.h"
#include "xrServer_Objects.h"
#include "xrServer.h"
#include "xrmessages.h"
#include "ai_space.h"

void xrServer::Perform_destroy	(CSE_Abstract* object, u32 net_flags)
{
	R_ASSERT				(object);
	R_ASSERT				(object->ID_Parent == 0xffff);

	while (!object->children.empty()) 
	{
		CSE_Abstract		*child = game->get_entity_from_eid(object->children.back());
		R_ASSERT2			(child, make_string("child registered but not found [%d]",object->children.back()));
		Perform_reject		(child,object,2*NET_Latency);
		Perform_destroy		(child, net_flags);
	}

	u16						object_id = object->ID;
	entity_Destroy			(object);

	// Msg("Perform Destroy: %u", object_id);


	NET_Packet				P;
	P.w_begin				(M_EVENT);
	P.w_u32					(Device.dwTimeGlobal - 2*NET_Latency);
	P.w_u16					(GE_DESTROY);
	P.w_u16					(object_id);
	SendBroadcast			(BroadcastCID, P, net_flags);
}

void xrServer::SLS_Clear		()
{
	u32									flags_ = net_flags(TRUE,TRUE);
	while (!entities.empty()) 
	{
		bool							found = false;
		xrS_entities::const_iterator	I = entities.begin();
		xrS_entities::const_iterator	E = entities.end();
		for ( ; I != E; ++I) {
			if ((*I).second->ID_Parent != 0xffff) continue;

			found						= true;
			Perform_destroy				((*I).second, flags_);
			break;
		}

		if (!found)		 
		{
 			// I = entities.begin();
			// E = entities.end();
			// for (; I != E; ++I)
			// {
			// 	if (I->second)
			// 		Msg("! ERROR: can't destroy object [%d][%s] with parent [%d]",
			// 			I->second->ID, I->second->s_name.size() ? I->second->s_name.c_str() : "unknown",
			// 			I->second->ID_Parent
			// 		);
			// 	else
			// 		Msg("! ERROR: can't destroy entity [%d][?] with parent[?]", I->first);
			// 
			// }
			// Msg("! ERROR: FATAL: can't delete all entities !");
			
			std::lock_guard lock(csEntity);
			entities.clear();
		}
		
	}
}
