////////////////////////////////////////////////////////////////////////////
//	Module 		: script_property_evaluator_wrapper.cpp
//	Created 	: 19.03.2004
//  Modified 	: 26.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Script property evaluator wrapper
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "script_property_evaluator_wrapper.h"
#include "script_game_object.h"
#include "ai_space.h"
#include "script_engine.h"

void CScriptPropertyEvaluatorWrapper::setup			(CScriptGameObject *object, CPropertyStorage *storage)
{  
	try 
	{
		call_member_safe<void>("setup", object, storage);
	}
	catch (...)
	{
		Msg("SCRIPT RUNTIME WARNING : SETUP ( object [%s] evaluator [%s] alive [%s]) crashed!",
			m_object->Name(),
			m_evaluator_name,
			m_object->Alive() ? "true" : "false"
		);

		ai().script_engine().print_stack();
	}
}

void CScriptPropertyEvaluatorWrapper::setup_static	(CScriptPropertyEvaluator *evaluator, CScriptGameObject *object, CPropertyStorage *storage)
{
	evaluator->CScriptPropertyEvaluator::setup(object,storage);
}

bool CScriptPropertyEvaluatorWrapper::evaluate		()
{
	try
	{
		OPTICK_EVENT("[lua] evaluate");
		OPTICK_TAG("evaluator_name", m_evaluator_name);
		return	(call_member_safe<bool>("evaluate"));
	}
	catch (...)
	{
 	}

	return		(false);
}

bool CScriptPropertyEvaluatorWrapper::evaluate_static	(CScriptPropertyEvaluator *evaluator)
{
	return		(evaluator->CScriptPropertyEvaluator::evaluate());
}
