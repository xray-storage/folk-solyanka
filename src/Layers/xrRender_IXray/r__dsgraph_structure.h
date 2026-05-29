#pragma once

#include "../../xrEngine/Render.h"
#include "../../xrCDB/ISpatial.h"
#include "r__dsgraph_types.h"
#include "r__sector.h"

//////////////////////////////////////////////////////////////////////////
// feedback	for receiving visuals										//
//////////////////////////////////////////////////////////////////////////
class	R_feedback
{
public:
	virtual		void	rfeedback_static	(dxRender_Visual*	V)		= 0;
};

typedef R_dsgraph::mapSorted_T				RMapSorted;
typedef R_dsgraph::mapHUD_T					RMapHud;
typedef R_dsgraph::mapLOD_T					RMapLod;

//////////////////////////////////////////////////////////////////////////
// common part of interface implementation for all D3D renderers		//
//////////////////////////////////////////////////////////////////////////
class	R_dsgraph_structure										: public IRender_interface, public pureFrame
{
protected :
	enum
	{
		PHASE_NORMAL = 0,	// E[0]
		PHASE_SMAP = 1,	// E[1]
		PHASE_REFLECT = 2,
	};

public:
	IRenderable*												val_pObject;
	Fmatrix*													val_pTransform;
	BOOL														val_bHUD;
    BOOL														val_bUI;
	BOOL														val_bInvisible;
	BOOL														val_bRecordMP;		// record nearest for multi-pass

	R_feedback*													val_feedback;		// feedback for geometry being rendered
	u32															val_feedback_breakp;// breakpoint

	u32															phase;
	u32															marker;
	bool														pmask[3];
public:
 	// Custom HUD
	RMapHud														mapHUD;
	RMapLod														mapLOD;

	RMapHud														mapHUDSorted;
	RMapHud														mapHUDScopeMask;

    RMapHud														mapUI;
    RMapHud														mapUISorted;
    RMapSorted													mapUIEmissive;

	RMapSorted													mapHUDEmissive;
	RMapSorted													mapHUDDistort;

	RMapSorted													mapDynamicSorted;
	RMapSorted													mapDynamicDistort;
	RMapSorted													mapDynamicWmark;
	RMapSorted													mapDynamicEmissive;


	xr_vector<R_dsgraph::_LodItem,render_alloc<R_dsgraph::_LodItem> >	lstLODs		;
	xr_vector<int,render_alloc<int> >									lstLODgroups;
	
 	xr_vector<ISpatialShared>				lstRenderablesMain;
	xr_vector<ISpatialShared>				lstSpatial	;
	xr_vector<dxRender_Visual*,render_alloc<dxRender_Visual*> >			lstVisuals	;

	xr_vector<dxRender_Visual*,render_alloc<dxRender_Visual*> >			lstRecorded	;

	u32															counter_S	;
	u32															counter_D	;
	BOOL														b_loaded	;
public:
	virtual		void					set_Transform			(Fmatrix*	M	)				{ VERIFY(M);	val_pTransform = M;	}
    
	virtual		void					set_UI					(BOOL 		V	)				{ val_bUI		= V;				}
	virtual		void					set_HUD					(BOOL 		V	)			override	{ val_bHUD		= V;				}
	virtual		BOOL					get_HUD					()							override	{ return		val_bHUD;			}

	virtual		void					set_Invisible			(BOOL 		V	)				{ val_bInvisible= V;				}
				void					set_Feedback			(R_feedback*V, u32	id)			{ val_feedback_breakp = id; val_feedback = V;		}
				void					get_Counters			(u32&	s,	u32& d)				{ s=counter_S; d=counter_D;			}
				void					clear_Counters			()								{ counter_S=counter_D=0; 			}


	virtual void						add_Geometry_tasked(R_dsgraph::TaskRenderingGraph* task, IRenderVisual* V, CFrustum* View) = 0;
public:
	R_dsgraph_structure	()
	{
		val_pObject			= NULL	;
		val_pTransform		= NULL	;
		val_bHUD			= FALSE	;
		val_bUI				= FALSE	;
		val_bInvisible		= FALSE	;
		val_bRecordMP		= FALSE	;
		val_feedback		= 0;
		val_feedback_breakp	= 0;
		marker				= 0;
		r_pmask				(true,true);
		b_loaded			= FALSE	;
	};

	void		r_dsgraph_destroy()
	{
		lstLODs.clear			();
		lstLODgroups.clear		();
 		lstSpatial.clear		();
		lstVisuals.clear		();
 
		lstRenderablesMain.clear();
		lstRecorded.clear		();

		for (auto i =0; i < 2; i++)
		for (auto pass=0; pass<SHADER_PASSES_MAX; ++pass)
		{
    		FixedMapClearing(RenderingTask.dynamic_graph[i][pass]); 
  		}
 
		mapHUD.destroy();
		mapLOD.destroy();
		mapHUDSorted.destroy();
		mapHUDDistort.destroy();
		mapHUDEmissive.destroy();

        mapUI.destroy();
        mapUISorted.destroy();
        mapUIEmissive.destroy();

		mapDynamicDistort.destroy();
		mapDynamicEmissive.destroy();
		mapDynamicSorted.destroy();
		mapDynamicWmark.destroy();
 	}

	void		r_pmask											(bool deffered = false, bool forward = false, bool wallmarks = false) { pmask[0] = deffered; pmask[1] = forward; pmask[2] = wallmarks; }

	void		r_dsgraph_insert_dynamic						(dxRender_Visual	*pVisual, Fvector& Center);
	void		r_dsgraph_insert_static							(R_dsgraph::TaskRenderingGraph* task, dxRender_Visual	*pVisual);

 
	void		r_dsgraph_render_graph							(R_dsgraph::TaskRenderingGraph* task, u32	_priority,	bool _clear=true);
	void		r_dsgraph_render_ui								();
	void		r_dsgraph_render_sorted_ui						();
	void		r_dsgraph_render_hud							();
	void		r_dsgraph_render_hud_ui							();
	void		r_dsgraph_render_lods							(bool	_setup_zb,	bool _clear);
	
	void		r_dsgraph_render_sorted							(R_dsgraph::TaskRenderingGraph* task, bool hud_render = true);
	void		r_dsgraph_render_sorted_hud						();
	void		r_dsgraph_render_scope();

	void		r_dsgraph_render_emissive						(R_dsgraph::TaskRenderingGraph* task);

	void		r_dsgraph_render_wmarks							(R_dsgraph::TaskRenderingGraph* task);
	void		r_dsgraph_render_distort						(R_dsgraph::TaskRenderingGraph* task);

	// particles
	void		r_dsgraph_render_particle						();
 
	void		r_dsgraph_render_subspace						(R_dsgraph::TaskRenderingGraph* task, IRender_Sector* _sector, CFrustum* _frustum, Fmatrix& mCombined, Fvector& _cop, BOOL _dynamic, BOOL _precise_portals=FALSE, CObject*O=nullptr );
	void		r_dsgraph_render_subspace						(R_dsgraph::TaskRenderingGraph* task, IRender_Sector* _sector, Fmatrix& mCombined, Fvector& _cop, BOOL _dynamic, BOOL _precise_portals=FALSE, CObject*O=nullptr );
 

public:
	virtual		u32						memory_usage			()
	{
		return	(0);
	}
};
