#include "stdafx.h"
#include "hwid_collect.h"
#include "Level.h"
#include "Level_Bullet_Manager.h"
#include "xrserver.h"
#include "xrmessages.h"
#include "game_cl_base.h"
#include "PHCommander.h"
#include "net_queue.h"
#include "MainMenu.h"
#include "space_restriction_manager.h"
#include "ai_space.h"
#include "script_engine.h"
#include "stalker_animation_data_storage.h"
#include "client_spawn_manager.h"
#include "seniority_hierarchy_holder.h"
#include "UIGameCustom.h"
#include "string_table.h"
#include "UI/UIGameTutorial.h"
#include "ui/UIPdaWnd.h"
#include "../xrNetServer/NET_AuthCheck.h"

#include "../xrphysics/physicscommon.h"
 
#include "Actor.h"
#include "Weapon.h"
#include "Inventory.h"

#pragma optimize("", off)

const int max_objects_size			= 2*1024;
const int max_objects_size_in_save	= 8*1024;

extern bool	g_b_ClearGameCaptions;
extern CUISequencer* g_tutorial;
extern CUISequencer* g_tutorial2;
 
void CLevel::ClearAllObjects()
{
 	u32 CLObjNum = Level().Objects.o_count();
	bool ParentFound = true;
	while (ParentFound)
	{
		ParentFound = false;
		for (u32 i = 0; i < CLObjNum; i++)
		{
			CObject* pObj = Level().Objects.o_get_by_iterator(i);
			if (pObj->H_Parent())
			{
				pObj->H_SetParent(0, false);
				ParentFound = true;
			}
		};
	};

	CLObjNum = Level().Objects.o_count();

	for (u32 i = 0; i < CLObjNum; i++)
	{
		CObject* pObj = Level().Objects.o_get_by_iterator(i);
		if (pObj->H_Parent())
		{
			Msg("! ERROR (GameObject): GE_DESTROY arrived to object[%d][%s], that has parent[%d][%s], frame[%d]",
				pObj->ID(), pObj->cNameSect().c_str(),
				pObj->H_Parent()->ID(), pObj->H_Parent()->cName().c_str(), Device.dwFrame);
			break;
		}
		pObj->setDestroy(TRUE);

		//-------------------------------------------------------------
		ParentFound = true;
		//-------------------------------------------------------------
	};

	ProcessGameEvents();
};

void CLevel::remove_objects	()
{
 	BOOL						b_stored = true;
	
	int loop = 5;
	while (loop)
	{
	
		if (OnServer()) 
  			Server->SLS_Clear		();
		else
		{
			for (auto ITEM : Level().Objects.objects_active)
				ITEM->H_SetParent(nullptr, false);
			ClearAllObjects();
		}

		for (int i = 0; i < 20; ++i)
		{
				snd_Events.clear();
				// hack
				++(Device.dwFrame);
				ClientReceive();
				ProcessGameEvents();
				Objects.Update(false);
				Objects.DestroyRelcase();
		}
 
		Msg("Objects remove elapsed: %u", Objects.o_count());

		if (Objects.o_count() == 0)
			break;
		else
			--loop;
	}



	// Для клиента так будет быстрее и надежней !!!
	Objects.Unload();




	BulletManager().Clear		();
	ph_commander().clear		();
	ph_commander_scripts().clear();

	space_restriction_manager().clear	();

	g_b_ClearGameCaptions		= true;

	ai().script_engine().collect_all_garbage	();
 	stalker_animation_data_storage().clear		();
	
	VERIFY										(Render);
	Render->models_Clear						(FALSE);
 	Render->clear_static_wallmarks				();

	if(!g_dedicated_server)
	{
		VERIFY										(client_spawn_manager().registry().empty());
		client_spawn_manager().clear			();
	}
}

void CLevel::net_Stop		()
{
	// se7kills
	if (OnServer() )		// На сервере не нужно ждать остановки !
		Debug.LogStackTrace("Fucking Dissconnect called: ", true);
 
	Msg("* Level Network stoping !");

	script_client_events.clear();

	if(CurrentGameUI())
	{
		CurrentGameUI()->HideShownDialogs();
		CurrentGameUI()->PdaMenu().Reset();
	}

	if(g_tutorial && !g_tutorial->Persistent())
		g_tutorial->Stop();

	if(g_tutorial2 && !g_tutorial->Persistent())
		g_tutorial2->Stop();

	bReady						= false;
	m_bGameConfigStarted		= FALSE;
 
	if (!IsGameTypeSingle())
	{
		SafeFunctor<void>	funct;
		R_ASSERT(ai().script_engine().functor("mp_disconnect.before_remove_objects", funct));
		funct();
	}

	remove_objects();

	if (!IsGameTypeSingle())
	{
		SafeFunctor<void>	funct2;
		R_ASSERT(ai().script_engine().functor("mp_disconnect.after_remove_objects", funct2));
		funct2();
	}
	
	//WARNING ! remove_objects() uses this flag, so position of this line must e here ..
	game_configured				= FALSE;
	
	IGame_Level::net_Stop		();
	NET_CLIENT_CLASS::Disconnect		();

	if (Server) 
	{
		Server->Disconnect		();
		xr_delete				(Server);
	}

	ai().script_engine().collect_all_garbage	();
}
 
// Sync client-server data
u64 LastUpdateClientData = 0;
void CLevel::ClientSend()
{
 	if ( !net_HasBandwidth() ) return;

	NET_Packet				P;
 	//----------- for E3 -----------------------------
	{
		if (CurrentControlEntity()) 
		{
			CObject* pObj = CurrentControlEntity();
			
			// EXPORT ACTIVE SLOT
			CActor* a = smart_cast<CActor*> (CurrentControlEntity());
			if (a)
				a->SyncPacketSlot();

			// EXPORT ACTOR ORIGINAL
			if (!pObj->getDestroy() && pObj->net_Relevant())
			{				
				P.w_begin		(M_CL_UPDATE);
				

				P.w_u16			(u16(pObj->ID()));
				P.w_u32			(0);	//reserved place for client's ping

				pObj->net_Export			(P);

				if (P.B.count>9)				
				{
					if (!OnServer())
						Send	(P, net_flags(FALSE));
				}				
			}			
  		}
	};
 
	if (OnClient()) return;

	//-------------------------------------------------
	if (LastUpdateClientData > Device.dwTimeGlobal) return;
	LastUpdateClientData = Device.dwTimeGlobal + 1000; // Раз в секунду обновляем состояние Клиенских обьектов !
	 
 	// Выделяем большой кусок чтобы не реалоцировать !
	NET_Packet	 Pupd (128*1024);
	Pupd.w_begin						(M_UPDATE);
	Objects.net_ExportList	(&Pupd);
 	if (Pupd.B.count>2)
 		Send	(Pupd, net_flags(FALSE));
}

u32	CLevel::Objects_net_Save	(NET_Packet* _Packet, u32 start, u32 max_object_size)
{
	NET_Packet& Packet	= *_Packet;
	u32			position;
	for (; start<Objects.o_count(); start++)	
	{
		CObject		*_P = Objects.o_get_by_iterator(start);
		CGameObject *P = smart_cast<CGameObject*>(_P);
  		if (P && !P->getDestroy() && P->net_SaveRelevant())
		{
			Packet.w_u16			(u16(P->ID())	);
			Packet.w_chunk_open16	(position);
			P->net_Save				(Packet);
			Packet.w_chunk_close16	(position);
			if (max_object_size >= (NET_PacketSizeLimit - Packet.w_tell()))
				break;
		}
	}
	return	++start;
}

void CLevel::ClientSave	()
{
	NET_Packet		P;
	u32				start	= 0;

	for (;;) 
	{
		P.w_begin	(M_SAVE_PACKET);
		
		start		= Objects_net_Save(&P, start, max_objects_size_in_save);

		if (P.B.count>2)
			Send	(P, net_flags(FALSE));
		else
			break;
	}
}

//extern	XRPHYSICS_API	float		phTimefactor;
extern					BOOL		g_SV_Disable_Auth_Check;

void CLevel::Send		(NET_Packet& P, u32 dwFlags, u32 dwTimeout)
{
	// optimize the case when server located in our memory
	if (Server)
	{
		ClientID	_clid;
		_clid.set	(1);
		Server->OnMessage		(P,	_clid );
	}
	else
	{
		NET_CLIENT_CLASS::Send(P, dwFlags, dwTimeout);
	}

	if (g_pGameLevel && Level().game && GameID() != eGameIDSingle && !g_SV_Disable_Auth_Check)	
	{
		// anti-cheat
		phTimefactor		= 1.f					;
		psDeviceFlags.set	(rsConstantFPS,FALSE)	;	
	}
}

void CLevel::net_Update	()
{
	if (game_configured)
	{
		OPTICK_EVENT("CLIENT SENDING");
		ClientSend();
	}

	// If server - perform server-update
	if (Server && OnServer())	
	{
		OPTICK_EVENT("SERVER GAME UPDATE");
		Server->Update();
	}
}

const int ConnectionTimeOut = 60000; //1 min

BOOL			CLevel::Connect2Server				(LPCSTR options)
{
	NET_Packet P;
	m_bConnectResultReceived = false;
	m_bConnectResult = true;

	xr_auth_strings_t	tmp_ignore;
	xr_auth_strings_t	tmp_check;
	fill_auth_check_params	(tmp_ignore, tmp_check);
	FS.auth_generate		(tmp_ignore, tmp_check);

	if (!Connect(options))		return	FALSE;

	if (true)
	{
		u32 EndTime = GetTickCount() + ConnectionTimeOut;
		while (!HasSessionName())
		{
			Sleep(5);
 			if (GetTickCount() > EndTime || net_isFails_Connect())
			{
				OnConnectRejected();
				Disconnect();
				return	FALSE;
			}
		}
 
 		EndTime = GetTickCount() + ConnectionTimeOut;
 		while (!m_bConnectResultReceived)
		{
			ClientReceive();
			Sleep(5);
			if (Server)
				Server->Update();

			u32 CurTime = GetTickCount();
			if (CurTime > EndTime)
			{
				NET_Packet	P;
				P.B.count = 0;
				P.r_pos = 0;

				P.w_u8(0);
				P.w_u8(0);
				P.w_stringZ("Data verification failed. Cheater?");

				OnConnectResult(&P);
			}

			if (net_isFails_Connect())
			{
				OnConnectRejected();
				Disconnect();
				return	FALSE;
			}
		}
	}

	Msg ("%c client : connection %s - <%s>", m_bConnectResult ?'*':'!', m_bConnectResult ? "accepted" : "rejected", m_sConnectResult.c_str());

	if(!m_bConnectResult) 
	{
		if(Server)
		{
			Server->Disconnect		();
			xr_delete				(Server);
		}
		OnConnectRejected			();	
		Disconnect					();
		return FALSE		;
	};
	
	net_Syncronize(); // parallel

	while (!net_IsSyncronised()) 
	{
		Sleep(1);
		if (net_Disconnected)
		{
			OnConnectRejected();
			Disconnect();
			return FALSE;
		}
	};

	return TRUE;
};

void			CLevel::OnBuildVersionChallenge		()
{
	NET_Packet P;
	P.w_begin				(M_CL_AUTH);
	u64 auth = FS.auth_get();
	P.w_u64					(auth);

	P.w_stringZ(Core.UserLogin);
 	P.w_stringZ(Core.UserPassword);

	const std::string hwid = CollectHWIDString();
	P.w_stringZ(hwid.c_str());

	Msg("Sending Build Version Challenge : %s | Pass: %s | HWID: %s", Core.UserLogin, Core.UserPassword, hwid.c_str());

	Send				(P, net_flags(TRUE, TRUE, TRUE, TRUE));
};

void CLevel::OnConnectResult(NET_Packet*	P)
{

	// multiple results can be sent during connection they should be "AND-ed"
	m_bConnectResultReceived	= true;
	u8	result					= P->r_u8();
	u8  res1					= P->r_u8();
	 
	string512 ResultStr;	
	P->r_stringZ_s				(ResultStr, sizeof(ResultStr) );
	ClientID tmp_client_id;
	P->r_clientID				(tmp_client_id);
	SetClientID					(tmp_client_id);

	Msg("On Connection Result Recived:  Result: %u | data: %s", result, ResultStr);
	 
	if (!result)				
	{
		m_bConnectResult	= false			;	
		switch (res1)
		{
			case ecr_data_verification_failed:		//Standart error
			{
				if (strstr(ResultStr, "Data verification failed. Cheater?"))
					MainMenu()->SetErrorDialog(CMainMenu::ErrDifferentVersion);
			}break;
 
			case ecr_password_verification_failed:		//login+password
 			{
				MainMenu()->SetErrorDialog(CMainMenu::ErrInvalidPassword);
			}break;
		
			case ecr_have_been_banned:
			{
				if (!xr_strlen(ResultStr))
				{
					MainMenu()->OnSessionTerminate(
						CStringTable().translate("st_you_have_been_banned").c_str()
					);
				} else
				{
					MainMenu()->OnSessionTerminate(
						CStringTable().translate(ResultStr).c_str()
					);
				}
			}break;
	
			case ecr_profile_error:
			{
				if (!xr_strlen(ResultStr))
				{
					MainMenu()->OnSessionTerminate(
						CStringTable().translate("st_profile_error").c_str()
					);
				} else
				{
					MainMenu()->OnSessionTerminate(
						CStringTable().translate(ResultStr).c_str()
					);
				}
			}
		}
	};	
	m_sConnectResult			= ResultStr;
};


void				CLevel::OnInvalidHost			()
{
	NET_CLIENT_CLASS::OnInvalidHost();
	if (MainMenu()->GetErrorDialogType() == CMainMenu::ErrNoError)
		MainMenu()->SetErrorDialog(CMainMenu::ErrInvalidHost);
};

void				CLevel::OnInvalidPassword		()
{
	NET_CLIENT_CLASS::OnInvalidPassword();
	MainMenu()->SetErrorDialog(CMainMenu::ErrInvalidPassword);
};

void				CLevel::OnSessionFull			()
{
	NET_CLIENT_CLASS::OnSessionFull();
	if (MainMenu()->GetErrorDialogType() == CMainMenu::ErrNoError)
		MainMenu()->SetErrorDialog(CMainMenu::ErrSessionFull);
}

void				CLevel::OnConnectRejected		()
{
	NET_CLIENT_CLASS::OnConnectRejected();
};

void				CLevel::net_OnChangeSelfName			(NET_Packet* P)
{
	if (!P) return;
	string64 NewName			;
	P->r_stringZ(NewName)		;
	
	if (!strstr(*m_caClientOptions, "/name="))
	{
		string1024 tmpstr;
		xr_strcpy(tmpstr, *m_caClientOptions);
		xr_strcat(tmpstr, "/name=");
		xr_strcat(tmpstr, NewName);
		m_caClientOptions = tmpstr;
	}
	else
	{
		string1024 tmpstr;
		xr_strcpy(tmpstr, *m_caClientOptions);
		*(strstr(tmpstr, "name=")+5) = 0;
		xr_strcat(tmpstr, NewName);
		const char* ptmp = strstr(strstr(*m_caClientOptions, "name="), "/");
		if (ptmp)
			xr_strcat(tmpstr, ptmp);
		m_caClientOptions = tmpstr;
	}
}
