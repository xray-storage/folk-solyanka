#pragma once
 
template <typename _Object>
CState<_Object>::CState(_Object *obj, void *data)
{
	reset		();

	object		= obj;
	_data		= data;
}

template <typename _Object>
CState<_Object>::~CState()
{
	free_mem();
}

template <typename _Object>
void CState<_Object>::reinit()
{
	if (current_substate != u32(-1)) get_state_current()->critical_finalize();

	for (STATE_MAP_IT it = substates.begin(); it != substates.end(); it++) 
		it->second->reinit();

	reset();
}
 
template <typename _Object>
void CState<_Object>::initialize()
{
	time_state_started	= Device.dwTimeGlobal;

	current_substate	= u32(-1); // means need reselect state
	prev_substate		= u32(-1);
}

template <typename _Object>
void CState<_Object>::execute()
{ 
	VERIFY(object->g_Alive());
	// проверить внешние условия изменения состояния
	check_force_state();

	// если состояние не выбрано, перевыбрать
	if (current_substate == u32(-1)) {
		reselect_state();
	}

	// выполнить текущее состояние
	CSState *state = get_state(current_substate);
	state->execute();

	// сохранить текущее состояние
	prev_substate = current_substate;

	// проверить на завершение текущего состояния
	if (state->check_completion()) {
		state->finalize();
		current_substate = u32(-1);
	} 
}

template <typename _Object>
void CState<_Object>::finalize()
{
	reset();
}

template <typename _Object>
void CState<_Object>::critical_finalize()
{
	if (current_substate != u32(-1)) get_state_current()->critical_finalize();
	reset();
}

template <typename _Object>
void CState<_Object>::reset()
{
	current_substate	= u32(-1);
	prev_substate		= u32(-1);
	time_state_started	= 0;
}

template <typename _Object>
void CState<_Object>::select_state(u32 new_state_id)
{
	if (current_substate == new_state_id) return;	
	CSState *state;

	// если предыдущее состояние активно, завершить его
	if (current_substate != u32(-1)) {
		state = get_state(current_substate);
		state->critical_finalize();
	}

	// установить новое состояние
	state = get_state(current_substate = new_state_id);
	
	// инициализировать новое состояние
	setup_substates();

	state->initialize();
}

template <typename _Object>
CState<_Object>* CState<_Object>::get_state(u32 state_id)
{
	STATE_MAP_IT it = substates.find(state_id);
	VERIFY(it != substates.end());
	return it->second;
}

template <typename _Object>
void CState<_Object>::add_state(u32 state_id, CSState *s)
{
	substates.insert(mk_pair(state_id, s));
}

template <typename _Object>
void CState<_Object>::free_mem()
{
	for (STATE_MAP_IT it = substates.begin(); it != substates.end(); it++) xr_delete(it->second);
}

template <typename _Object>
void CState<_Object>::fill_data_with	(void *ptr_src, u32 size)
{
	VERIFY(ptr_src);
	VERIFY(_data);

	CopyMemory(_data, ptr_src, size);
}
 
template <typename _Object>
CState<_Object> * CState<_Object>::get_state_current()
{
	if (substates.empty() || (current_substate == u32(-1))) return 0;
	
	STATE_MAP_IT it = substates.find(current_substate);
	VERIFY(it != substates.end());

	return it->second;
}
template <typename _Object>
EMonsterState CState<_Object>::get_state_type()
{
	if (substates.empty() || (current_substate == u32(-1))) return eStateUnknown;
	
	EMonsterState state = get_state_current()->get_state_type();
	return ( (state == eStateUnknown) ? EMonsterState(current_substate) : state);
}

template <typename _Object>
void CState<_Object>::remove_links_state()
{
 	for (auto& O: substates)
		O.second->remove_links_substate	(); // Переделал чтобы не плодить !
}

template <typename _Object>
bool CState<_Object>::check_control_start_conditions	(ControlCom::EControlType type)
{
	CState*  child	=	get_state_current();
	if ( child && !child->check_control_start_conditions(type) )
	{
		return false;
	}

	return true;
}
 