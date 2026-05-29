#include "stdafx.h"

#include "../../xrEngine/Render.h"
#include "../../xrEngine/IRenderable.h"
#include "../../xrEngine/IGame_Persistent.h"
#include "../../xrEngine/Environment.h"
#include "../../xrEngine/CustomHUD.h"
#include "../../xrEngine/xr_object.h"

#include "FBasicVisual.h"
#include "SkeletonCustom.h"
#include "HudInitializer.h"


using namespace		R_dsgraph;

extern float		r_ssaDISCARD;
extern float		r_ssaDONTSORT;
extern float		r_ssaHZBvsTEX;
extern float		r_ssaGLOD_start,	r_ssaGLOD_end;


// ALPHA
ICF float calcLOD	(float ssa/*fDistSq*/, float R)
{
	return			_sqrt(clampr((ssa - r_ssaGLOD_end)/(r_ssaGLOD_start-r_ssaGLOD_end),0.f,1.f));
}

// ALPHA
void __fastcall sorted_L1		(mapSorted_Node *N)
{
//	OPTICK_EVENT("sorted L1");
 	VERIFY (N);

	dxRender_Visual *V				= N->val.pVisual;
	VERIFY (V && V->shader._get());
	RCache.set_Element(N->val.se);
	RCache.set_xform_world(N->val.Matrix);
	RImplementation.apply_object(N->val.pObject);
	RImplementation.apply_lmaterial	();
	V->Render(calcLOD(N->key, V->vis.sphere.R));
}

// NORMAL
void __fastcall RenderVisual(_NormalItem& N)
{
//	OPTICK_EVENT("Render Normal");

	// *** DIRECT ***
 	float LOD = calcLOD(N.ssa, N.pVisual->vis.sphere.R);
	RCache.LOD.set_LOD(LOD);
	N.pVisual->Render(LOD);
}

// Matrix
void __fastcall RenderDynamic(_MatrixItem& N)
{
//	OPTICK_EVENT("Render Dynamic");

	// *** DIRECT ***
	RCache.set_xform_world(N.Matrix);
	RImplementation.apply_object(N.pObject);
	RImplementation.apply_lmaterial();

	float LOD = calcLOD(N.ssa, N.pVisual->vis.sphere.R);
	RCache.LOD.set_LOD(LOD);
	N.pVisual->Render(LOD);
}

void R_dsgraph_structure::r_dsgraph_render_graph(R_dsgraph::TaskRenderingGraph* task, u32	_priority, bool _clear)
{
	Device.Statistic->RenderDUMP.Begin();

	// **************************************************** NORMAL
	RCache.set_xform_world(Fidentity);

	// **************************************************** NORMAL
	{
 		OPTICK_EVENT("r_dsgraph_render_graph::Static"); 
 		FixedMapRendering(task->static_graph, &RenderVisual, _priority, _clear);
 	}

	// **************************************************** MATRIX
	{
		OPTICK_EVENT("r_dsgraph_render_graph::Dynamic");
		FixedMapRendering(RenderingTask.dynamic_graph, &RenderDynamic, _priority, _clear);
	}

	Device.Statistic->RenderDUMP.End();
}

//////////////////////////////////////////////////////////////////////////
// HUD render
void R_dsgraph_structure::r_dsgraph_render_ui()
{
    for (auto& o : mapUI)
        sorted_L1(&o);
    mapUI.clear();
}

void R_dsgraph_structure::r_dsgraph_render_sorted_ui()
{
    for (auto& o: mapUIEmissive)
        sorted_L1(&o);
    mapUIEmissive.clear();

    for (auto& o: mapUISorted)
        sorted_L1(&o);
    mapUISorted.clear();
}

void R_dsgraph_structure::r_dsgraph_render_hud	()
{
	OPTICK_EVENT("r_dsgraph_render_hud");
	hud_transform_helper initalizer;

	rmNear();
	// Rendering
 	for (auto& O : mapHUD)
 		sorted_L1(&O);
 
	mapHUD.clear				();

	rmNormal();
}

void R_dsgraph_structure::r_dsgraph_render_hud_ui()
{
	OPTICK_EVENT("r_dsgraph_render_hud_ui");

 	VERIFY(g_hud && g_hud->RenderActiveItemUIQuery());

	hud_transform_helper initalizer;
	
	rmNear();
	g_hud->RenderActiveItemUI	();
	rmNormal();
}

//////////////////////////////////////////////////////////////////////////
// strict-sorted render
void	R_dsgraph_structure::r_dsgraph_render_sorted	(R_dsgraph::TaskRenderingGraph* task, bool render_hud)
{
	OPTICK_EVENT("r_dsgraph_render_sorted");

	// Rendering
	// Sorted (back to front)
  	for (auto& O : task->mapSorted)
		sorted_L1(&O);
	task->mapSorted.clear();

	for (auto& O : mapDynamicSorted)
		sorted_L1(&O);
 	mapDynamicSorted.clear			();

	if (render_hud) 
		r_dsgraph_render_sorted_hud();
}

void R_dsgraph_structure::r_dsgraph_render_sorted_hud()
{
	OPTICK_EVENT("r_dsgraph_render_sorted_hud");

	hud_transform_helper initalizer;

	rmNear();
	for (auto& O : mapHUDSorted)
		sorted_L1(&O);
	mapHUDSorted.clear();
	rmNormal();
}

//////////////////////////////////////////////////////////////////////////
// strict-sorted render
void	R_dsgraph_structure::r_dsgraph_render_emissive	(R_dsgraph::TaskRenderingGraph* task)
{
	OPTICK_EVENT("r_dsgraph_render_emissive");

#if	RENDER!=R_R1
	// Rendering
	// Sorted (back to front)
	 
	for (auto& O : task->mapEmissive)
		sorted_L1(&O);
	task->mapEmissive.clear();

	for (auto& O : mapDynamicEmissive)
		sorted_L1(&O);
	mapDynamicEmissive.clear		();

	//	HACK: Calculate this only once
	hud_transform_helper initalizer;

	rmNear();
	for (auto& O : mapHUDEmissive)
		sorted_L1(&O);	 
	mapHUDEmissive.clear();
	rmNormal();
#endif
}

// strict-sorted render
void	R_dsgraph_structure::r_dsgraph_render_scope	()
{
	OPTICK_EVENT("r_dsgraph_render_scope");

#if	RENDER==R_R4
	{
		RCache.set_ZB(NULL);
 		ID3D11Resource* res{};
		RDepth->GetResource(&res);
		RContext->CopyResource(RImplementation.Target->rt_Position->pSurface, res);
		_RELEASE(res);
	}
 	RImplementation.Target->u_setrt(NULL, NULL, RDepth);

	hud_transform_helper initalizer;
	rmNear();
	for (auto& O : mapHUDScopeMask)
		sorted_L1(&O);
	mapHUDScopeMask.clear();
	rmNormal();

#endif
}

//////////////////////////////////////////////////////////////////////////
// strict-sorted render
void	R_dsgraph_structure::r_dsgraph_render_wmarks	(R_dsgraph::TaskRenderingGraph* task)
{
	OPTICK_EVENT("r_dsgraph_render_wmarks");

 #if	RENDER!=R_R1
	// Sorted (back to front)
	 
	for (auto& O : task->mapWmark)
		sorted_L1(&O);
	task->mapWmark.clear();

	for (auto& O : mapDynamicWmark)
		sorted_L1(&O);
	mapDynamicWmark.clear		();
#endif
}

//////////////////////////////////////////////////////////////////////////
// strict-sorted render
void	R_dsgraph_structure::r_dsgraph_render_distort	(R_dsgraph::TaskRenderingGraph* task)
{
	OPTICK_EVENT("r_dsgraph_render_distort");

	// Sorted (back to front)
 	for (auto& O : task->mapDistort)
		sorted_L1(&O);
	task->mapDistort.clear();

	// Sorted (back to front)
	for (auto& O : mapDynamicDistort)
		sorted_L1(&O);
	mapDynamicDistort.clear		();

	//	HACK: Calculate this only once
	hud_transform_helper initalizer;

	rmNear();
	for (auto& O : mapHUDDistort)
		sorted_L1(&O);
	mapHUDDistort.clear();
	rmNormal();
}


void R_dsgraph_structure::r_dsgraph_render_particle  ()
{
	Device.Statistic->Particles_render_Time.Begin();

	OPTICK_EVENT("r_dsgraph_render_particles");
 	RCache.set_xform_world(Fidentity);
 	
	// **************************************************** MATRIX
 	u32 rendered = 0;
	FixedMapRenderingParticle(RenderingTask.particle_graph, &RenderDynamic, rendered);
	Device.Statistic->Particles_rendering = rendered;

	Device.Statistic->Particles_render_Time.End();
}

//////////////////////////////////////////////////////////////////////////
// sub-space rendering - shortcut to render with frustum extracted from matrix
void	R_dsgraph_structure::r_dsgraph_render_subspace	(TaskRenderingGraph* task, IRender_Sector* _sector, Fmatrix& mCombined, Fvector& _cop, BOOL _dynamic, BOOL _precise_portals, CObject* O)
{
	if(!_sector) return;

	CFrustum	temp;
	temp.CreateFromMatrix			(mCombined,	FRUSTUM_P_ALL &(~FRUSTUM_P_NEAR));
	r_dsgraph_render_subspace		(task, _sector,&temp,mCombined,_cop,_dynamic,_precise_portals, O);
}

// sub-space rendering - main procedure
void	R_dsgraph_structure::r_dsgraph_render_subspace	(TaskRenderingGraph* task , IRender_Sector* _sector, CFrustum* _frustum, Fmatrix& mCombined, Fvector& _cop, BOOL _dynamic, BOOL _precise_portals, CObject* O)
{
 	RImplementation.marker			++;			// !!! critical here

	OPTICK_EVENT("r_dsgraph_render_subspace");
 
	Device.Statistic->RenderSubspace.Begin();
	// Save and build new frustum, disable HOM
	CFrustum	ViewSave			= ViewBase;
	ViewBase						= *_frustum;
	View							= &ViewBase;

	if (_precise_portals && RImplementation.rmPortals)
	{
 		// Check if camera is too near to some portal - if so force DualRender
		Fvector box_radius;		box_radius.set(EPS_L * 20, EPS_L * 20, EPS_L * 20);
		RImplementation.Sectors_xrc.box_options(CDB::OPT_FULL_TEST);
		RImplementation.Sectors_xrc.box_query(RImplementation.rmPortals, _cop, box_radius);
		for (int K = 0; K < RImplementation.Sectors_xrc.r_count(); K++)
		{
			CPortal* pPortal = (CPortal*)RImplementation.Portals[RImplementation.rmPortals->get_tris()[RImplementation.Sectors_xrc.r_begin()[K].id].dummy];
			pPortal->bDualRender = TRUE;
		}
	}

	bool capture_static = true;
	if (capture_static)
	{
   		// Traverse sector/portal structure
		PortalTraverser.traverse(_sector, ViewBase, _cop, mCombined, 0);

		OPTICK_EVENT("Capturing Static");
		{
			// Determine visibility for static geometry hierrarhy
 			for (auto& K : PortalTraverser.hash_map_sectors)
			{
				CSector* Sector = K.key;
  				dxRender_Visual* root = Sector->root();
 				for (auto& F : K.val)
				{
 					add_Geometry_tasked(task, root, &F);
				}
			}
		}
	}
	 
	if (_dynamic)
	{
		OPTICK_EVENT("Capturing Dynamic");
 		set_Object						(0);

		// Получаем список обьектов 
		g_SpatialSpace->q_frustum
		(
			lstRenderablesMain,
			ISpatial_DB::O_ORDERED,
			STYPE_RENDERABLE + STYPE_RENDERABLESHADOW,
			ViewBase
		);

		// Determine visibility for dynamic part of scene
		for (u32 o_it=0; o_it< lstRenderablesMain.size(); o_it++)
		{
			ISpatialShared	spatial		= lstRenderablesMain[o_it];
			CSector* sector			= (CSector*)spatial->spatial.sector;

			if (0 == sector)													continue;	// disassociated from S/P structure

			auto& Frustums = PortalTraverser.get_frustums(sector);
  			for (u32 v_it=0; v_it < Frustums.size(); v_it++)
			{
				set_Frustum			(&Frustums[v_it]);
				if (!View->testSphere_dirty(spatial->spatial.sphere.P,spatial->spatial.sphere.R))
					continue;

				// renderable
				IRenderable*	renderable		= spatial->dcast_Renderable	();
				if (0==renderable)				continue;					// unknown, but renderable object (r1_glow???)

				if(O && O->dcast_Renderable()==renderable)
					continue;

				renderable->renderable_Render	();
			}
		}
	}

	// Restore
	ViewBase						= ViewSave;
	View							= 0;

	Device.Statistic->RenderSubspace.End();
}

 