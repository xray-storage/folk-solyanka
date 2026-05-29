////////////////////////////////////////////////////////////////////////////
//	Module 		: script_binder.cpp
//	Created 	: 26.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Script objects binder
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "ai_space.h"
#include "script_engine.h"
#include "script_binder.h"
#include "xrServer_Objects_ALife.h"
#include "script_binder_object.h"
#include "script_game_object.h"
#include "gameobject.h"
#include "level.h"

// comment next string when commiting
CScriptBinder::CScriptBinder		()
{
	init					();
}

CScriptBinder::~CScriptBinder		()
{
	VERIFY					(!m_object);
}

void CScriptBinder::init			()
{
	m_object				= 0;
}

void CScriptBinder::clear			()
{
	try
	{
		xr_delete			(m_object);
	}
	catch(...) {
		m_object			= 0;
	}
	init					();
}

void CScriptBinder::reinit			()
{
	if (m_object)
	{
		try
		{
			m_object->reinit	();
		}
		catch(...) 
		{
			ai().script_engine().print_stack();
			clear			();
		}
	}
}

void CScriptBinder::Load			(LPCSTR section)
{
}

void CScriptBinder::reload			(LPCSTR section)
{
	if (Level().ClientData_AlifeOff())
		return;


	VERIFY					(!m_object);
	if (!pSettings->line_exist(section,"script_binding"))
		return;
	
	SafeFunctor<void>	lua_function;
	if (!ai().script_engine().functor(pSettings->r_string(section,"script_binding"),lua_function)) 
	{
		ai().script_engine().script_log	(ScriptStorage::eLuaMessageTypeError,"function %s is not loaded!",pSettings->r_string(section,"script_binding"));
		return;
	}
	
	CGameObject				*game_object = smart_cast<CGameObject*>(this);

	try 
	{
		lua_function		(game_object ? game_object->lua_game_object() : 0);
	}
	catch(...)
	{
		ai().script_engine().print_stack();
		//R_ASSERT3(0, "Script binder crashed during getting lua game object", m_object->m_object->Name());
		clear				();
		return;
	}

	if (m_object) 
	{
		try
		{
			m_object->reload(section);
		}
		catch(...) 
		{
			ai().script_engine().print_stack();
			//R_ASSERT3(0, "Script binder crashed during reload", m_object->m_object->Name());
			clear			();
		}
	}
}

BOOL CScriptBinder::net_Spawn		(CSE_Abstract* DC)
{
	CSE_Abstract			*abstract = (CSE_Abstract*)DC;
	CSE_ALifeObject			*object = smart_cast<CSE_ALifeObject*>(abstract);
	if (object && m_object) {
		try 
		{
			return			((BOOL)m_object->net_Spawn(object));
		}
		catch(...) 
		{
			ai().script_engine().print_stack();
			//R_ASSERT3(0, "Script binder crashed during net_Spawn", m_object->m_object->Name());
			clear			();
		}
	}
	return					(TRUE);
}

void CScriptBinder::net_Destroy		()
{
	if (m_object) 
	{
		try 
		{
			m_object->net_Destroy	();
		}
		catch(...) 
		{
			ai().script_engine().print_stack();
			//R_ASSERT3(0, "Script binder crashed during net_Destroy", m_object->m_object->Name());
			clear			();
		}
	}

	xr_delete				(m_object);
}

void CScriptBinder::set_object		(CScriptBinderObject *object)
{
	if (!Level().ClientData_AlifeOff())  
	{
		m_object			= object;
	}
	else
	{
 		m_object = 0;
		xr_delete			(object);
	}
}

void CScriptBinder::shedule_Update	(u32 time_delta)
{
	OPTICK_EVENT("CScriptBinder:: update");
	if (m_object) 
	{
		try 
		{
			m_object->shedule_Update	(time_delta);
		}
		catch(...) 
		{
			ai().script_engine().print_stack();
			clear			();
		}
	}
}

void CScriptBinder::save			(NET_Packet &output_packet)
{
	if (m_object)
	{
		try 
		{
			m_object->save	(&output_packet);
		}
		catch(...)
		{
			ai().script_engine().print_stack();
			clear			();
		}
	}
}

void CScriptBinder::load			(IReader &input_packet)
{
	if (m_object) 
	{
		try
		{
			m_object->load	(&input_packet);
		}
		catch(...) 
		{
			ai().script_engine().print_stack();
			clear			();
		}
	}
}

BOOL CScriptBinder::net_SaveRelevant()
{
	if (m_object) 
	{
		try
		{
			return			(m_object->net_SaveRelevant());
		}
		catch(...) 
		{
			ai().script_engine().print_stack();
			clear			();
		}
	}
	return							(FALSE);
}
 