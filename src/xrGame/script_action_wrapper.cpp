////////////////////////////////////////////////////////////////////////////
//	Module 		: script_action_wrapper.h
//	Created 	: 19.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Script action wrapper
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "script_action_wrapper.h"
#include "script_game_object.h"
#include "ai_space.h"
#include "script_engine.h"

void CScriptActionWrapper::setup				(CScriptGameObject *object, CPropertyStorage *storage)
{
	try
	{
		call_member_safe<void>("setup", object, storage);
	}
	catch (...)
	{
		Msg("[CScriptActionWrapper] [Error] cannot setup object[%s][%d]/ storage_size [%d]", object->Name(), object->ID(), storage->m_storage.size());
		ai().script_engine().print_stack();
	}

}

void CScriptActionWrapper::setup_static			(CScriptActionBase *action, CScriptGameObject *object, CPropertyStorage *storage)
{
	action->CScriptActionBase::setup		(object,storage);
}

void CScriptActionWrapper::initialize			()
{
	try 
	{
		call_member_safe<void>("initialize");
	}
	catch (...)
	{
		Msg("[CScriptActionWrapper] [Error] cannot initialize object[%s][%d]/ storage_size [%d]", m_object->Name(), m_object->ID(), m_storage->m_storage.size());
		ai().script_engine().print_stack();
	}
	
}

void CScriptActionWrapper::initialize_static	(CScriptActionBase *action)
{
	action->CScriptActionBase::initialize	();
}

void CScriptActionWrapper::execute				()
{
	try {
		call_member_safe<void>("execute");
	}
	catch (...)
	{
		Msg("[CScriptActionWrapper] [Error] cannot execute object[%s][%d]/ storage_size [%d]", m_object->Name(), m_object->ID(), m_storage->m_storage.size());
		ai().script_engine().print_stack();
	}
}

void CScriptActionWrapper::execute_static		(CScriptActionBase *action)
{
	action->CScriptActionBase::execute		();
}

void CScriptActionWrapper::finalize				()
{
	try {
		call_member_safe<void>			("finalize");
	}
	catch (...)
	{
		Msg("[CScriptActionWrapper] [Error] cannot finalize object[%s][%d]/ storage_size [%d]", m_object->Name(), m_object->ID(), m_storage->m_storage.size());
		ai().script_engine().print_stack();
	}
}

void CScriptActionWrapper::finalize_static		(CScriptActionBase *action)
{
	action->CScriptActionBase::finalize		();
}
 