#ifndef ParticlesObjectH
#define ParticlesObjectH

#include "../xrEngine/PS_instance.h"

class CParticlesObject		:	public CPS_Instance
{
	typedef CPS_Instance	inherited;

	u32					dwLastTime;
 	void				UpdateSpatial		();

protected:
	bool				m_bPlaying;
	bool				m_bLooped;			//флаг, что система зациклена
 	bool				m_bHud;

public:
						CParticlesObject	(LPCSTR p_name, BOOL bAutoRemove, bool destroy_on_game_load);
	virtual				~CParticlesObject();

	shared_str			particle_name;
	bool				m_bAutoStop;
	bool				m_bFastUpdate;
	u32					m_uLastFrame = 0;



	virtual bool		shedule_Needed		()	{return true;};
	virtual float		shedule_Scale		()	;
	virtual void		shedule_Update		(u32 dt);
	virtual shared_str	shedule_clsid()		{ return "particle_system"; };
	virtual bool		isParticles() { return true; }; 	// Shaduler Type
	 
	virtual void		renderable_Render	();
 

	Fvector&			Position			();
	void				SetXFORM			(const Fmatrix& m);
	IC	Fmatrix&		XFORM				()	{return renderable.xform;}
	void				UpdateParent		(const Fmatrix& m, const Fvector& vel);

	void				play_at_pos			(const Fvector& pos, BOOL xform=FALSE);
	virtual void		Play				(bool bHudMode, bool isFireMode =false);
	void				Stop				(BOOL bDefferedStop=TRUE);
 	
	bool				IsLooped			() {return m_bLooped;}
	bool				IsAutoRemove		();
	bool				IsPlaying			();
	void				SetAutoRemove		(bool auto_remove);
	void				SetLiveUpdate(bool value);
	bool				GetLiveUpdate();

	const shared_str			Name		();

	IC void				DestroyShared()
	{
		m_bDead = TRUE;
		m_iLifeTime = 0;
	};

};

namespace Particles::Details
{
	static CParticlesObject*  Create(LPCSTR p_name, BOOL bAutoRemove=TRUE, bool remove_on_game_load=true)
	{
		return xr_new<CParticlesObject>(p_name, bAutoRemove, remove_on_game_load);
	}

	static void Destroy(CParticlesObject*&p)
	{
		if (p)
		{
			p->PSI_destroy();
			p = nullptr;
		}
	}
}

#endif /*ParticlesObjectH*/
