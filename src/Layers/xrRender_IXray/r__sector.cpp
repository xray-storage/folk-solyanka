// Portal.cpp: implementation of the CPortal class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "r__sector.h"
#include "../../xrEngine/xrLevel.h"
#include "../../xrEngine/xr_object.h"
#include "FBasicVisual.h"
#include "../../xrEngine/IGame_Persistent.h"
#include "dxRenderDeviceRender.h"

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////
CPortal::CPortal		()
{
#ifdef DEBUG
	Device.seqRender.Add(this,REG_PRIORITY_LOW-1000);
#endif
}

CPortal::~CPortal		()
{
#ifdef DEBUG
	Device.seqRender.Remove(this);
#endif
}

#ifdef DEBUG_DRAW
#include "dxDebugRender.h"

void CPortal::OnRender	()
{

}
#endif
//
void	CPortal::Setup	(Fvector* V, int vcnt, CSector* face, CSector* back, u32 pID)
{
	// calc sphere
	Fbox				BB;
	BB.invalidate		();
	for (int v=0; v<vcnt; v++)
		BB.modify		(V[v]);
	BB.getsphere		(S.P,S.R);

	// 
	poly.assign			(V,vcnt);
	pFace				= face; 
	pBack				= back;
	PortalID			= pID;

	Fvector				N,T;
	N.set				(0,0,0);

	FPU::m64r();
	u32	_cnt			= 0;
	for (int i=2; i<vcnt; i++) {
		T.mknormal_non_normalized		(poly[0],poly[i-1],poly[i]);
		float		m	= T.magnitude	();
		if (m>EPS_S)	{
			N.add		(T.div(m))	;
			_cnt		++			;
		}
	}
	R_ASSERT2	(_cnt, "Invalid portal detected");
	N.div		(float(_cnt));
	P.build		(poly[0],N);
	FPU::m24r	();

	/*
	if (_abs(1-P.n.magnitude())<EPS)
	Debug.fatal		(DEBUG_INFO,"Degenerated portal found at {%3.2f,%3.2f,%3.2f}.",VPUSH(poly[0]));
	*/
}

//
CSector::~CSector()
{
}

//
extern float r_ssaDISCARD			;
extern float r_ssaLOD_A, r_ssaLOD_B ;
 
void CSector::traverse			(CPortalTraverser* PortalManager, CFrustum &F, _scissor& R_scissor)
{
	// Register traversal process
	auto& map = PortalManager->hash_map_sectors[this];
	map.push_back(F);

	Fvector& cam_pos = Device.vCameraPosition_saved;
	float test_sphere_r = Device.fViewportNear + EPS_L;

	// Search visible portals and go through them
	sPoly	S,D;
	for	(u32 I=0; I<m_portals.size(); I++)
	{
		CPortal* PORTAL = m_portals[I];
 		if (PortalManager->portals_processed[PORTAL->PortalID]) continue; // O(1) а не O(N)
 
		// Early-out sphere
		if (!F.testSphere_dirty(PORTAL->S.P, PORTAL->S.R))	 continue;
		 
		CSector* pSector = nullptr;

		// Select sector (allow intersecting portals to be finely classified)
  		if (PORTAL->bDualRender)
			pSector = PORTAL->getSector						(this);
 		else
 			pSector = PORTAL->getSectorBack					(PortalTraverser.i_vBase);
 
		if (pSector == this || pSector == nullptr || pSector == PortalTraverser.i_start)
			continue; 

		if (PortalManager->i_options & CPortalTraverser::VQ_FADE | CPortalTraverser::VQ_SSA)
		{
			PortalManager->fade_portal(PORTAL, 1.f);
		}
		else
		{
			// SSA	(if required)
			if (PortalManager->i_options & CPortalTraverser::VQ_SSA)
			{
				Fvector				dir2portal;
				dir2portal.sub		(PORTAL->S.P, PortalManager->i_vBase);
				float R				=	PORTAL->S.R	;
				float distSQ		=	dir2portal.square_magnitude();
				float ssa			=	R*R/distSQ;
				dir2portal.div		(_sqrt(distSQ));
				ssa					*=	_abs(PORTAL->P.n.dotproduct(dir2portal));
				if (ssa<r_ssaDISCARD)	continue;

				if (PortalManager->i_options&CPortalTraverser::VQ_FADE)
				{
					if (ssa<r_ssaLOD_A)	PortalManager->fade_portal			(PORTAL,ssa);
					if (ssa<r_ssaLOD_B)	continue							;
				}
			}
		}

		// Clip by frustum
		svector<Fvector,8>&	POLY = PORTAL->getPoly();
		S.assign			(&*POLY.begin(),POLY.size()); D.clear();
		sPoly* P			= F.ClipPoly(S,D);
		if (0==P)			continue; 

 		// Cull by HOM (slower algo)
		if  ((PortalManager->i_options&CPortalTraverser::VQ_HOM) && (!RImplementation.HOM.visible(*P))	)	 continue;

		// Create _new_ frustum and recurse
		CFrustum				Clip;
		Clip.CreateFromPortal	(P, PORTAL->P.n, PortalManager->i_vBase, PortalManager->i_mXFORM);
		if (pSector)
		{
			PORTAL->bDualRender  = false;
  			
			PortalManager->portals_processed[PORTAL->PortalID] = true;  // O(1) а не O(N)  (И безопасен!)
			pSector->traverse(PortalManager, Clip, R_scissor);
		}
	}
}

void CSector::load		(IReader& fs)
{
	// Assign portal polygons
	u32 size			= fs.find_chunk(fsP_Portals); R_ASSERT(0==(size&1));
	u32 count			= size/2;
	m_portals.reserve	(count);
	while (count) {
		u16 ID		= fs.r_u16();
		CPortal* P	= (CPortal*)RImplementation.getPortal	(ID);
		m_portals.push_back(P);
		count--;
	}

	if	(g_dedicated_server)	m_root	= 0;
	else {
		// Assign visual
		size	= fs.find_chunk(fsP_Root);	R_ASSERT(size==4);
		m_root	= (dxRender_Visual*)RImplementation.getVisual	(fs.r_u32());
	}
}
