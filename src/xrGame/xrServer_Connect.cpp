#include "stdafx.h"
#include "xrserver.h"

#include "game_cl_single.h"
#include "game_sv_single.h"

#include "xrMessages.h"
#include "MainMenu.h"
#include "Level.h"

#include "../xrEngine/x_ray.h"
#include "../xrNetServer/NET_AuthCheck.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <malloc.h>
#pragma warning(pop)

LPCSTR xrServer::get_map_download_url(LPCSTR level_name, LPCSTR level_version)
{
	return "";
}

xrServer::EConnect xrServer::Connect(shared_str &session_name, GameDescriptionData & game_descr)
{
#ifdef DEBUG
	Msg						("* sv_Connect: %s",	*session_name);
#endif

	// Parse options and create game
	if (0==strchr(*session_name,'/')) return				ErrConnect;

	string1024				options;
	R_ASSERT2(xr_strlen(session_name) <= sizeof(options), "session_name too BIIIGGG!!!");
	xr_strcpy					(options,strchr(*session_name,'/')+1);
	
	// Parse game type
	string1024				type;
	R_ASSERT2(xr_strlen(options) <= sizeof(type), "session_name too BIIIGGG!!!");
	xr_strcpy					(type,options);
	if (strchr(type,'/'))	*strchr(type,'/') = 0;
	game					= NULL;

	CLASS_ID clsid			= game_GameState::getCLASS_ID(type,true);
	game					= smart_cast<game_sv_GameState*> (NEW_INSTANCE(clsid));
	
	// Options
	if (0==game)			return ErrConnect;
 
	if (game->Type() != eGameIDSingle)
	{
 		xr_auth_strings_t	tmp_ignore;
		xr_auth_strings_t	tmp_check;
		fill_auth_check_params	(tmp_ignore, tmp_check);
		FS.auth_generate		(tmp_ignore, tmp_check);
	}

#ifdef DEBUG
	Msg("* Created server_game %s",game->type_name());
#endif
	
	ZeroMemory(&game_descr, sizeof(game_descr));


	game->Create			(session_name);

	bool alife_off = Level().ClientData_AlifeOff();

	xr_strcpy(game_descr.map_name, !alife_off ? game->name_map_alife().c_str() : game->level_name(session_name).c_str());
	xr_strcpy(game_descr.map_version, game_sv_GameState::parse_level_version(session_name.c_str()).c_str());
	xr_strcpy(game_descr.download_url, get_map_download_url(game_descr.map_name, game_descr.map_version));

	typedef IGame_Persistent::params params;
	params& p = g_pGamePersistent->m_game_params;

	if (alife_off)
		xr_strcpy(game_descr.alifespawn, "alife_off");
	else
		xr_strcpy(game_descr.alifespawn, p.m_game_or_spawn);
	return inherited::Connect(*session_name, game_descr);
}


IClient* xrServer::new_client( SClientConnectData* cl_data )
{
	IClient* CL		= client_Find_Get( cl_data->clientID );
	VERIFY( CL );
	
	// copy entity
	CL->ID			= cl_data->clientID;
	CL->process_id	= cl_data->process_id;
	CL->name		= cl_data->name;	 
	CL->pass._set	( cl_data->pass );

	NET_Packet		P;
	P.B.count		= 0;
	P.r_pos			= 0;

	game->AddDelayedEvent( P, GAME_EVENT_CREATE_CLIENT, 0, CL->ID );
	
	return CL;
}

void xrServer::AttachNewClient			(IClient* CL)
{
	Msg("AttachNewClient: %u id", CL->ID.value());

	MSYS_CONFIG	msgConfig;
	msgConfig.sign1 = SIGN1;
	msgConfig.sign2 = SIGN2;

	if( CL->ID.compare(1) ) //single_game
	{
        SV_Client			= CL;
		CL->flags.bLocal	= true;
		SendTo_LL( SV_Client->ID, &msgConfig, sizeof(msgConfig), net_flags(TRUE,TRUE,TRUE,TRUE) );
	
		Msg("New SV client 0x%08x", SV_Client->ID.value());
	} 
	else
	{
		SendTo_LL				(CL->ID,&msgConfig,sizeof(msgConfig), net_flags(TRUE, TRUE, TRUE, TRUE));
		Server_Client_Check		(CL); 
	}
 
	// Отсылаем запрос на Login, Password
	xrClientData* tmp_client = smart_cast<xrClientData*>(CL);
 	CL->flags.bVerified = FALSE;

	NET_Packet	P;
	P.w_begin(M_AUTH_CHALLENGE);
	SendTo(CL->ID, P); 
}
