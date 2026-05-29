////////////////////////////////////////////////////////////////////////////
//	Module 		: script_action_planner_wrapper.cpp
//	Created 	: 19.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Script action planner wrapper
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "script_action_planner_wrapper.h"
#include "script_game_object.h"
#include "ai_debug.h"

void CScriptActionPlannerWrapper::setup			(CScriptGameObject *object)
{
	try
	{
		call_member_safe<void>("setup", object);
	}
	catch (...)
	{
		Msg("[CScriptActionPlannerWrapper] [Error] SETUP [%s], Action [%d]", this->object().Name(), this->m_current_action_id);
		ai().script_engine().print_stack();
	}
}

void CScriptActionPlannerWrapper::setup_static	(CScriptActionPlanner *planner, CScriptGameObject *object)
{
	planner->CScriptActionPlanner::setup	(object);
}

void CScriptActionPlannerWrapper::update		()
{
	try 
	{
		call_member_safe<void>("update");
	}
	catch(...)
	{
		Msg("[CScriptActionPlannerWrapper] [Error] NAME [%s], Action [%d]", object().Name(), m_current_action_id);
		ai().script_engine().print_stack();
	}
	
}

void CScriptActionPlannerWrapper::update_static	(CScriptActionPlanner *planner)
{
	planner->CScriptActionPlanner::update	();
}
