#include "stdafx.h"
#include "xrSheduler.h"
#include "xr_object.h"

ISheduled::ISheduled	()	
{
	shedule.t_min		= 20;
	shedule.t_max		= 1000;
	shedule.b_locked	= FALSE;
	shedule.destroy_relcase = FALSE;
}

ISheduled::~ISheduled	()
{
 	shedule.destroy_relcase = true;
}

void	ISheduled::shedule_register			()
{
	TypeShedule type = eTypeLua;
	if (this->isCustomZones())
		type = eTypeZones;
  	Engine.Sheduler.Register				(this, type);
}

void	ISheduled::shedule_unregister		()
{
	Engine.Sheduler.Unregister				(this);
}

void	ISheduled::shedule_Update			(u32 dt)
{
}

void	ISheduled::shedule_update_mt(u32 dt)
{
}

void	ISheduled::shedule_update_script(u32 dt)
{
}