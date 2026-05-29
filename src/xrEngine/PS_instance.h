#ifndef _CPS_Instance_H_
#define _CPS_Instance_H_

#include "../xrcdb/ispatial.h"
#include "isheduled.h"
#include "irenderable.h"

class ENGINE_API CPS_Instance	: public IRenderable
{
	friend class			IGame_Persistent;

	template <bool _is_pm, typename T>
	friend struct xr_special_free;

private:
	bool					m_destroy_on_game_load;

protected:
	u32						dwTimeOfLastExecute = 0;
	u32						dwTimeOfNextExecute = 0;

	int						m_iLifeTime			;
	BOOL					m_bAutoRemove		;
	BOOL					m_bDead				;
	BOOL					m_lastIsRenderabled ; 

protected:
	virtual					~CPS_Instance		();
	virtual void			PSI_internal_delete	();

public:
							CPS_Instance		(bool destroy_on_game_load);

	IC		const bool		&destroy_on_game_load() const				{	return m_destroy_on_game_load;	}
	virtual void			PSI_destroy			();
	IC BOOL					PSI_alive			()						{	return m_iLifeTime>0;				}
	IC BOOL					PSI_IsAutomatic		()						{	return m_bAutoRemove;				}
	IC void					PSI_SetLifeTime		(float life_time)		{	m_iLifeTime=iFloor(life_time*1000);	}

	virtual void			Play				(bool bHudMode, bool bFirePoint)	= 0;

	virtual	shared_str		shedule_Name		() const		{ return shared_str("particle_instance"); };

	virtual void			shedule_Update		(u32 dt);
	virtual float			shedule_Scale()		{ return 1; };
	virtual	IRenderable*	dcast_Renderable	()				{ return this;	}

};

#endif
