#pragma once
#include "PHItemList.h"

class CPhysicsShell;
class XRPHYSICS_API CPHUpdateObject 
{
 	bool				b_activated																	;

public:
					CPHUpdateObject	()																;
	virtual			~CPHUpdateObject()																{Deactivate();}
	void			Activate		()																;
	void			Deactivate		()																;
IC	bool			IsActive		()																{return b_activated;}
	virtual void	PhDataUpdate	(float step)													=0;
	virtual void	PhTune			(float step)													=0;
	virtual void	NetRelcase		()																{};
};

typedef xr_list<CPHUpdateObject*>				PH_UPDATE_OBJECT_STORAGE;
typedef xr_list<CPHUpdateObject*>::iterator		PH_UPDATE_OBJECT_I;