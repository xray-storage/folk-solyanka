// Portal.h: interface for the CPortal class.
//
//////////////////////////////////////////////////////////////////////
#pragma once

class	CPortal;
class	CSector;

struct	_scissor					: public Fbox2
{
	float	depth;
};

// Connector
class	CPortal						: public IRender_Portal
{
private:
	svector<Fvector,8>				poly;
	CSector							*pFace,*pBack;

public: 
	bool							bDualRender  = false;
	u32								PortalID	 = 0;

	Fplane							P;
	Fsphere							S;


	void							Setup								(Fvector* V, int vcnt, CSector* face, CSector* back, u32 PortalID);

	svector<Fvector,8>&				getPoly()							{ return poly;		}
	CSector*						Back()								{ return pBack;		}
	CSector*						Front()								{ return pFace;		}
	CSector*						getSector		(CSector* pFrom)	{ return pFrom==pFace?pBack:pFace; }
	CSector*						getSectorFacing	(const Fvector& V)	{ if (P.classify(V)>0) return pFace; else return pBack; }
	CSector*						getSectorBack	(const Fvector& V)	{ if (P.classify(V)>0) return pBack; else return pFace;	}
	float							distance		(const Fvector &V)	{ return _abs(P.classify(V)); }

									CPortal			();
	virtual							~CPortal		();

#ifdef DEBUG_DRAW
	virtual void					OnRender		();
#endif
};

class dxRender_Visual;
class CPortalTraverser;

// Main 'Sector' class
class	 CSector					: public IRender_Sector
{
protected:
	dxRender_Visual*		m_root;			// whole geometry of that sector
	xr_vector<CPortal*>		m_portals;
public:
	// Main interface
	dxRender_Visual*		root			()				{ return m_root; }
	void					traverse		(CPortalTraverser* traverser, CFrustum& F,	_scissor& R);
	void					load			(IReader& fs);

	CSector					()				{ m_root = NULL;	}
	virtual					~CSector		( );
};

class	CPortalTraverser
{
public:
	enum
	{
		VQ_HOM		= (1<<0),
		VQ_SSA		= (1<<1),
		VQ_FADE		= (1<<3)				// requires SSA to work
	};

public:
 	u32										i_marker;		// input
	u32										i_options;		// input:	culling options
	Fvector									i_vBase;		// input:	"view" point
	Fmatrix									i_mXFORM;		// input:	4x4 xform
	Fmatrix									i_mXFORM_01;	// 
	CSector*								i_start;		// input:	starting point
	
 	xr_vector<std::pair<CPortal*, float> >	f_portals;		// 

	// Поточный буфер !
	xr_vector<bool> portals_processed;
	FixedMAP<CSector*, xr_vector<CFrustum> >  hash_map_sectors;
 	xr_vector<CFrustum> get_frustums(CSector* sector) { return hash_map_sectors[sector]; };

	ref_shader								f_shader;
	ref_geom								f_geom;
public:
									CPortalTraverser	();
	void							initialize			();
	void							destroy				();
	void							traverse			(IRender_Sector* start, CFrustum& F, Fvector& vBase, Fmatrix& mXFORM, u32 options);


	void							fade_portal			(CPortal* _p, float ssa);
	void							fade_render			();
#ifdef DEBUG
	void							dbg_draw		();
#endif
};

extern thread_local CPortalTraverser PortalTraverser	;
 