#include "stdafx.h"
#include "../xrEngine/fdemorecord.h"
#include "../xrEngine/fdemoplay.h"
#include "../xrEngine/environment.h"
#include "../xrEngine/igame_persistent.h"
#include "ParticlesObject.h"
#include "Level.h"
#include "hudmanager.h"
#include "xrServer.h"
#include "net_queue.h"
#include "game_cl_base.h"
#include "entity_alive.h"
#include "ai_space.h"
#include "ai_debug.h"
#include "ShootingObject.h"
#include "GameTaskManager.h"
#include "Level_Bullet_Manager.h"
#include "script_process.h"
#include "script_engine.h"
#include "script_engine_space.h"
#include "team_base_zone.h"
#include "infoportion.h"
#include "patrol_path_storage.h"
#include "date_time.h"
#include "space_restriction_manager.h"
#include "seniority_hierarchy_holder.h"
#include "space_restrictor.h"
#include "client_spawn_manager.h"
#include "autosave_manager.h"
#include "ClimableObject.h"
#include "level_graph.h"
#include "mt_config.h"
#include "phcommander.h"
#include "map_manager.h"
#include "../xrEngine/CameraManager.h"
#include "level_sounds.h"
#include "car.h"
#include "trade_parameters.h"
 
#include "MainMenu.h"
#include "../xrEngine/XR_IOConsole.h"
#include "actor.h"
#include "player_hud.h"
#include "UI/UIGameTutorial.h"
#include "CustomDetector.h"
#include "string_table.h"

#include "../xrphysics/iphworld.h"
#include "../xrphysics/console_vars.h"

#include "../xrPhysics/PHWorld.h"


//extern BOOL	g_bDebugDumpPhysicsStep;
extern CUISequencer * g_tutorial;
extern CUISequencer * g_tutorial2;

u32 g_game_flags[GAME_FLAGS_COUNT];

float		g_cl_lvInterp		= 0.1;
u32			lvInterpSteps		= 0;
//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

extern CAI_Space* g_ai_space;

CLevel::CLevel():NET_CLIENT_CLASS (Device.GetTimerGlobal())
{
	g_bDebugEvents				= strstr(Core.Params,"-debug_ge")?TRUE:FALSE;

	Server						= NULL;

	game						= NULL;
	game_events					= xr_new<NET_Queue_Event>();

	game_configured				= FALSE;
	m_bGameConfigStarted		= FALSE;
	m_connect_server_err		= xrServer::ErrNoError;

	eChangeRP					= Engine.Event.Handler_Attach	("LEVEL:ChangeRP",this);
 	eChangeTrack				= Engine.Event.Handler_Attach	("LEVEL:PlayMusic",this);
	eEnvironment				= Engine.Event.Handler_Attach	("LEVEL:Environment",this);

	eEntitySpawn				= Engine.Event.Handler_Attach	("LEVEL:spawn",this);

	m_pBulletManager			= xr_new<CBulletManager>();

	m_map_manager				= xr_new<CMapManager>();
	m_game_task_manager			= xr_new<CGameTaskManager>();

//----------------------------------------------------
	m_bNeed_CrPr				= false;
	m_bIn_CrPr					= false;
	m_dwNumSteps				= 0;
	m_dwDeltaUpdate				= u32(fixed_step*1000);
	m_dwLastNetUpdateTime		= 0;
 
	m_seniority_hierarchy_holder= xr_new<CSeniorityHierarchyHolder>();

	m_level_sound_manager		= xr_new<CLevelSoundManager>();
	m_space_restriction_manager = xr_new<CSpaceRestrictionManager>();
	m_client_spawn_manager		= xr_new<CClientSpawnManager>();
	m_autosave_manager			= xr_new<CAutosaveManager>();
	
	m_ph_commander						= xr_new<CPHCommander>();
	m_ph_commander_scripts				= xr_new<CPHCommander>();
	
	//---------------------------------------------------------
	pObjects4CrPr.clear();
	pActors4CrPr.clear();

	//---------------------------------------------------------
	pCurrentControlEntity = NULL;

	// --------------------------------------------------------
	R_ASSERT				(NULL==g_player_hud);
	g_player_hud			= xr_new<player_hud>();
	g_player_hud->load_default();
	
	hud_zones_list = NULL;
 
	//---------------------------------------------------------	
     m_game_graph					= 0;
	m_chunk 						= 0;
	spawn  							= 0;

	setup_game_flags();
}

CLevel::~CLevel()
{
	xr_delete					(g_player_hud);
	delete_data					(hud_zones_list);
	hud_zones_list				= NULL;

	Msg							("- Destroying level");

	Engine.Event.Handler_Detach	(eEntitySpawn,	this);
 	Engine.Event.Handler_Detach	(eEnvironment,	this);
	Engine.Event.Handler_Detach	(eChangeTrack,	this);
 	Engine.Event.Handler_Detach	(eChangeRP,		this);

	if (physics_world())
	{
		destroy_physics_world();
		xr_delete(m_ph_commander_physics_worldstep);
	}

	// destroy PSs
	for (auto P : m_StaticParticles)
		Particles::Details::Destroy(P);
	m_StaticParticles.clear		();

	// Unload sounds
	// unload prefetched sounds
	sound_registry.clear		();

	// unload static sounds
	for (u32 i=0; i<static_Sounds.size(); ++i){
		static_Sounds[i]->destroy();
		xr_delete				(static_Sounds[i]);
	}
	static_Sounds.clear			();

	xr_delete					(m_level_sound_manager);
	xr_delete					(m_space_restriction_manager);
	xr_delete					(m_seniority_hierarchy_holder);
	xr_delete					(m_client_spawn_manager);
	xr_delete					(m_autosave_manager);

	xr_delete					(game);
	xr_delete					(game_events);


	//by Dandy
	//destroy fog of war
	xr_delete					(m_pBulletManager);

	//-----------------------------------------------------------
	xr_delete					(m_ph_commander);
	xr_delete					(m_ph_commander_scripts);
	//-----------------------------------------------------------
	pObjects4CrPr.clear();
	pActors4CrPr.clear();

	ai().unload					();
	//-----------------------------------------------------------
	if (!IsGameTypeSingle())
	{
		Msg("game graph destroyed");
		ai().destroy_game_graph();
	}
	//-----------------------------------------------------------
	xr_delete					(m_map_manager);
	delete_data					(m_game_task_manager);
	
	// here we clean default trade params
	// because they should be new for each saved/loaded game
	// and I didn't find better place to put this code in
	CTradeParameters::clean		();

	if(g_tutorial && g_tutorial->m_pStoredInputReceiver==this)
		g_tutorial->m_pStoredInputReceiver = NULL;

	if(g_tutorial2 && g_tutorial2->m_pStoredInputReceiver==this)
		g_tutorial2->m_pStoredInputReceiver = NULL;

	xr_delete(m_game_graph);

	m_chunk->close				();
	FS.r_close					(spawn);
}

void CLevel::setup_game_flags()
{
	g_game_flags[F_DISABLE_WEAPON_FIRE_WHEN_LOOKOUT] = eGameIDDeathmatch | eGameIDTeamDeathmatch | eGameIDArtefactHunt | eGameIDCaptureTheArtefact;
	g_game_flags[F_DISABLE_RENDER_WEAPON_WHEN_LOOKOUT] = eGameIDDeathmatch | eGameIDTeamDeathmatch | eGameIDArtefactHunt | eGameIDCaptureTheArtefact;
	g_game_flags[F_DISABLE_RENDER_WEAPON_CROSSHAIR_WHEN_LOOKOUT] = eGameIDDeathmatch | eGameIDTeamDeathmatch | eGameIDArtefactHunt | eGameIDCaptureTheArtefact;
	
	g_game_flags[F_USE_BOLT] = eGameIDSingle | eGameIDFreeMp | eGameIDRolePlay;
	g_game_flags[F_USE_NO_ACTIVE_SLOT] = eGameIDSingle | eGameIDFreeMp | eGameIDRolePlay;

	g_game_flags[F_RENDER_ACTOR_HUD_INFO] = eGameIDFreeMp | eGameIDRolePlay;

	g_game_flags[F_SPECTATOR_MOVEMENT_DISABLED] = eGameIDFreeMp | eGameIDRolePlay;
	g_game_flags[F_SPECTATOR_ROTATION_DISABLED] = eGameIDFreeMp | eGameIDRolePlay;
	g_game_flags[F_ITEMS_AUTO_PICKUP_DISABLED] = eGameIDFreeMp | eGameIDRolePlay;
	g_game_flags[F_MUTANTS_DEADBODY_SEARCH_ENABLED] = eGameIDFreeMp | eGameIDRolePlay;
	g_game_flags[F_ZONES_ALWAYS_FAST_MODE] = eGameIDFreeMp | eGameIDRolePlay;
	g_game_flags[F_RESTART_DISABLED] = eGameIDFreeMp | eGameIDRolePlay;
}

shared_str	CLevel::name		() const
{
	return						(map_data.m_name);
}

void CLevel::set_level_name(shared_str name)
{
	map_data.m_name = name;
}

void CLevel::GetLevelInfo( CServerInfo* si )
{
	if ( Server && game )
	{
		Server->GetServerInfo( si );
	}
}
 
void CLevel::PrefetchSound		(LPCSTR name)
{
	// preprocess sound name
	string_path					tmp;
	xr_strcpy					(tmp,name);
	xr_strlwr					(tmp);
	if (strext(tmp))			*strext(tmp)=0;
	shared_str	snd_name		= tmp;
	// find in registry
	auto it		= sound_registry.find(snd_name);
	// if find failed - preload sound
	if (it==sound_registry.end())
		sound_registry[snd_name].create(snd_name.c_str(),st_Effect,sg_SourceType);
}

// Game interface ////////////////////////////////////////////////////
int	CLevel::get_RPID(LPCSTR name)
{
	return -1;
}

BOOL		g_bDebugEvents = FALSE	;

void CLevel::cl_Process_Event				(u16 dest, u16 type, NET_Packet& P)
{
	//			Msg				("--- event[%d] for [%d]",type,dest);
	CObject*	 O	= Objects.net_Find	(dest);
	if (0==O)		return;
	CGameObject* GO = smart_cast<CGameObject*>(O);
	if (!GO)		return;

	if (type != GE_DESTROY_REJECT)
	{
		if (type == GE_DESTROY)
		{
			Game().OnDestroy(GO);
		}
		GO->OnEvent		(P,type);
	}
	else { // handle GE_DESTROY_REJECT here
		u32				pos = P.r_tell();
		u16				id = P.r_u16();
		P.r_seek		(pos);

		bool			ok = true;

		CObject			*D	= Objects.net_Find	(id);
		if (0==D)
			ok			= false;

		CGameObject		*GD = smart_cast<CGameObject*>(D);
		if (!GD)
			ok			= false;

		GO->OnEvent		(P,GE_OWNERSHIP_REJECT);
		if (ok)
		{
			Game().OnDestroy(GD);
			GD->OnEvent	(P,GE_DESTROY);
		};
	}
};

#include "game_cl_freemp.h"

void CLevel::ProcessGameEvents		()
{
	// Game events
	{
		NET_Packet			P;
		u32 svT				= timeServer()-NET_Latency;

		while	(game_events->available(svT))
		{
			u16 ID,dest,type;
			game_events->get	(ID,dest,type,P);

			switch (ID)
			{
			case M_SPAWN:
				{
					u16 dummy16;
					P.r_begin(dummy16);
					cl_Process_Spawn(P);
				}break;
			case M_EVENT:
				{
					cl_Process_Event(dest, type, P);
				}break;
			case M_MOVE_PLAYERS:
				{
					u8 Count = P.r_u8();
					for (u8 i=0; i<Count; i++)
					{
						u16 ID = P.r_u16();					
						Fvector NewPos, NewDir;
						P.r_vec3(NewPos);
						P.r_vec3(NewDir);

						CActor*	OActor	= smart_cast<CActor*>(Objects.net_Find		(ID));
						if (0 == OActor)		break;
						OActor->MoveActor(NewPos, NewDir);
					};

					NET_Packet PRespond;
					PRespond.w_begin(M_MOVE_PLAYERS_RESPOND);
					Send(PRespond, net_flags(TRUE, TRUE));
				}break;
 
			case M_GAMEMESSAGE:
				{
					Game().OnGameMessage(P);
				}break;
 
			default:
				{
					VERIFY(0);
				}break;
			}			
		}
	}
}

void CLevel::MakeReconnect()
{
	if (!Engine.Event.Peek("KERNEL:disconnect"))
	{
		Engine.Event.Defer	("KERNEL:disconnect");
		char const * server_options = NULL;
		char const * client_options = NULL;
		if (m_caServerOptions.c_str())
		{
			server_options = xr_strdup(*m_caServerOptions);
		} else
		{
			server_options = xr_strdup("");
		}
		if (m_caClientOptions.c_str())
		{
			client_options = xr_strdup(*m_caClientOptions);
		} else
		{
			client_options = xr_strdup("");
		}
		Engine.Event.Defer	("KERNEL:start", size_t(server_options), size_t(client_options));
	}
}
 
void CLevel::OnFrame()
{
	OPTICK_EVENT("CLevel::OnFrame");

	Fvector	temp_vector;
	m_feel_deny.feel_touch_update(temp_vector, 0.f);

	// commit events from bullet manager from prev-frame
	{
		OPTICK_EVENT("BulletManager : CommitEvents");
		BulletManager().CommitEvents();
	}
 
	if (net_isDisconnected())
	{
		if (OnClient() && GameID() != eGameIDSingle)
		{
			Msg("--- I'm disconnected, so clear all objects...");
			ClearAllObjects();
		}

		Engine.Event.Defer("kernel:disconnect");
		return;
	}
	else
		ClientReceive();

	{
		OPTICK_EVENT("CLevel::Process Events");
		ProcessGameEvents();
		if (m_bNeed_CrPr)
			make_NetCorrectionPrediction();
 	}

 	// Inherited update
 	inherited::OnFrame();
 
 	if (OnServer())
		g_pGamePersistent->Environment().SetGameTime(GetEnvironmentGameDayTimeSec(), game->GetEnvironmentGameTimeFactor());
	else
		g_pGamePersistent->Environment().SetGameTimeWFX(GetEnvironmentGameDayTimeSec(), game->GetEnvironmentGameTimeFactor());
  	 
	{
		OPTICK_EVENT("PH Commander");
		m_ph_commander->update();
		m_ph_commander_scripts->update();
	}

	{
		OPTICK_EVENT("BulletManager::CommitRenderSet");
		BulletManager().CommitRenderSet();
	}
  	
	// deffer LUA-GC-STEP
	script_gc();
}

void CLevel::ProcessingMT()
{ 
	if (game)
	{
		if (!g_dedicated_server)
		{
			{
				OPTICK_EVENT("MapManager");
				MapManager().Update();
			}

			if (Device.dwPrecacheFrame == 0)
			{
				OPTICK_EVENT("GameTaskManager");
				GameTaskManager().UpdateTasks();
			}
		}
 	
		OPTICK_EVENT("Sound Manager");
		m_level_sound_manager->Update();
	}

	if (enable_mt_processing)
	{
		OPTICK_EVENT("NETWORK UPDATE");
		net_Update();
	}
 
	if (ph_world && ph_world->b_exist)
	{
		OPTICK_EVENT("PHYSIC WORLD UPDATE");
		ph_world->OnFrame();
	}
}

int		psLUA_GCSTEP					= 10			;

extern u64 LuaMemoryAfterGC;

void CLevel::BeforeFrame()
{
//	auto lua = ai().script_engine().lua();
//	lua_gc(lua, LUA_GCSTOP, 0); // Стопим GC у функций во время runtime
}

void	CLevel::script_gc				()
{
	OPTICK_EVENT("script_gc");
	LuaMemoryAfterGC = lua_gc(ai().script_engine().lua(), LUA_GCCOUNT, 0) / 1024;
	lua_gc(ai().script_engine().lua(), LUA_GCSTEP, psLUA_GCSTEP);
}

extern void draw_wnds_rects();

#include "ImGUI_Loader.h"


void CLevel::OnRender()
{
  	inherited::OnRender	();

	if (!game) return;

	OPTICK_PUSH("Level::GameOnRender");
 	Game().OnRender();
	OPTICK_POP();

	// se7kills : Выключил трасеры 
 	// BulletManager().Render();
 
	OPTICK_PUSH("HudRender::RenderUI");
 	HUD().RenderUI();
	OPTICK_POP();

	OPTICK_PUSH("ImGUI::ShowEditor");
 	ShowEditor();
	OPTICK_POP();
}

void CLevel::OnStatsNetwork(CGameFont* F)
{
	IClientStatistic& stats = GetStatistic();
	 
 	F->OutNext("ping: %u", stats.getPing());
	F->OutNext("in/out: %.1f/%.2f KB/s", stats.getReceivedPerSec() / 1000.0f, stats.getSendedPerSec() / 1000.0f);
	F->OutNext("packets in/out: %.0f/%.0f", stats.getPacketsInPerSec(), stats.getPacketsOutPerSec());
	F->OutNext("quality local: %.2f", stats.getQualityLocal());
	F->OutNext("quality remote: %.2f", stats.getQualityRemote());
}

void CLevel::OnEvent(EVENT E, u64 P1, u64 /**P2/**/P2)
{
 	if (E==eEntitySpawn)	
	{
		char	Name[128];	Name[0]=0;
		sscanf	(LPCSTR(P1),"%s", Name);
		Level().g_cl_Spawn	(Name,0xff, M_SPAWN_OBJECT_LOCAL, Fvector().set(0,0,0));
	} 
}

void	CLevel::AddObject_To_Objects4CrPr	(CGameObject* pObj)
{
	if (!pObj) return;
	
	auto it = std::find(pObjects4CrPr.begin(), pObjects4CrPr.end(), pObj);
	if (it == pObjects4CrPr.end()) 
		pObjects4CrPr.push_back(pObj);

}
void	CLevel::AddActor_To_Actors4CrPr		(CGameObject* pActor)
{
	if (!pActor) return;
	if (!smart_cast<CActor*>(pActor)) return;
	auto it = std::find(pActors4CrPr.begin(), pActors4CrPr.end(), pActor);
	if (it == pActors4CrPr.end())
		pActors4CrPr.push_back(pActor);
}

void	CLevel::RemoveObject_From_4CrPr		(CGameObject* pObj)
{
	if (!pObj) return;
	
	auto OIt = std::find(pObjects4CrPr.begin(), pObjects4CrPr.end(), pObj);
	if (OIt != pObjects4CrPr.end())
	{
		pObjects4CrPr.erase(OIt);
	}

	auto AIt = std::find(pActors4CrPr.begin(), pActors4CrPr.end(), pObj);
	if (AIt != pActors4CrPr.end())
	{
		pActors4CrPr.erase(AIt);
	}
}

void CLevel::make_NetCorrectionPrediction	()
{
	m_bNeed_CrPr	= false;
	m_bIn_CrPr		= true;
	u64 NumPhSteps = physics_world()->StepsNum();
	physics_world()->StepsNum() -= m_dwNumSteps;
	if(ph_console::g_bDebugDumpPhysicsStep&&m_dwNumSteps>10)
	{
		Msg("!!!TOO MANY PHYSICS STEPS FOR CORRECTION PREDICTION = %d !!!",m_dwNumSteps);
		m_dwNumSteps = 10;
	};
//////////////////////////////////////////////////////////////////////////////////
	physics_world()->Freeze();

	//setting UpdateData and determining number of PH steps from last received update
	for	(auto pObj : pObjects4CrPr)
	{
 		if (!pObj) continue;
		pObj->PH_B_CrPr();
	};
//////////////////////////////////////////////////////////////////////////////////
	//first prediction from "delivered" to "real current" position
	//making enought PH steps to calculate current objects position based on their updated state	
	
	for (u32 i =0; i< m_dwNumSteps; i++)	
	{
		physics_world()->Step();

		for	(auto AIt = pActors4CrPr.begin(); AIt != pActors4CrPr.end(); AIt++)
		{
			CGameObject* pActor = *AIt;
			if (!pActor || pActor->CrPr_IsActivated()) continue;
			pActor->PH_B_CrPr();
		};
	};
//////////////////////////////////////////////////////////////////////////////////
	for	(auto pObj : pObjects4CrPr)
	{
 		if (!pObj) continue;
		pObj->PH_I_CrPr();
	};
//////////////////////////////////////////////////////////////////////////////////
	if (!InterpolationDisabled())
	{
		for (u32 i =0; i<lvInterpSteps; i++)	//second prediction "real current" to "future" position
			physics_world()->Step();
		//////////////////////////////////////////////////////////////////////////////////
		for	(auto pObj : pObjects4CrPr)
		{
 			if (!pObj) continue;
			pObj->PH_A_CrPr();
		};
	};
	physics_world()->UnFreeze();

	physics_world()->StepsNum() = NumPhSteps;
	m_dwNumSteps = 0;
	m_bIn_CrPr = false;

	pObjects4CrPr.clear();
	pActors4CrPr.clear();
};

u32			CLevel::GetInterpolationSteps	()
{
	return lvInterpSteps;
};

void		CLevel::UpdateDeltaUpd	( u32 LastTime )
{
	u32 CurrentDelta = LastTime - m_dwLastNetUpdateTime;
	if (CurrentDelta < m_dwDeltaUpdate) 
		CurrentDelta = iFloor(float(m_dwDeltaUpdate * 10 + CurrentDelta) / 11);

	m_dwLastNetUpdateTime = LastTime;
	m_dwDeltaUpdate = CurrentDelta;

	if (0 == g_cl_lvInterp)
		ReculcInterpolationSteps();
	else 
	if (g_cl_lvInterp > 0)
 		lvInterpSteps = iCeil(g_cl_lvInterp / fixed_step);
};

void		CLevel::ReculcInterpolationSteps ()
{
	lvInterpSteps			= iFloor(float(m_dwDeltaUpdate) / (fixed_step*1000));
	if (lvInterpSteps > 60) 
		lvInterpSteps = 60;
	if (lvInterpSteps < 3)
		lvInterpSteps = 3;
};

bool		CLevel::InterpolationDisabled	()
{
	return g_cl_lvInterp < 0; 
};

 
void				CLevel::SetNumCrSteps		( u32 NumSteps )
{
	m_bNeed_CrPr = true;
	if (m_dwNumSteps > NumSteps) return;
	m_dwNumSteps = NumSteps;
	if (m_dwNumSteps > 1000000)
	{
		VERIFY(0);
	}
};

ALife::_TIME_ID CLevel::GetStartGameTime()
{
	return			(game->GetStartGameTime());
}

ALife::_TIME_ID CLevel::GetGameTime()
{
	return			(game->GetGameTime());
}

ALife::_TIME_ID CLevel::GetEnvironmentGameTime()
{
	return			(game->GetEnvironmentGameTime());
}

u8 CLevel::GetDayTime() 
{ 
	u32 dummy32;
	u32 hours;
	GetGameDateTime(dummy32, dummy32, dummy32, hours, dummy32, dummy32, dummy32);
	VERIFY	(hours<256);
	return	u8(hours); 
}

float CLevel::GetGameDayTimeSec()
{
	return	(float(s64(GetGameTime() % (24*60*60*1000)))/1000.f);
}

u32 CLevel::GetGameDayTimeMS()
{
	return	(u32(s64(GetGameTime() % (24*60*60*1000))));
}

float CLevel::GetEnvironmentGameDayTimeSec()
{
	return	(float(s64(GetEnvironmentGameTime() % (24*60*60*1000)))/1000.f);
}

void CLevel::GetGameDateTime	(u32& year, u32& month, u32& day, u32& hours, u32& mins, u32& secs, u32& milisecs)
{
	split_time(GetGameTime(), year, month, day, hours, mins, secs, milisecs);
}


float CLevel::GetGameTimeFactor()
{
	return			(game->GetGameTimeFactor());
}

void CLevel::SetGameTimeFactor(const float fTimeFactor)
{
	game->SetGameTimeFactor(fTimeFactor);
}

void CLevel::SetGameTimeFactor(ALife::_TIME_ID GameTime, const float fTimeFactor)
{
	game->SetGameTimeFactor(GameTime, fTimeFactor);
}

void CLevel::SetEnvironmentGameTimeFactor(u64 const& GameTime, float const& fTimeFactor)
{
	if (!game)
		return;

	game->SetEnvironmentGameTimeFactor(GameTime, fTimeFactor);
}
bool CLevel::IsServer ()
{
	if (!Server) return false;
 	return true;
}

bool CLevel::IsClient ()
{
	if (Server)
		return false;
  	return true;
}

void CLevel::OnAlifeSimulatorUnLoaded()
{
	MapManager().ResetStorage();
	GameTaskManager().ResetStorage();
}

void CLevel::OnAlifeSimulatorLoaded()
{
	MapManager().ResetStorage();
	GameTaskManager().ResetStorage();
}

void CLevel::OnSessionTerminate		(LPCSTR reason)
{
	MainMenu()->OnSessionTerminate(CStringTable().translate(reason).c_str());
}

u32	GameID()
{
	return Game().Type();
}

CZoneList* CLevel::create_hud_zones_list()
{
	hud_zones_list = xr_new<CZoneList>();
	hud_zones_list->clear();
	return hud_zones_list;
}

// -------------------------------------------------------------------------------------------------

BOOL CZoneList::feel_touch_contact( CObject* O )
{
	TypesMapIt it	= m_TypesMap.find(O->cNameSect());
	bool res		= ( it != m_TypesMap.end() );

	CCustomZone *pZone = smart_cast<CCustomZone*>(O);
	if ( pZone && !pZone->IsEnabled() )
	{
		res = false;
	}
	return res;
}

CZoneList::CZoneList()
{
}

CZoneList::~CZoneList()
{
	clear();
	destroy();
}
 
// Saving 
void	CLevel::net_Save(LPCSTR name)		// Game Save
{
	if (0 == Server) {
		Msg("KERNEL::Can't save game on pure client");
		return;
	}

	// 1. Create stream
	CMemoryWriter			fs;

	// 2. Description
	fs.open_chunk(fsSLS_Description);
	fs.w_stringZ(net_SessionName());
	fs.close_chunk();

	// 3. Server state
	fs.open_chunk(fsSLS_ServerState);
	Server->SLS_Save(fs);
	fs.close_chunk();

	// Save it to file
	fs.save_to(name);
}
