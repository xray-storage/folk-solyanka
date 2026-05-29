#include "stdafx.h"
#include "igame_level.h"
#include "feel_touch.h"
#include "xr_object.h"
using namespace Feel;

Touch::Touch() : pure_relcase_new(&Touch::feel_touch_relcase)
{
}

Touch::~Touch()
{
}

BOOL Touch::feel_touch_contact	(CObject* O)
{ 
	return TRUE; 
}

void Touch::feel_touch_deny		(CObject* O, DWORD T)
{
	DenyTouch						D;
	D.O								= O;
	D.Expire						= Device.dwTimeGlobal + T;
	feel_touch_disable.push_back	(D);
}

void Touch::feel_touch_update	(Fvector& C, float R)
{
	// Check if denied objects expire in time
	DWORD	dwT			= Device.dwTimeGlobal;
	for (u32 dit=0; dit<feel_touch_disable.size(); dit++)
	{
		if (feel_touch_disable[dit].Expire<dwT){
			feel_touch_disable.erase	(feel_touch_disable.begin()+dit);
			dit--;
		}
	}

	// Find nearest objects
	q_nearest.clear();
	q_nearest.reserve						(feel_touch.size());
  	g_pGameLevel->ObjectSpace.GetNearest	(q_nearest, C, R, NULL);

	// Process results (NEW)
	for (auto& O : q_nearest)
	{
		if (O == nullptr) continue;

 		if (O->getDestroy())		continue;							// Don't touch candidates for destroy
		if (!feel_touch_contact(O))	continue;							// Actual contact

		if (std::find(feel_touch.begin(),feel_touch.end(),O) == feel_touch.end())
		{
			// check for deny
			BOOL bDeny = FALSE;
			for (int dit=0; dit<feel_touch_disable.size(); dit++)
			if (O == feel_touch_disable[dit].O)
			{
				bDeny=TRUE; break;
			}

			// _new _
			if (!bDeny)
			{
				feel_touch.push_back	(O);
				feel_touch_new			(O);
			}
		}
	}

	// Process results (DELETE)
	for (int d = 0; d < int(feel_touch.size()); d++)
	{
		CObject* O	= feel_touch[d];
		if (O->getDestroy() || !feel_touch_contact(O) ||
		 	(std::find(q_nearest.begin(), q_nearest.end(), O) == q_nearest.end()) )	// Don't touch candidates for destroy
		{
			// _delete_
			feel_touch.erase		(feel_touch.begin()+d);
			feel_touch_delete		(O);
			d--;
		}
	}

	//. Engine.Sheduler.Slice	();	
}

void Touch::feel_touch_relcase	( )
{
	feel_touch.erase ( 
		std::remove_if(feel_touch.begin(), feel_touch.end(), [this](CObject* O)
		{
			if (O->destroy_relcase)
				feel_touch_delete(O);

			return O->destroy_relcase;
		}),
		feel_touch.end() ) ;

	feel_touch_disable.erase(
		std::remove_if(feel_touch_disable.begin(), feel_touch_disable.end(), [](DenyTouch& Info)
		{
			if (!Info.O) return true;

			return Info.O->destroy_relcase;
		}),
	feel_touch_disable.end());
}
