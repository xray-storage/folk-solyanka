#include "stdafx.h"
#include "../xrEngine/XR_IOConsole.h"
#include "../xrEngine/xr_ioc_cmd.h"

#include "../xrEngine/Fmesh.h"
#include "HUDManager.h"
#include "Level.h"

#include "level_graph.h"
#include "game_graph.h"

char const* exclude_raid_from_args(LPCSTR args, LPSTR dest, size_t dest_size);

class CCC_AILocation : public IConsole_Command {
public:
	CCC_AILocation(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };

	virtual void		Execute(LPCSTR arguments)
	{
		if (OnServer())
		{
			string1024 args;
			exclude_raid_from_args(arguments, args, sizeof(args));
 			Fvector position;
			int s = sscanf(args, "%f %f %f", &position.x, &position.y, &position.z);
			if (s != 3)				return;
	
			u32 LV = -1;	u32 GV = -1;
			if (ai().get_level_graph()->valid_vertex_position(position))
				LV = ai().get_level_graph()->vertex_id(position);
			if (ai().get_level_graph()->valid_vertex_id(LV))
 				GV = ai().cross_table().vertex(LV).game_vertex_id();
 		 
			Msg("$ Current AI Gvid: %u, Vertex: %u", GV, LV);
		}
		else
		{
			Fvector3 pos, dir, madPos;
			float range;
			pos.set(Device.vCameraPosition);
			dir.set(Device.vCameraDirection);
			collide::rq_result& RQ = HUD().GetCurrentRayQuery();

			if (RQ.O)
			{
				Msg("! ERROR: cannot check ai-map on object");
				return;
			}

			range = RQ.range;
			dir.normalize();
			madPos.mad(pos, dir, range);

			NET_Packet		P;
			P.w_begin(M_REMOTE_CONTROL_CMD);
			string128 str;
			xr_sprintf(str, "sv_check_ai_map %f %f %f", madPos.x, madPos.y, madPos.z);
			P.w_stringZ(str);
			Level().Send(P, net_flags(TRUE, TRUE));
		}
	}

	virtual void		Save(IWriter* F) {};

	virtual void	fill_tips(vecTips& tips, u32 mode) {};
};

extern int bDebugHud = 0;
void register_console_ogfs()
{
	CMD1(CCC_AILocation, "sv_check_ai_map");
}