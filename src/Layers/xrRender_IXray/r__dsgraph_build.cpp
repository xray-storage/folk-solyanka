#include "stdafx.h"

#include "FHierrarhyVisual.h"
#include "SkeletonCustom.h"
#include "../../xrEngine/Fmesh.h"
#include "../../xrEngine/IRenderable.h"

#include "FLOD.h"
#include "ParticleGroup.h"
#include "FTreeVisual.h"
#include "../../xrEngine/HudPositionType.h"


R_dsgraph::RenderBuildingParrams RenderingTask;
 
extern int AddStaticsTree;
extern int AddStatic;

using	namespace R_dsgraph;

////////////////////////////////////////////////////////////////////////////////////////////////////
// Scene graph actual insertion and sorting ////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
float		r_ssaDISCARD;
float		r_ssaDONTSORT;
float		r_ssaLOD_A,			r_ssaLOD_B;
float		r_ssaGLOD_start,	r_ssaGLOD_end;
float		r_ssaHZBvsTEX;

ICF	float	CalcSSA				(float& distSQ, Fvector& C, dxRender_Visual* V)
{
	float R	= V->vis.sphere.R + 0;
	distSQ	= Device.vCameraPosition.distance_to_sqr(C)+EPS;
	return	R/distSQ;
}

ICF	float	CalcSSA				(float& distSQ, Fvector& C, float R)
{
	distSQ	= Device.vCameraPosition.distance_to_sqr(C)+EPS;
	return	R/distSQ;
}
 
ICF    float    CalcHudSSA(float& distSQ, Fvector& C, dxRender_Visual* V)
{
	float R = V->vis.sphere.R + 0;
	distSQ = Fvector().set(0.f, 0.f, 0.f).distance_to_sqr(C) + EPS;
	return    R / distSQ;
}

void R_dsgraph_structure::r_dsgraph_insert_dynamic	(dxRender_Visual *pVisual, Fvector& Center)
{
	CRender&	RI			=	RImplementation;

	if (pVisual->vis.marker	==	RI.marker)			return	;
	pVisual->vis.marker		=	RI.marker			;

	float distSQ			;
	float SSA = 0;

#ifdef USE_POSITION_ZERO
	if (!RI.val_bHUD)
		SSA = CalcSSA(distSQ, Center, pVisual);
	else
	{
		SSA = CalcHudSSA(distSQ, Center, pVisual);
	}
#else 
	SSA = CalcSSA(distSQ, Center, pVisual);
#endif 

   	if (SSA <= r_ssaDISCARD)		 return;

	// Distortive geometry should be marked and R2 special-cases it
	// a) Allow to optimize RT order
	// b) Should be rendered to special distort buffer in another pass
	VERIFY						(pVisual->shader._get());
	ShaderElement*		sh_d	= &*pVisual->shader->E[4];

	if (RImplementation.o.distortion && sh_d && sh_d->flags.bDistort && pmask[sh_d->flags.iPriority/2])
	{
		mapSorted_T& test		= RI.val_bHUD ? mapHUDDistort : mapDynamicDistort;
 		mapSorted_Node* N		= test.insert(distSQ);

		N->val.ssa				= SSA;
		N->val.pObject			= RI.val_pObject;
		N->val.pVisual			= pVisual;
		N->val.Matrix			= *RI.val_pTransform;
		N->val.se				= sh_d; 
	}

	if (sh_d && sh_d->flags.bScopeMask && pmask[0])
		mapHUDScopeMask.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh_d });
  
 	// Select shader
	ShaderElement* sh = RImplementation.rimp_select_sh_dynamic(pVisual, distSQ);

	if (0==sh)								return;
	if (!pmask[sh->flags.iPriority / 2] && !RI.val_bUI) return;
 
	// Если партиклы 
	if (pVisual->dcast_ParticleCustom() && phase == CRender::PHASE_NORMAL)
	{
		auto Priority = sh->flags.iPriority / 2;
		_MatrixItem		item = { SSA, RI.val_pObject, pVisual, *RI.val_pTransform };
	
		for (u32 iPass = 0; iPass < sh->passes.size(); ++iPass)
		{
			// the most common node
			if (sh->passes[iPass] == nullptr)	continue;
	
			SPass& pass = *sh->passes[iPass];
			auto& map = RenderingTask.particle_graph[iPass]; 
			auto& Nvs = map[&*pass.vs];
			auto& Ngs = Nvs[pass.gs->gs];
			auto& Nps = Ngs[pass.ps->ps];
			Nps.hs = pass.hs->sh;
			Nps.ds = pass.ds->sh;
			auto& Ncs = Nps.mapCS[pass.constants._get()];
			auto& Nstate = Ncs[pass.state->state];
			auto& Ntex = Nstate[pass.T._get()];
			Ntex.push_back(item);
		}
	
		return;
	}

    //// Create common node
 	// HUD rendering
	if (RI.val_bHUD)
	{
		if (sh->flags.bStrictB2F)
		{
			mapHUDSorted.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh });
		}
		else
		{
			mapHUD.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh });
			if (sh->flags.bEmissive)
            {
				mapHUDEmissive.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh_d });
            }
        }
        return;
    }

    // UI rendering
    if (RI.val_bUI)
    {
        if (sh->flags.bStrictB2F)
        {
            mapUISorted.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh });
        }
        else
        {
            mapUI.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh });
            if (sh->flags.bEmissive)
            {
                mapUIEmissive.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh_d });
            }
        }
        return;
    }

	// Shadows registering
	if (RI.val_bInvisible)					return;

	// strict-sorting selection
	if (sh->flags.bStrictB2F)
	{
		mapDynamicSorted.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh });
		return;
	}
	 
	// Emissive geometry should be marked and R2 special-cases it
	// a) Allow to skeep already lit pixels
	// b) Allow to make them 100% lit and really bright
	// c) Should not cast shadows
	// d) Should be rendered to accumulation buffer in the second pass
	if (sh->flags.bEmissive)
		mapDynamicEmissive.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh_d });

	if (sh->flags.bWmark && pmask[2])
	{
		mapDynamicWmark.insert(distSQ, { SSA, RI.val_pObject, pVisual, *RI.val_pTransform, sh });
		return;
	}

	// 
	auto Priority = sh->flags.iPriority / 2;
	_MatrixItem		item = { SSA,RI.val_pObject,pVisual,*RI.val_pTransform };

	for ( u32 iPass = 0; iPass<sh->passes.size(); ++iPass)
	{
		// the most common node
		if (sh->passes[iPass] == nullptr)			continue;
		SPass& pass = *sh->passes[iPass];

		auto& map = RenderingTask.dynamic_graph[Priority][iPass];
		auto& Nvs = map[&*pass.vs];
		auto& Ngs = Nvs[pass.gs->gs];
		auto& Nps = Ngs[pass.ps->ps];
		Nps.hs = pass.hs->sh;
		Nps.ds = pass.ds->sh;
		auto& Ncs = Nps.mapCS[pass.constants._get()];
		auto& Nstate = Ncs[pass.state->state];
		auto& Ntex = Nstate[pass.T._get()];
		Ntex.push_back(item);
	}
}

bool IsValuableToRender(dxRender_Visual* pVisual, bool isStatic, bool sm, Fmatrix& transform_matrix, bool ignore = false);

void R_dsgraph_structure::r_dsgraph_insert_static	(R_dsgraph::TaskRenderingGraph* task, dxRender_Visual* pVisual)
{
	CRender&	RI				=	RImplementation;

	// if (!IsValuableToRender(pVisual, true, phase == 1, *val_pTransform))
	// 	return;

	if (pVisual->vis.marker		==	RI.marker)	return	;
	pVisual->vis.marker			=	RI.marker			;

	float distSQ;
	float SSA					=	CalcSSA		(distSQ,pVisual->vis.sphere.P,pVisual);
	if (SSA<=r_ssaDISCARD)		return;
  
	// Distortive geometry should be marked and R2 special-cases it
	// a) Allow to optimize RT order
	// b) Should be rendered to special distort buffer in another pass
	VERIFY						(pVisual->shader._get());
	ShaderElement*		sh_d	= &*pVisual->shader->E[4];
	if (RImplementation.o.distortion && sh_d && sh_d->flags.bDistort && pmask[sh_d->flags.iPriority/2])
		task->mapDistort.insert(distSQ, { SSA, nullptr, pVisual, Fidentity, sh_d });

	// Select shader
	ShaderElement*		sh		= RImplementation.rimp_select_sh_static(pVisual,distSQ);
	if (0==sh)								return;
	if (!task->mask_data[sh->flags.iPriority/2])		return;

	// strict-sorting selection
	if (sh->flags.bStrictB2F)
	{
		task->mapSorted.insert(distSQ, { SSA, nullptr, pVisual, Fidentity, sh });
		return;
	}

 	// Emissive geometry should be marked and R2 special-cases it
	// a) Allow to skeep already lit pixels
	// b) Allow to make them 100% lit and really bright
	// c) Should not cast shadows
	// d) Should be rendered to accumulation buffer in the second pass
	if (sh->flags.bEmissive)
		task->mapEmissive.insert(distSQ, { SSA, nullptr, pVisual, Fidentity, sh_d });

	if (sh->flags.bWmark && pmask[2])
	{
		task->mapWmark.insert(distSQ, {SSA, nullptr, pVisual, Fidentity, sh});
		return;
	}
 
	if	(val_feedback && counter_S==val_feedback_breakp)	val_feedback->rfeedback_static(pVisual);
	counter_S					++;

	 
	auto Priority = sh->flags.iPriority / 2;
	for ( u32 iPass = 0; iPass<sh->passes.size(); ++iPass)
	{
		SPass& pass = *sh->passes[iPass];
		_NormalItem					item = { SSA,pVisual };
 
 		auto& map = task->static_graph[Priority][iPass];
		auto& Nvs = map[&*pass.vs];
		auto& Ngs = Nvs[pass.gs->gs];
		auto& Nps = Ngs[pass.ps->ps];
		Nps.hs = pass.hs->sh;
		Nps.ds = pass.ds->sh;
		auto& Ncs = Nps.mapCS[pass.constants._get()];
		auto& Nstate = Ncs[pass.state->state];
		auto& Ntex = Nstate[pass.T._get()];
		Ntex.push_back(item);
 	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
void CRender::add_leafs_Dynamic	(dxRender_Visual *pVisual)
{
	//PROF_EVENT("add_leafs_Dynamic")
	if (0==pVisual)				return;

	// Visual is 100% visible - simply add it
	xr_vector<dxRender_Visual*>::iterator I,E;	// it may be useful for 'hierrarhy' visual

	switch (pVisual->Type) 
	{
		case MT_PARTICLE_GROUP:
			{
				// Add all children, doesn't perform any tests
				PS::CParticleGroup* pG	= (PS::CParticleGroup*)pVisual;
				
				std::lock_guard guard(pG->onframe_lock);
				for (PS::CParticleGroup::SItemVecIt i_it=pG->items.begin(); i_it!=pG->items.end(); i_it++)	
				{
					PS::CParticleGroup::SItem&			I_		= *i_it;
					if (I_._effect)		
						add_leafs_Dynamic		(I_._effect);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_related.begin();	pit!=I_._children_related.end(); pit++)
						add_leafs_Dynamic(*pit);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_free.begin();		pit!=I_._children_free.end();	pit++)
						add_leafs_Dynamic(*pit);
				}
			}
			return;
		case MT_HIERRARHY:
			{
				// Add all children, doesn't perform any tests
				FHierrarhyVisual* pV = (FHierrarhyVisual*)pVisual;
				I = pV->children.begin	();
				E = pV->children.end	();
				for (; I!=E; I++)	add_leafs_Dynamic	(*I);
			}
			return;
		case MT_SKELETON_ANIM:
		case MT_SKELETON_RIGID:
			{
				// Add all children, doesn't perform any tests
				CKinematics * pV			= (CKinematics*)pVisual;
				BOOL	_use_lod			= FALSE	;
				if (pV->m_lod)				
				{
					Fvector							Tpos;	float		D;
					val_pTransform->transform_tiny	(Tpos, pV->vis.sphere.P);
					float		ssa		=	CalcSSA	(D,Tpos,pV->vis.sphere.R/2.f);	// assume dynamics never consume full sphere
					if (ssa<r_ssaLOD_A)	
						_use_lod	= TRUE;
				}

				if (_use_lod)				
				{
					add_leafs_Dynamic			(pV->m_lod)		;
				} 
				else 
				{
					pV->CalculateBones(TRUE);
					pV->CalculateWallmarks();		//. bug?

					I = pV->children.begin		();
					E = pV->children.end		();
					for (; I!=E; I++)	
						add_leafs_Dynamic	(*I);
				}
			}
			return;
		default:
			{
				// General type of visual
				// Calculate distance to it's center
				Fvector							Tpos;
				val_pTransform->transform_tiny	(Tpos, pVisual->vis.sphere.P);
				r_dsgraph_insert_dynamic		(pVisual,Tpos);
			}
			return;
	}
}

void CRender::add_leafs_Static(R_dsgraph::TaskRenderingGraph* task, dxRender_Visual *pVisual)
{

#if RENDER!=R_R1
	if(RImplementation.phase==CRender::PHASE_NORMAL)
#endif
	if (!HOM.visible(pVisual->vis))		return;

	// Visual is 100% visible - simply add it
	xr_vector<dxRender_Visual*>::iterator I,E;	// it may be usefull for 'hierrarhy' visuals

	switch (pVisual->Type) {
	case MT_PARTICLE_GROUP:
		{
		if (!AddStatic) break;

			// Add all children, doesn't perform any tests
			PS::CParticleGroup* pG = (PS::CParticleGroup*)pVisual;
			for (PS::CParticleGroup::SItemVecIt i_it=pG->items.begin(); i_it!=pG->items.end(); i_it++){
				PS::CParticleGroup::SItem&			I_		= *i_it;
				if (I_._effect)		add_leafs_Dynamic		(I_._effect);
				for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_related.begin();	pit!=I_._children_related.end(); pit++)	add_leafs_Dynamic(*pit);
				for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_free.begin();		pit!=I_._children_free.end();	pit++)	add_leafs_Dynamic(*pit);
			}
		}
		return;
	case MT_HIERRARHY:
		{
		if (!AddStatic) break;
			// Add all children, doesn't perform any tests
			FHierrarhyVisual* pV	= (FHierrarhyVisual*)pVisual;
			I = pV->children.begin	();
			E = pV->children.end	();
			for (; I!=E; I++)		add_leafs_Static (task, *I);
		}
		return;
	case MT_SKELETON_ANIM:
	case MT_SKELETON_RIGID:
		{
		if (!AddStatic) break;
			// Add all children, doesn't perform any tests
			CKinematics * pV		= (CKinematics*)pVisual;
			pV->CalculateBones		(TRUE);
			I = pV->children.begin	();
			E = pV->children.end	();
			for (; I!=E; I++)		add_leafs_Static	(task, *I);
		}
		return;
	case MT_LOD:
		{
		if (!AddStatic) break;
			if (!AddStaticsTree)				break;
			
			FLOD		* pV	=		(FLOD*) pVisual;
			float		D;
			float		ssa		=		CalcSSA(D,pV->vis.sphere.P,pV);
			ssa					*=		pV->lod_factor;
			if (ssa<r_ssaLOD_A)
			{
				if (ssa<r_ssaDISCARD)	return;
				mapLOD_Node*	N	=	mapLOD.insert(D);
				N->val.ssa			=	ssa;
				N->val.pVisual		=	pVisual;
			}

			if (ssa>r_ssaLOD_B || phase==PHASE_SMAP)
			{
				// Add all children, doesn't perform any tests
				I = pV->children.begin	();
				E = pV->children.end	();
				for (; I!=E; I++)	add_leafs_Static (task, *I);
			}
		}
		return;
	case MT_TREE_PM:
	case MT_TREE_ST:
		{
		if (!AddStatic) break;
			if (!AddStaticsTree)				break;
			// General type of visual
			r_dsgraph_insert_static		(task,  pVisual);
		}
		return;
	default:
		{
		if (!AddStatic) break;
			// General type of visual
			r_dsgraph_insert_static		(task, pVisual);
		}
		return;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////
BOOL CRender::add_Dynamic(dxRender_Visual *pVisual, u32 planes)
{
	// Check frustum visibility and calculate distance to visual's center
	Fvector		Tpos;	// transformed position
	EFC_Visible	VIS;

	val_pTransform->transform_tiny	(Tpos, pVisual->vis.sphere.P);
	VIS = View->testSphere			(Tpos, pVisual->vis.sphere.R,planes);
	if (fcvNone==VIS) return FALSE	;

	// If we get here visual is visible or partially visible
	xr_vector<dxRender_Visual*>::iterator I,E;	// it may be usefull for 'hierrarhy' visuals

	switch (pVisual->Type) {
	case MT_PARTICLE_GROUP:
		{
			// Add all children, doesn't perform any tests
			PS::CParticleGroup* pG = (PS::CParticleGroup*)pVisual;
			for (PS::CParticleGroup::SItemVecIt i_it=pG->items.begin(); i_it!=pG->items.end(); i_it++)
			{
				PS::CParticleGroup::SItem&			I_		= *i_it;
				if (fcvPartial==VIS) 
				{
					if (I_._effect)		add_Dynamic				(I_._effect,planes);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_related.begin();	pit!=I_._children_related.end(); pit++)	add_Dynamic(*pit,planes);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_free.begin();		pit!=I_._children_free.end();	pit++)	add_Dynamic(*pit,planes);
				} else 
				{
					if (I_._effect)		add_leafs_Dynamic		(I_._effect);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_related.begin();	pit!=I_._children_related.end(); pit++)	add_leafs_Dynamic(*pit);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_free.begin();		pit!=I_._children_free.end();	pit++)	add_leafs_Dynamic(*pit);
				}
			}
		}
		break;
	case MT_HIERRARHY:
		{
			// Add all children
			FHierrarhyVisual* pV = (FHierrarhyVisual*)pVisual;
			I = pV->children.begin	();
			E = pV->children.end	();
			if (fcvPartial==VIS) 
			{
				for (; I!=E; I++)	add_Dynamic			(*I,planes);
			} else {
				for (; I!=E; I++)	add_leafs_Dynamic	(*I);
			}
		}
		break;
	case MT_SKELETON_ANIM:
	case MT_SKELETON_RIGID:
		{
			// Add all children, doesn't perform any tests
			CKinematics * pV			= (CKinematics*)pVisual;
			BOOL	_use_lod			= FALSE	;
			if (pV->m_lod)				
			{
				Fvector							Tpos_;	float		D;
				val_pTransform->transform_tiny	(Tpos_, pV->vis.sphere.P);
				float		ssa		=	CalcSSA	(D,Tpos_,pV->vis.sphere.R/2.f);	// assume dynamics never consume full sphere
				if (ssa<r_ssaLOD_A)
					_use_lod	= TRUE		;
			}
			
			if (_use_lod)
			{
				add_leafs_Dynamic			(pV->m_lod)		;
			} 
			else 
			{
				pV->CalculateBones			(TRUE);
				pV->CalculateWallmarks		();		//. bug?
				I = pV->children.begin		();
				E = pV->children.end		();
				for (; I!=E; I++)	
					add_leafs_Dynamic	(*I);
			}
 
		}
		break;
	default:
		{
			// General type of visual
			r_dsgraph_insert_dynamic(pVisual, Tpos);
		}
		break;
	}
	return TRUE;
}

void CRender::add_Static(R_dsgraph::TaskRenderingGraph* task, dxRender_Visual *pVisual, CFrustum* View, u32 planes)
{
 	if (!IsValuableToRender(pVisual, true, task->PhaseID == 1, *val_pTransform))		return;

	// Check frustum visibility and calculate distance to visual's center
	EFC_Visible	VIS;
	vis_data&	vis			= pVisual->vis;
	VIS = View->testSAABB	(vis.sphere.P,vis.sphere.R,vis.box.data(),planes);
	if (fcvNone==VIS)				return;

 	if(task->PhaseID == CRender::PHASE_NORMAL)
 	if (!HOM.visible(vis))			return;

	// If we get here visual is visible or partially visible
	xr_vector<dxRender_Visual*>::iterator I,E;	// it may be usefull for 'hierrarhy' visuals

	switch (pVisual->Type) 
	{
	case MT_PARTICLE_GROUP:
		{
		if (!AddStatic) break;
			// Add all children, doesn't perform any tests
			PS::CParticleGroup* pG = (PS::CParticleGroup*)pVisual;
			for (PS::CParticleGroup::SItemVecIt i_it=pG->items.begin(); i_it!=pG->items.end(); i_it++){
				PS::CParticleGroup::SItem&			I_		= *i_it;
				if (fcvPartial==VIS) {
					if (I_._effect)		add_Dynamic				(I_._effect,planes);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_related.begin();	pit!=I_._children_related.end(); pit++)	add_Dynamic(*pit,planes);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_free.begin();		pit!=I_._children_free.end();	pit++)	add_Dynamic(*pit,planes);
				} else {
					if (I_._effect)		add_leafs_Dynamic		(I_._effect);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_related.begin();	pit!=I_._children_related.end(); pit++)	add_leafs_Dynamic(*pit);
					for (xr_vector<dxRender_Visual*>::iterator pit = I_._children_free.begin();		pit!=I_._children_free.end();	pit++)	add_leafs_Dynamic(*pit);
				}
			}
		}
		break;
	case MT_HIERRARHY:
		{
		if (!AddStatic) break;
			// Add all children
			FHierrarhyVisual* pV = (FHierrarhyVisual*)pVisual;
			I = pV->children.begin	();
			E = pV->children.end		();
			if (fcvPartial==VIS) {
				for (; I!=E; I++)	add_Static			(task, *I, View, planes);
			} else {
				for (; I!=E; I++)	add_leafs_Static	(task, *I);
			}
		}
		break;
	case MT_SKELETON_ANIM:
	case MT_SKELETON_RIGID:
		{
		if (!AddStatic) break;
			// Add all children, doesn't perform any tests
			CKinematics * pV		= (CKinematics*)pVisual;
			pV->CalculateBones		(TRUE);
	
			I = pV->children.begin	();
			E = pV->children.end	();
			if (fcvPartial==VIS)
			{
				for (; I!=E; I++)	
					add_Static			(task, *I, View, planes);
			} 
			else 
			{
				for (; I!=E; I++)	
					add_leafs_Static	(task, *I);
			}
		}
		break;

	
		case MT_LOD:
		{
			if (!AddStatic) break;
			if (!AddStaticsTree)				break;

			FLOD* pV = (FLOD*)pVisual;

			float		D;
			float		ssa = CalcSSA(D, pV->vis.sphere.P, pV);
			ssa *= pV->lod_factor;
			if (ssa < r_ssaLOD_A)
			{
				if (ssa < r_ssaDISCARD)	return;
				mapLOD_Node* N = mapLOD.insert(D);
				N->val.ssa = ssa;
				N->val.pVisual = pVisual;
			}

			if (ssa > r_ssaLOD_B || phase == PHASE_SMAP)
			{
				// Add all children, perform tests
				I = pV->children.begin();
				E = pV->children.end();
				for (; I != E; I++)
					add_leafs_Static(task, *I);
			}
		}
		break;
		case MT_TREE_ST:
		case MT_TREE_PM:
		{
			if (!AddStatic) break;
			if (!AddStaticsTree)				break;

			// General type of visual
			r_dsgraph_insert_static(task, pVisual);
		}
 		 
	default:
		{
		if (!AddStatic) break;
			// General type of visual
			r_dsgraph_insert_static		(task, pVisual);
		}
		break;
	}
}
