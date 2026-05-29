#pragma once
 
template < typename _Object>
void CMonsterStateManager<_Object>::reinit()
{
	inherited::reinit();
}

namespace detail
{ // helper function implemented in file alife_simulator.cpp
	bool object_exists_in_alife_registry (u32 id);
} // namespace detail

template < typename _Object>
void CMonsterStateManager<_Object>::update()
{
	// Lain: added
	if ( !detail::object_exists_in_alife_registry (object->ID()) )
	{
		return;
	}

	if ( !object->g_Alive() )
	{
		return;		
	}	

	execute();
}

template < typename _Object>
void CMonsterStateManager<_Object>::force_script_state(EMonsterState state)
{
	// установить текущее состояние
	select_state(state);
}

template < typename _Object>
void CMonsterStateManager<_Object>::execute_script_state()
{
	// выполнить текущее состояние
	get_state_current()->execute();
}

template < typename _Object>
bool CMonsterStateManager<_Object>::can_eat()
{
	if (!object->CorpseMan.get_corpse()) return false;

	return check_state(eStateEat);
}

template < typename _Object>
bool CMonsterStateManager<_Object>::check_state(u32 state_id)
{
	if (prev_substate == state_id) {
		if (!get_state_current()->check_completion())		return true;
	} else {
		if (get_state(state_id)->check_start_conditions())	return true;
	}

	return false;
}

template < typename _Object>
void CMonsterStateManager<_Object>::critical_finalize()
{
	inherited::critical_finalize();
}

template < typename _Object>
EMonsterState CMonsterStateManager<_Object>::get_state_type()
{
	return inherited::get_state_type();
}

 
 