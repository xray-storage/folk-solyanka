#include "stdafx.h"
#include "../xrEngine/xr_ioconsole.h"
#include "../xrEngine/xr_ioc_cmd.h"

#include "level.h"
#include "xrServer.h"
#include "game_cl_base.h"
#include "game_cl_mp.h"
#include "actor.h"
#include "xrServer_Object_base.h"

#include "gamepersistent.h"
#include "MainMenu.h"
#include "UIGameCustom.h"
#include "date_time.h"
#include "string_table.h"

#include "hudmanager.h"
#include "actor_mp_client.h"
#include "ai/stalker/ai_stalker.h"
#include "InventoryBox.h"

#include <locale.h>
#include "Inventory.h"
#include "Weapon.h"
#include "game_sv_freemp.h"
#include "SIniFileStream.h"
#include "actor_anim_defs.h"
#include "cameralook.h"
#include "xr_time.h"

class CCC_SV_Integer : public CCC_Integer {
public:
	CCC_SV_Integer(LPCSTR N, int* V, int _min = 0, int _max = 999) :CCC_Integer(N, V, _min, _max) {};

	virtual void	Execute(LPCSTR args)
	{
		CCC_Integer::Execute(args);

		if (!g_pGameLevel || !Level().Server || !Level().Server->game) return;

		Level().Server->game->signal_Syncronize();
	}
};

class CCC_SV_Float : public CCC_Float {
public:
	CCC_SV_Float(LPCSTR N, float* V, float _min = 0, float _max = 1) : CCC_Float(N, V, _min, _max) {};

	virtual void	Execute(LPCSTR args)
	{
		CCC_Float::Execute(args);
		if (!g_pGameLevel || !Level().Server || !Level().Server->game) return;
		Level().Server->game->signal_Syncronize();
	}
};


// Console Commands MP

void XRNETSERVER_API DumpNetCompressorStats(bool brief);

EGameIDs	ParseStringToGameType	(LPCSTR str);
LPCSTR		GameTypeToString		(EGameIDs gt, bool bShort);
LPCSTR		AddHyphens				(LPCSTR c);
LPCSTR		DelHyphens				(LPCSTR c);

extern	float		g_cl_lvInterp;
extern	int			g_cl_InterpolationType; //0 - Linear, 1 - BSpline, 2 - HSpline
extern	u32			g_cl_InterpolationMaxPoints;


extern	u32			g_dwMaxCorpses;
extern	float		g_fTimeFactor;
extern	BOOL		g_b_COD_PickUpMode		;
extern	int			g_iWeaponRemove			;
extern	int			g_iCorpseRemove			;
   
extern	u32			g_sv_base_dwRPointFreezeTime	;
extern	int			g_sv_base_iVotingEnabled		;


extern	BOOL		g_sv_mp_bCountParticipants		;
extern	float		g_sv_mp_fVoteQuota				;
extern	float		g_sv_mp_fVoteTime				;



extern u32			g_sv_dwMaxClientPing;
extern	int			g_be_message_out;

extern	int			g_sv_Skip_Winner_Waiting;
extern	int 		g_sv_Wait_For_Players_Ready;

extern	int			g_sv_Pending_Wait_Time;
extern	u32			g_sv_Client_Reconnect_Time;
		int			g_dwEventDelay			= 0	;

extern	u32			g_sv_adm_menu_ban_time;
extern	xr_token	g_ban_times[];

extern	int			g_sv_adm_menu_ping_limit;

extern	BOOL		g_draw_downloads;
extern	BOOL		g_sv_mp_save_proxy_screenshots;
extern	BOOL		g_sv_mp_save_proxy_configs;

extern BOOL			g_sv_write_updates_bin;
extern u32			g_sv_traffic_optimization_level;

extern BOOL		g_net_compressor_enabled;
extern BOOL		g_net_compressor_gather_stats;

// Kick Player
static ClientID last_printed_player;
#define LAST_PRINTED_PLAYER_STR "last_printed"
static u32		last_printed_player_banned;
#define LAST_PRINTED_PLAYER_BANNED_STR "last_printed_banned"

#define STRING_KICKED_BY_SERVER "st_kicked_by_server"


// Kill Net-Resync

class CCC_Kill : public IConsole_Command
 {
public:
					CCC_Kill		(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void	Execute			(LPCSTR args) 
	{
		if (IsGameTypeSingle())		
										return;
		
		if (Game().local_player && 
			Game().local_player->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD)) 
										return;
		
		CObject *l_pObj					= Level().CurrentControlEntity();
		CActor *l_pPlayer				= smart_cast<CActor*>(l_pObj);
		if(l_pPlayer) 
		{
			NET_Packet					P;
			l_pPlayer->u_EventGen		(P,GE_GAME_EVENT,l_pPlayer->ID()	);
			P.w_u16						(GAME_EVENT_PLAYER_KILL);
			P.w_u16						(u16(l_pPlayer->ID())	);
			l_pPlayer->u_EventSend		(P);
		}
	}
	virtual void	Info	(TInfo& I)	{ xr_strcpy(I,"player kill"); }
};

class CCC_Net_CL_Resync : public IConsole_Command {
public:
						CCC_Net_CL_Resync	(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void		Execute				(LPCSTR args) 
	{
		Level().net_Syncronize();
	}
	virtual void	Info	(TInfo& I)		{xr_strcpy(I,"resyncronize client");}
};

class CCC_Net_CL_ClearStats : public IConsole_Command {
public:
						CCC_Net_CL_ClearStats	(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void		Execute					(LPCSTR args)
	{
		Level().ClearStatistic();
	}
	virtual void		Info	(TInfo& I){xr_strcpy(I,"clear client net statistic");}
};

class CCC_Net_SV_ClearStats : public IConsole_Command {
public:
						CCC_Net_SV_ClearStats	(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void		Execute					(LPCSTR args) 
	{
		Level().Server->ClearStatistic();
	}
	virtual void	Info	(TInfo& I){xr_strcpy(I,"clear server net statistic"); }
};

//most useful predicates 
struct SearcherClientByName
{
	string512 player_name;
	SearcherClientByName(LPCSTR name)
	{
		strncpy_s(player_name, sizeof(player_name), name, sizeof(player_name) - 1);
		xr_strlwr(player_name);
	}
	bool operator()(IClient* client)
	{
		xrClientData*	temp_client = smart_cast<xrClientData*>(client);
		if (!temp_client->ps)
			return false;

		string512 tmp_player;
		xr_strconcat(tmp_player, temp_client->ps->getName());
		xr_strlwr(tmp_player);

		if (!xr_strcmp(player_name, tmp_player))
		{
			return true;
		}
		return false;
	}
};

class CCC_KickPlayerByName : public IConsole_Command {
public:
					CCC_KickPlayerByName(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = false; };
	virtual void	Execute				(LPCSTR args) 
	{
		if (!OnServer())		return;

		if (!xr_strlen(args))	return;
		if (strchr(args, '/'))
		{
			Msg("!  '/' is not allowed in names!");
			return;
		}
		string4096 PlayerName	= "";
		u32 const max_name_length	=	64;
		if (xr_strlen(args)>max_name_length)
		{
			strncpy_s				(PlayerName, args, max_name_length);
			PlayerName[max_name_length]		= 0;
		}else
			xr_strcpy(PlayerName, args);

		xr_strlwr			(PlayerName);
		IClient*	tmp_client = Level().Server->FindClient(SearcherClientByName(PlayerName));
		if (tmp_client && (tmp_client != Level().Server->GetServerClient()))
		{
			Msg("Disconnecting : %s", PlayerName);
			xrClientData* tmpxrclient = static_cast<xrClientData*>(tmp_client);
			if (!tmpxrclient->m_admin_rights.m_has_admin_rights)
			{
				Level().Server->DisconnectClient( tmp_client, STRING_KICKED_BY_SERVER );
			}
			else
			{
				Msg("! Can't disconnect client with admin rights");
			}
		} 
		else
		{
			Msg("! Can't disconnect player [%s]", PlayerName);
		}
	};

	virtual void	Info	(TInfo& I)	{xr_strcpy(I,"Kick Player by name"); }
};

class CCC_KickPlayerByID : public IConsole_Command {
public:
					CCC_KickPlayerByID	(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = false; };
	virtual void	Execute				(LPCSTR args) 
	{
		if (!g_pGameLevel || !Level().Server || !Level().Server->game) return;
		
		u32 len	= xr_strlen(args);
		if ((len == 0) || (len >= 128))		//one digit and raid:%u
			return;
		ClientID client_id(0);

		if (!strncmp(args, LAST_PRINTED_PLAYER_STR, sizeof(LAST_PRINTED_PLAYER_STR) - 1))
		{
			client_id = last_printed_player;
		} else
		{
			u32 tmp_client_id;
			if (sscanf_s(args, "%u", &tmp_client_id) != 1)
			{
				Msg("! ERROR: bad command parameters.");
				Msg("Kick player. Format: \"sv_kick_id <player session id | \'%s\'>\". To receive list of players ids see sv_listplayers",
					LAST_PRINTED_PLAYER_STR
				);
				return;
			}
			client_id.set(tmp_client_id);
		}
		
		IClient*	tmp_client = Level().Server->GetClientByID(client_id);

		if (tmp_client && (tmp_client != Level().Server->GetServerClient()))
		{
			Msg("Disconnecting : client %u", client_id.value());
			xrClientData* tmpxrclient = static_cast<xrClientData*>(tmp_client);
			if (!tmpxrclient->m_admin_rights.m_has_admin_rights)
			{
				Level().Server->DisconnectClient( tmp_client, STRING_KICKED_BY_SERVER );
			} else
			{
				Msg("! Can't disconnect client with admin rights %u", client_id.value());
			}
		} else
		{
			Msg("! Can't disconnect client %u", client_id.value());
		}
	};

	virtual void	Info	(TInfo& I)	{ xr_strcpy(I, "Kick player by ID."); }
};


#define RAPREFIX "raid:"
xrClientData* exclude_command_initiator(LPCSTR args)
{
	LPCSTR tmp_str = strrchr(args, ' ');
	if (!tmp_str)
		tmp_str = args;
	LPCSTR clientidstr = strstr(tmp_str, RAPREFIX);
	if (clientidstr)
	{
		clientidstr += sizeof(RAPREFIX) - 1;
		u32 client_id = static_cast<u32>(strtoul(clientidstr, NULL, 10));
		ClientID tmp_id;
		tmp_id.set(client_id);
		if (g_pGameLevel && Level().Server)
			return Level().Server->ID_to_client(tmp_id);
	}
	return NULL;
};

char const * exclude_raid_from_args(LPCSTR args, LPSTR dest, size_t dest_size)
{
	strncpy_s(dest, dest_size, args, dest_size - 1);
	char* tmp_str = strrchr(dest, ' ');
	if (!tmp_str)
		tmp_str = dest;
	char* raidstr = strstr(tmp_str, RAPREFIX);
	if (raidstr)
	{
		if (raidstr <= tmp_str)
			*raidstr		= 0;
		else
			*(raidstr - 1)	= 0;	//with ' '
	}
	dest[dest_size - 1] = 0;
	return dest;
} 

// CCC Ban Users
 
class CCC_ListPlayers : public IConsole_Command {
public:
	CCC_ListPlayers(LPCSTR N) : IConsole_Command(N) { bEmptyArgsHandled = true; };
	virtual void	Execute(LPCSTR args)
	{
		if (!g_pGameLevel || !Level().Server || !Level().Server->game) return;

		u32	cnt = Level().Server->game->get_players_count();
		if (g_dedicated_server)
			cnt--;

		Msg("- Total Players : %d", cnt);
		Msg("- ----player list begin-----");
		struct PlayersEnumerator
		{
			LPCSTR filter_string;
			PlayersEnumerator()
			{
				filter_string = NULL;
			}
			void operator()(IClient* client)
			{
				xrClientData* l_pC = (xrClientData*)client;
				if (!l_pC || !l_pC->ps)
					return;

				if (g_dedicated_server && l_pC->ID == Level().Server->GetServerClient()->ID)
					return;

				ip_address			Address;
				DWORD dwPort = 0;
				Level().Server->GetClientAddress(client->ID, Address, &dwPort);
				string512 tmp_string;
				xr_sprintf(tmp_string, "- (player session id : %u), (name : %s), (ip: %s), (ping: %u), (money: %d);",
					client->ID.value(),
					l_pC->ps->getName(),
					Address.to_string().c_str(),
					l_pC->ps->ping,
					l_pC->ps->money_for_round);
				if (filter_string)
				{
					if (strstr(tmp_string, filter_string))
					{
						Msg(tmp_string);
						last_printed_player = client->ID;
					}
				}
				else
				{
					Msg(tmp_string);
					last_printed_player = client->ID;
				}
			}
		};
		PlayersEnumerator tmp_functor;
		string512 filter_string;
		string512 tmp_dest;
		if (xr_strlen(args))
		{
			exclude_raid_from_args(args, tmp_dest, sizeof(tmp_dest));
			if (xr_strlen(tmp_dest))
			{
				sscanf_s(tmp_dest, "%s", filter_string, sizeof(filter_string));
				tmp_functor.filter_string = filter_string;
			}
		}
		Level().Server->ForEachClientDo(tmp_functor);
		Msg("- ----player list end-------");
	};

	virtual void	Info(TInfo& I) { xr_strcpy(I, "List Players. Format: \"sv_listplayers [ filter string ]\""); }
};

/*
class CCC_Name : public IConsole_Command
{
public:
	CCC_Name(LPCSTR N) : IConsole_Command(N) { bLowerCaseArgs = false;	bEmptyArgsHandled = false; };
	virtual void	Status(TStatus& S)
	{
		S[0] = 0;
		if (IsGameTypeSingle())									return;
		if (!(&Level()))											return;
		if (!(&Game()))												return;
		game_PlayerState* tmp_player = Game().local_player;
		if (!tmp_player)											return;
		xr_sprintf(S, "is \"%s\" ", tmp_player->getName());
	}

	virtual void	Save(IWriter* F) {}

	virtual void Execute(LPCSTR args)
	{
		if (IsGameTypeSingle())		return;
		if (!(&Level()))			return;
		if (!(&Game()))				return;

		if (!OnServer())
		{
			Msg("×ÈÒÅÐ ÍÅ ÌÅÍßÉ ÈÌß");
			return;
		}

		game_PlayerState* tmp_player = Game().local_player;
		if (!tmp_player)			return;

		if (tmp_player->m_account.is_online())
		{
			Msg("! Can't change name in online mode.");
			return;
		}

		if (!xr_strlen(args)) return;
		if (strchr(args, '/'))
		{
			Msg("!  '/' is not allowed in names!");
			return;
		}

		string4096 NewName = "";
		u32 const max_name_length = GP_UNIQUENICK_LEN - 1;
		if (xr_strlen(args) > max_name_length)
		{
			strncpy_s(NewName, args, max_name_length);
			NewName[max_name_length] = 0;
		}
		else
			xr_strcpy(NewName, args);


		NET_Packet				P;
		Game().u_EventGen(P, GE_GAME_EVENT, Game().local_player->GameID);
		P.w_u16(GAME_EVENT_PLAYER_NAME);
		P.w_stringZ(NewName);
		Game().u_EventSend(P);

	}

	virtual void	Info(TInfo& I) { xr_strcpy(I, "player name"); }
};
*/
 

// Set Weather

class CCC_StartTimeEnvironment: public IConsole_Command {
public:
					CCC_StartTimeEnvironment	(LPCSTR N) : IConsole_Command(N) {};
	virtual void	Execute						(LPCSTR args)
	{
		if (OnClient())
			return;

		u32 hours = 0, mins = 0;
		sscanf(args,"%d %d", &hours, &mins);

		game_sv_freemp* freemp = smart_cast<game_sv_freemp*>(Level().Server->game);

		if (!Level().ClientData_AlifeOff())
		{
			if (freemp)
			{
				freemp->ChangeGameTime(0, hours, mins);
				GamePersistent().Environment().Invalidate();
			}
		}
		else
		{
			u32 y, mo, d, h, m, s, ms = 0;
			xrTime().get(y, mo, d, h, m, s, ms);

			u64 NewTime = generate_time(y, mo, d, hours, mins, s, ms);

			if (!g_pGameLevel)
				return;

			if (!Level().Server)
				return;

			if (!Level().Server->game)
				return;

			float eFactor = Level().Server->game->GetEnvironmentGameTimeFactor();

			Level().Server->game->SetEnvironmentGameTimeFactor(NewTime, eFactor);
			Level().Server->game->SetGameTimeFactor(NewTime, g_fTimeFactor);

			GamePersistent().Environment().Invalidate();

		}
	}
};

class CCC_SetWeather : public IConsole_Command 
{
public:
					CCC_SetWeather	(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = false; };
	virtual void	Execute			(LPCSTR weather_name) 
	{
		if (!g_pGamePersistent) return;
		if (!OnServer())		return;

		if ( weather_name && weather_name[0] )
		{
			g_pGamePersistent->Environment().SetWeather(weather_name);		
		}
	};

	virtual void	Info	(TInfo& I){xr_strcpy(I,"Set new weather"); }
};
 

class CCC_SvStatus : public IConsole_Command {
public:
					CCC_SvStatus(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = true; };
	virtual void	Execute(LPCSTR args) {
		if (!OnServer()) return;
		if(Level().Server && Level().Server->game) 
		{
			Console->Execute		("cfg_load all_server_settings");
		}
	}
	virtual void	Info	(TInfo& I){xr_strcpy(I,"Shows current server settings"); }
};

class CCC_SvChat : public IConsole_Command {
public:
					CCC_SvChat(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = false; };
	virtual void	Execute(LPCSTR args) {
		if (!OnServer())	return;
		if(Level().Server && Level().Server->game) 
		{
			game_sv_mp* game = smart_cast<game_sv_mp*>(Level().Server->game);
			if ( game )
			{				   
				string256 msg;
				xr_strconcat(msg, args);
				if ( xr_strlen(msg) > 256 )
				{
					msg[256] = 0;
				}
				game->SvSendChatMessage(msg);
			}
		}
	}
};
 

class CCC_CompressorStatus : public IConsole_Command {
public:
					CCC_CompressorStatus(LPCSTR N) : IConsole_Command(N)  { bEmptyArgsHandled = false; };
	virtual void	Execute(LPCSTR args) 
	{
		if(strstr(args,"info_full"))
			DumpNetCompressorStats	(false);
		else
		if(strstr(args,"info"))
			DumpNetCompressorStats	(true);
		else
			InvalidSyntax		();
	}
	virtual void	Info	(TInfo& I){xr_strcpy(I,"valid arguments is [info info_full on off]"); }
};


class CCC_EnterPromocode : public IConsole_Command {
public:
	CCC_EnterPromocode(LPCSTR N) : IConsole_Command(N) {};
	virtual void	Execute(LPCSTR args)
	{
		if (OnServer()) return;

		if (!g_pGameLevel)
			return;

		if (!Game().local_player) return;

		if (Game().local_player->testFlag(GAME_PLAYER_FLAG_VERY_VERY_DEAD)) return;

		if (!(args && args[0])) return;

		NET_Packet P;
		Game().u_EventGen(P, GE_GAME_EVENT, -1);
		P.w_u16(GAME_EVENT_CHECK_PROMO);
		P.w_clientID(Game().local_svdpnid);
		P.w_stringZ(args);
		Game().u_EventSend(P);
	}
};

extern void register_console_gspawn();
extern void register_console_admin();
extern void register_console_registers();
extern void register_console_ogfs();


extern	int			g_iCorpseRemoveMonsters = 0;
extern	int			g_iCorpseRemoveStalkers = 0;

extern int			CompressionEnabled = 0;
extern int			CompressionLevel;

void register_mp_console_commands()
{
	// drive : ïðîìîêîäû
	CMD1(CCC_EnterPromocode, "promocode");

	// regs cmd
	register_console_gspawn();
	register_console_admin();
	register_console_registers();
 	register_console_ogfs();

	// 
	CMD1(CCC_Kill, "g_kill");
  	CMD4(CCC_Integer,							"cl_cod_pickup_mode", &g_b_COD_PickUpMode, 0, 1);
 	
	//SOUND VOICE Settings
	CMD4(CCC_Float,								"snd_volume_players",   &psSoundVPlayers, 0, 1);
	CMD4(CCC_Float,								"snd_volume_recorder",  &psSoundVRecorder, 0, 1);
	CMD4(CCC_Integer,							"snd_recorder_mode",	  &psSoundRecorderMode, 0, 1);
	CMD4(CCC_Integer,							"snd_recorder_denoise", &psSoundRecorderDenoise, 0, 1);
	CMD4(CCC_Float,								"snd_volume_distance",	  &psSoundDistance, 0, 1);

	/** ORIGINAL CODE **/
  	CMD4(CCC_Integer, "sv_remove_weapon", &g_iWeaponRemove, -1, 1);
	CMD4(CCC_Integer, "sv_remove_corpse", &g_iCorpseRemove, -1, 1);
	CMD1(CCC_SvChat, "chat");

	if (strstr(Core.Params, "-dev") || g_dedicated_server)
	{
		CMD4(CCC_Integer,				"net_compression_enabled", &CompressionEnabled, 0, 1)
		CMD4(CCC_Integer,				"net_compression_enabled", &CompressionLevel, 1, 9)

		// Net Interpolation
		CMD4(CCC_Float,					"net_cl_interpolation", &g_cl_lvInterp, -1, 1);
		CMD4(CCC_Integer,				"net_cl_icurvetype", &g_cl_InterpolationType, 0, 2);
		CMD4(CCC_Integer,				"net_cl_icurvesize", (int*)&g_cl_InterpolationMaxPoints, 0, 2000);

		// Network
 		CMD4(CCC_Integer,				"net_cl_update_rate", &psNET_ClientUpdate, 60, 256);
		CMD4(CCC_Integer,				"net_cl_pending_lim", &psNET_ClientPending, 0, 10);

		CMD4(CCC_Integer,				"net_sv_update_rate", &psNET_ServerUpdate, 1, 1000);
		CMD4(CCC_Integer,				"net_sv_pending_lim", &psNET_ServerPending, 0, 10);

 		CMD4(CCC_Integer,				"g_corpsenum", (int*)&g_dwMaxCorpses, 0, 100);
		CMD4(CCC_Integer,				"sv_remove_corpse_monster", &g_iCorpseRemoveMonsters, -1, 1);
		CMD4(CCC_Integer,				"sv_remove_corpse_stalker", &g_iCorpseRemoveStalkers, -1, 1);

 		CMD1(CCC_KickPlayerByName,		"sv_kick");	//saved for backward compatibility
		CMD1(CCC_KickPlayerByID,		"sv_kick_id");

		CMD4(CCC_Integer,				"sv_savescreenshots", &g_sv_mp_save_proxy_screenshots, 0, 1);
		CMD4(CCC_Integer,				"sv_saveconfigs", &g_sv_mp_save_proxy_configs, 0, 1);
		CMD1(CCC_ListPlayers,			"sv_listplayers");
		CMD1(CCC_StartTimeEnvironment,	"sv_setenvtime");
		CMD1(CCC_SetWeather,			"sv_setweather");


 		CMD4(CCC_Integer,				"sv_client_reconnect_time", (int*)&g_sv_Client_Reconnect_Time, 0, 60);
 		CMD4(CCC_Integer,				"sv_max_ping_limit", (int*)&g_sv_dwMaxClientPing, 1, 2000);
	}
}
