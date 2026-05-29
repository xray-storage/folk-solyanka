////////////////////////////////////////////////////////////////////////////
//	Module 		: script_binder_object_wrapper.cpp
//	Created 	: 29.03.2004
//  Modified 	: 29.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Script object binder wrapper
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "script_binder_object_wrapper.h"
#include "script_game_object.h"
#include "xrServer_Objects_ALife.h"

CScriptBinderObjectWrapper::CScriptBinderObjectWrapper(CScriptGameObject* object) : CScriptBinderObject(object)
{
}

CScriptBinderObjectWrapper::~CScriptBinderObjectWrapper()
{
}

void CScriptBinderObjectWrapper::reinit()
{
	try
	{
		call_member_safe<void>("reinit");
		// luabind::call_member<void>(this, "reinit");
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during net_Spawn %s", m_object->Name());
		ai().script_engine().print_stack();
	}
}

void CScriptBinderObjectWrapper::reinit_static(CScriptBinderObject* script_binder_object)
{
	script_binder_object->CScriptBinderObject::reinit();
}

void CScriptBinderObjectWrapper::reload(LPCSTR section)
{
	try
	{
		call_member_safe<void>("reload", section);
		//luabind::call_member<void>(this, "reload", section);
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during net_Spawn %s", m_object->Name());
		ai().script_engine().print_stack();
	}
}

void CScriptBinderObjectWrapper::reload_static(CScriptBinderObject* script_binder_object, LPCSTR section)
{
	script_binder_object->CScriptBinderObject::reload(section);
}

bool CScriptBinderObjectWrapper::net_Spawn(SpawnType DC)
{
	bool called = false;

	try
	{
		called = call_member_safe<bool>("net_spawn", DC);
		// called = luabind::call_member<bool>(this, "net_spawn", DC);
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during net_Spawn %s", m_object->Name());
		ai().script_engine().print_stack();
	}

	return							(called);
}

bool CScriptBinderObjectWrapper::net_Spawn_static(CScriptBinderObject* script_binder_object, SpawnType DC)
{
	return							(script_binder_object->CScriptBinderObject::net_Spawn(DC));
}

void CScriptBinderObjectWrapper::net_Destroy()
{
	try
	{
		call_member_safe<void>("net_destroy");
 	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during net_destroy %s", m_object->Name());
		ai().script_engine().print_stack();
	}
}

void CScriptBinderObjectWrapper::net_Destroy_static(CScriptBinderObject* script_binder_object)
{
	script_binder_object->CScriptBinderObject::net_Destroy();
}

void CScriptBinderObjectWrapper::net_Import(NET_Packet* net_packet)
{
	try
	{
		call_member_safe<void>("net_import", net_packet);
		// luabind::call_member<void>(this, "net_import", net_packet);
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during net_Import %s", m_object->Name());
		ai().script_engine().print_stack();
	}
}

void CScriptBinderObjectWrapper::net_Import_static(CScriptBinderObject* script_binder_object, NET_Packet* net_packet)
{
	script_binder_object->CScriptBinderObject::net_Import(net_packet);
}

void CScriptBinderObjectWrapper::net_Export(NET_Packet* net_packet)
{
	try
	{
		call_member_safe<void>("net_export", net_packet);
		// luabind::call_member<void>(this, "net_export", net_packet);
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during net_Export %s", m_object->Name());
		ai().script_engine().print_stack();
	}
}

void CScriptBinderObjectWrapper::net_Export_static(CScriptBinderObject* script_binder_object, NET_Packet* net_packet)
{
	script_binder_object->CScriptBinderObject::net_Export(net_packet);
}

void CScriptBinderObjectWrapper::shedule_Update(u32 time_delta)
{
	try
	{
		call_member_safe<void>("update", time_delta);

		// luabind::call_member<void>(this, "update", time_delta);
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during shedule_Update %s", m_object->Name());
		ai().script_engine().print_stack();
	}
}

void CScriptBinderObjectWrapper::shedule_Update_static(CScriptBinderObject* script_binder_object, u32 time_delta)
{
	script_binder_object->CScriptBinderObject::shedule_Update(time_delta);
}

void CScriptBinderObjectWrapper::save(NET_Packet* output_packet)
{
	try
	{
		call_member_safe<void>("save", output_packet);

		//luabind::call_member<void>(this, "save", output_packet);
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during save %s", m_object->Name());
		ai().script_engine().print_stack();
	}
}

void CScriptBinderObjectWrapper::save_static(CScriptBinderObject* script_binder_object, NET_Packet* output_packet)
{
	script_binder_object->CScriptBinderObject::save(output_packet);
}

void CScriptBinderObjectWrapper::load(IReader* input_packet)
{
	try
	{
		call_member_safe<void>("load", input_packet);
		// luabind::call_member<void>(this, "load", input_packet);
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during load %s", m_object->Name());
		ai().script_engine().print_stack();
	}
}

void CScriptBinderObjectWrapper::load_static(CScriptBinderObject* script_binder_object, IReader* input_packet)
{
	script_binder_object->CScriptBinderObject::load(input_packet);
}

bool CScriptBinderObjectWrapper::net_SaveRelevant()
{
	bool ret = 0;
	try
	{
		ret = call_member_safe<bool>("net_save_relevant");

		// ret = luabind::call_member<bool>(this, "net_save_relevant");
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during net_save_relevant %s", m_object->Name());
		ai().script_engine().print_stack();
	}
	return ret;
}

bool CScriptBinderObjectWrapper::net_SaveRelevant_static(CScriptBinderObject* script_binder_object)
{
	return							(script_binder_object->CScriptBinderObject::net_SaveRelevant());
}

void CScriptBinderObjectWrapper::net_Relcase(CScriptGameObject* object)
{
	try
	{
		//		luabind::call_member<void>(this, "net_Relcase", object);
	}
	catch (...)
	{
		Msg("CScriptBinderObjectWrapper crashed during net_Relcase %s", m_object->Name());
		ai().script_engine().print_stack();
	}
}

void CScriptBinderObjectWrapper::net_Relcase_static(CScriptBinderObject* script_binder_object, CScriptGameObject* object)
{
	script_binder_object->CScriptBinderObject::net_Relcase(object);
}