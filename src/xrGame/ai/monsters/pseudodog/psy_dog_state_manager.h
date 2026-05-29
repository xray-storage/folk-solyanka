#pragma once
#include "pseudodog_state_manager.h"

class CStateManagerPsyDog : public CStateManagerPseudodog {
	typedef CStateManagerPseudodog inherited;
public:
					CStateManagerPsyDog	(CAI_PseudoDog *monster); 
	virtual void	execute				();
	virtual void	remove_links_manager() { inherited::remove_links_state(); };

};
