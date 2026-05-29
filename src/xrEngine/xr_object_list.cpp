#include "stdafx.h"
#include "igame_level.h"
#include "igame_persistent.h"

#include "xrSheduler.h"
#include "xr_object_list.h"
#include "std_classes.h"

#include "xr_object.h"
#include "../xrCore/net_utils.h"

#include "CustomHUD.h"
#include <atomic>
#pragma warning(disable: 4995)
  
class fClassEQ
{
	CLASS_ID cls;
public:
	fClassEQ(CLASS_ID C) : cls(C) {};
	IC bool operator() (CObject* O) { return cls==O->CLS_ID; }
};
 
CObjectList::CObjectList	( ) : m_owner_thread_id		(GetCurrentThreadId())
{
	objects_npc.clear();
	objects_active.clear();
	objects_sleeping.clear();

	SecureZeroMemory				(map_NETID, 0xffff*sizeof(CObject*));
}

CObjectList::~CObjectList	( )
{
	R_ASSERT				( objects_active.empty()	);
	R_ASSERT				( objects_sleeping.empty()	);
	R_ASSERT				( destroy_queue.empty()		);
}

CObject*	CObjectList::FindObjectByName	( shared_str name )
{
	for (Objects::iterator I=objects_active.begin(); I!=objects_active.end(); I++)
		if ((*I)->cName().equal(name))	return (*I);
	for (Objects::iterator I=objects_sleeping.begin(); I!=objects_sleeping.end(); I++)
		if ((*I)->cName().equal(name))	return (*I);
	return	NULL;
}

CObject*	CObjectList::FindObjectByName	( LPCSTR name )
{
	return	FindObjectByName				(shared_str(name));
}

CObject*	CObjectList::FindObjectByCLS_ID	( CLASS_ID cls )
{
	{
		Objects::iterator O	= std::find_if(objects_active.begin(),objects_active.end(),fClassEQ(cls));
		if (O!=objects_active.end())	return *O;
	}
	{
		Objects::iterator O	= std::find_if(objects_sleeping.begin(),objects_sleeping.end(),fClassEQ(cls));
		if (O!=objects_sleeping.end())	return *O;
	}

	return	NULL;
}
 
void	CObjectList::o_remove		( Objects&	v,  CObject* O)
{
	Objects::iterator _i	= std::find(v.begin(),v.end(),O);
	if (v.end() != _i)
		v.erase					(_i);
}

bool	CObjectList::o_remove_safe ( Objects& v, CObject* O)
{
	Objects::iterator _i = std::find(v.begin(), v.end(), O);
	if (v.end() != _i)
	{
		v.erase(_i);
		return true;
	}
	else
		return false;
}
 
void	CObjectList::o_activate		( CObject*		O		)
{
 	o_remove					(objects_sleeping, O);

	// Регистрация в обновляторе 
	if (O->IsMonster() || O->IsStalker())
		objects_npc.push_back(O);
 	
	// *  Регистрация в обновляторе Закончена * 
	objects_active.push_back(O);
}

void	CObjectList::o_sleep		( CObject*		O		)
{
 	o_remove					(objects_active, O);	
 	objects_sleeping.push_back	(O);

	// Remove NPC
	o_remove_safe(objects_npc, O);
}

// TODO ADD FOR ALL PLAYERS UPDATES (IF Is HOST)
bool isNeedUpdate(CObject* O)
{
	if (O->IsSpectator() || O->IsActor())
		return true;

	Fvector pos = O->H_Parent() ? O->H_Parent()->Position() : O->Position();
	float d = Device.vCameraPosition.distance_to(pos);
	if (O->IsPhysicObject() && d > 30)
		return false;

	if (d < 200)
		return true;
	else
		return false;
}
 

void	CObjectList::SingleUpdate(CObject* O)
{		
 	// UpdateCL Add Profiler
   	OPTICK_EVENT("Real Update");
	if (Device.dwFrame == O->dwFrame_UpdateCL)			return;

	CObject* Parent = O->H_Parent();
	if (Parent) SingleUpdateClient(Parent);

	O->UpdateCL();
	O->dwFrame_UpdateCL = Device.dwFrame;
}  

void CObjectList::SingleUpdateClient(CObject* O)
{
	if (Device.dwFrame == O->dwFrame_UpdateCL)			return;
	if (O->LastDistanceUpdateCL >= Device.dwTimeGlobal) return;

	CObject* Parent = O->H_Parent();
	if (Parent) SingleUpdateClient(Parent);

	// UpdateCL Add Profiler
	O->LastDistanceUpdateCL = Device.dwTimeGlobal + 500 + Random.randI(0, 50);
	if (isNeedUpdate(O))
	{
		O->UpdateCL();
		O->dwFrame_UpdateCL = Device.dwFrame;
		O->LastDistanceUpdateCL = Device.dwTimeGlobal;
	}
}


extern ENGINE_API	bool g_dedicated_server;
void CObjectList::Update(bool bForce)
{
 	if (!Device.Paused() || bForce)
	{
		Device.Statistic->UpdateClient.Begin();

		if (g_dedicated_server)
		{
			OPTICK_PUSH("Update Objects")
			Objects ContainerSafe = objects_active;
			for (auto& O : ContainerSafe)
			{
   				SingleUpdate(O);
 			}
			OPTICK_POP();
 
			OPTICK_PUSH("Update LUA CustomMonster")

			Objects ContainerNPS = objects_npc;
			for (auto& O : ContainerNPS)
 				O->UpdateCL_Lua();
 			OPTICK_POP();
		}
		else
		{
			OPTICK_PUSH("Update Objects")
			Objects ContainerSafe = objects_active;
			for (auto& O : ContainerSafe)
			{
				SingleUpdateClient(O);
			}
			OPTICK_POP();
		}
  		
   		Device.Statistic->UpdateClient.End();
   	}
}

void CObjectList::DestroyRelcase()
{
 	// Destroy
	Device.Statistic->NetworkRelcase.Begin();

	if (!destroy_queue.empty())
	{
 		OPTICK_EVENT("Relcase Objects")
		for (auto& O : objects_active)   { O->net_Relcase(); }
		for (auto& O : objects_sleeping) { O->net_Relcase(); }
  
		{
			OPTICK_EVENT("Relcase Sound");
			Sound->object_relcase(nullptr);
		}
		 

		{
			OPTICK_EVENT("Relcase Callbacks");
			for (auto& Pair : m_relcase_callbacks_classes)
			{
				Pair.m_Callback();
			}
		}

 
		// Ну иле передалть relcase_callback в такой вид !
		g_hud->net_Relcase();
		 
		// Destroy
		OPTICK_EVENT("memory clearing");
		std::for_each(destroy_queue.begin(), destroy_queue.end(), [&](CObject* O)
		{
			g_pGameLevel->SoundEvent_OnNetRelcase(O); // Relcase

			O->net_Destroy();
			DestroyCObject(O);			// xr_delete вызывает Деалокатор !!!
 		});
		destroy_queue.clear();
	}

	Device.Statistic->NetworkRelcase.End();
}

void CObjectList::net_Register		(CObject* O)
{
	R_ASSERT		(O);
	R_ASSERT		(O->ID() < 0xffff);
	map_NETID[O->ID()] = O;
}

void CObjectList::net_Unregister	(CObject* O)
{
	if (O->ID() < 0xffff)				//demo_spectator can have 0xffff
		map_NETID[O->ID()] = NULL;
}
 
void	CObjectList::net_ExportList(NET_Packet* _Packet)
{
	NET_Packet& Packet = *_Packet;
	u32			position;

	for (u32 start = 0; start < 65535; start++)
	{
		CObject* P = map_NETID[start];
		if (!P) continue;

		if (P->net_Relevant() && !P->getDestroy()) 
		{
			Packet.w_u16(u16(P->ID()));
			Packet.w_chunk_open8(position);
			P->net_Export(Packet);
			Packet.w_chunk_close8(position);
		}
	}
}

void CObjectList::net_ImportList(NET_Packet* Packet)
{
	shared_str prev_item;

 	while (!Packet->r_eof())
	{
		u16 ID;		
		Packet->r_u16(ID);
 
		u8  size;
		Packet->r_u8(size);


		CObject* GameObject = net_Find(ID);
		if (GameObject)
		{
			u32 start = Packet->r_tell();
 			GameObject->SyncRead(Packet);

			u32 rsize = Packet->r_tell() - start;
 			if (rsize != size)
			{
				Msg("Network import failed bytes (%u) != (%u)  section: %s | prev: %s", size, rsize, *GameObject->cNameSect(),* prev_item);
				break;
			}

			prev_item = GameObject->cName();
 		} 
		else	
			Packet->r_advance(size);
	}
}
 
void CObjectList::Load		()
{
	R_ASSERT				(objects_active.empty() && destroy_queue.empty() && objects_sleeping.empty());
}

void CObjectList::Unload	( )
{
	destroy_queue.clear();

	// Destroy objects
	while (objects_sleeping.size())
	{
		CObject*	O	= objects_sleeping.back	();
 		O->setDestroy	( true );
		O->net_Destroy	(   );
		DestroyCObject( O );
	}

	while (objects_active.size())
	{
		CObject*	O	= objects_active.back	();
 		O->setDestroy	( true );
		O->net_Destroy	(   );
		DestroyCObject( O );
	}
}

CObject*	CObjectList::Create				( LPCSTR	name	)
{
	CObject*	O				= g_pGamePersistent->ObjectPool.create(name);
 	objects_sleeping.push_back	(O);
	return						O;
}

bool CObjectList::UnregisterFromList(Objects& OList, CObject* O)
{
	auto& _i = std::find(OList.begin(), OList.end(), O);
	if (_i != OList.end())
	{
		OList.erase(_i);
		return true;
	}
	
	return false;
}

void		CObjectList::DestroyCObject			( CObject*	O		)
{
	if (0==O) return;
		net_Unregister(O);

 	// active/inactive
 	if (!UnregisterFromList(objects_active, O))
	if (!UnregisterFromList(objects_sleeping, O))
  		Msg("Cannot Unregister: %s", *O->cNameSect());

	// Удаление из списка обновлений 
	o_remove_safe(objects_npc, O);
 	g_pGamePersistent->ObjectPool.destroy	(O);
}
 
bool CObjectList::dump_all_objects()
{
	return false;
}

void CObjectList::register_object_to_destroy(CObject *object_to_destroy)
{ 
	object_to_destroy->shedule.destroy_relcase = true;					// Помечаем !
	object_to_destroy->destroy_relcase = true;
 	destroy_queue.push_back	(object_to_destroy);

 	for(auto& O : objects_active)
	{
		if (!O->getDestroy() && O->H_Parent() == object_to_destroy)
		{
			O->destroy_relcase = true;
			O->shedule.destroy_relcase = true;
			O->setDestroy(TRUE);
		}
 	}
  
	for(auto& O : objects_sleeping)
	{
		if (!O->getDestroy() && O->H_Parent() == object_to_destroy)
		{
			O->destroy_relcase = true;
			O->shedule.destroy_relcase = true;
			O->setDestroy(TRUE);
		}
 	}
}

// Relcase Classes
// Старое дерьмо нужно заменить на std::function иле чет аналогичное !
void CObjectList::relcase_register(RELCASE_CALLBACK cb, int* ID)
{
	*ID = m_relcase_callbacks.size();
	m_relcase_callbacks.push_back(SRelcasePair(ID, cb));
}

void CObjectList::relcase_unregister(int* ID)
{
 	m_relcase_callbacks[*ID] = m_relcase_callbacks.back();
	*m_relcase_callbacks.back().m_ID = *ID;
	m_relcase_callbacks.pop_back();
}

// Старое дерьмо нужно заменить на std::function иле чет аналогичное !
void CObjectList::relcase_class_register(RELCASE_CALLBACK_CLASS cb, int* ID)
{
	*ID = m_relcase_callbacks_classes.size();
	m_relcase_callbacks_classes.push_back(SRelcaseClassPair(ID, cb));
}

// Исправил свой косяк по ID не чистились правильные таски !
void CObjectList::relcase_class_unregister(int* ID)
{
 	m_relcase_callbacks_classes[*ID] = m_relcase_callbacks_classes.back();
	*m_relcase_callbacks_classes.back().m_ID = *ID;
	m_relcase_callbacks_classes.pop_back();
}
 