#pragma once
#include "../monster_state_manager.h"

class CController;

class CStateManagerController : public CMonsterStateManager<CController> {

	typedef CMonsterStateManager<CController> inherited;

public:
						CStateManagerController			(CController *obj);
	virtual				~CStateManagerController		();

	virtual void		reinit							();
	virtual	void		execute							(); 
	virtual bool		check_control_start_conditions	(ControlCom::EControlType type);
	virtual void		remove_links_manager() { inherited::remove_links_state(); };

};
