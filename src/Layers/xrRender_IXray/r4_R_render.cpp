#include "stdafx.h"

#include "../../xrEngine/CustomHUD.h"
#include "OverlayAPI/FSR2Wrapper.h"
#include "../../Include/xrRender/UIRender.h"
 
void CRender::render_menu()
{
	//	Globals
	RCache.set_CullMode(CULL_CCW);
	RCache.set_Stencil(FALSE);
	RCache.set_ColorWriteEnable();

	// Main Render
	{
		Target->u_setrt(Target->rt_Generic, 0, 0, 0);		// LDR RT
		rmNormal();

		g_pGamePersistent->OnRenderPPUI_main();	// PP-UI
	}

	// Distort
	{
		FLOAT ColorRGBA[4] = {127.0f / 255.0f, 127.0f / 255.0f, 0.0f, 127.0f / 255.0f};
		Target->u_setrt(Target->rt_Generic_1, 0, 0, 0);		// Now RT is a distortion mask
		rmNormal();
		RContext->ClearRenderTargetView(Target->rt_Generic_1->pRT, ColorRGBA);
		g_pGamePersistent->OnRenderPPUI_PP();	// PP-UI
	}

	// Actual Display
	Target->u_setrt((u32)RCache.get_target_width(), (u32)RCache.get_target_height(), RImplementation.Target->rt_BackbufferLUT->pRT, nullptr, nullptr, nullptr);
	rmNormal();

	RCache.set_Shader(Target->s_menu);
	RCache.set_Geometry(Target->g_menu);

	Fvector2 p0, p1;
	u32 Offset;
	auto C = color_rgba(255, 255, 255, 255);
	float	_w = RCache.get_target_width();
	float	_h = RCache.get_target_height();
	float	d_Z = EPS_S;
	float	d_W = 1.f;

	p0.set(.5f / _w, .5f / _h);
	p1.set((_w + .5f) / _w, (_h + .5f) / _h);

	FVF::TL* pv = (FVF::TL*)RCache.Vertex.Lock(4, Target->g_menu->vb_stride, Offset);

	pv->set(EPS, float(_h + EPS), d_Z, d_W, C, p0.x, p1.y);	pv++;
	pv->set(EPS, EPS, d_Z, d_W, C, p0.x, p0.y);	pv++;
	pv->set(float(_w + EPS), float(_h + EPS), d_Z, d_W, C, p1.x, p1.y);	pv++;
	pv->set(float(_w + EPS), EPS, d_Z, d_W, C, p1.x, p0.y);	pv++;

	RCache.Vertex.Unlock(4, Target->g_menu->vb_stride);
	RCache.Render(D3DPT_TRIANGLELIST, Offset, 0, 4, 0, 2);
}

Fvector3 ps_r_taa_jitter_full = {0,0,0};

void CRender::RenderUI(bool is_debug)
{
    ps_r_taa_jitter.set(0, 0, -1);
    ps_r_taa_jitter_full.set(ps_r_taa_jitter);

    RContext->ClearDepthStencilView(Target->rt_ui_depth->pZRT, D3D_CLEAR_DEPTH, 1.0f, 0L);
    Target->u_setrt(Target->rt_ui_color, NULL, Target->rt_ui_depth->pZRT);

    auto Scissor = UIRender->GetScissor();
    Scissor.mul(2, 2);

    UIRender->SetScissor(&Scissor);
    rmNormal();

    if (!is_debug)
    {
        Target->phase_ui_postprocess_copy();
    }
    else
    {
        static Fvector4 debug_icon_color = { 0.5, 0, 0, 1 };
        RContext->ClearRenderTargetView(Target->rt_ui_color->pRT, &debug_icon_color.x);
    }

    r_dsgraph_render_ui();
    r_dsgraph_render_sorted_ui();

    Scissor.div(2, 2);

    Target->u_setrt(Target->rt_BackbufferLUT, nullptr, nullptr, nullptr);
    UIRender->SetScissor(&Scissor);
    RImplementation.rmNormal();

    Target->phase_ui_postprocess();

    ++marker;
}

extern u32 g_r;
bool is_render_cubemap = false;

void CRender::RenderLightUpdate()
{
	OPTICK_EVENT("DEFER_TEST_LIGHT_VIS")

	if (Lights.package.v_point.empty() && Lights.package.v_spot.empty() && Lights.package.v_shadowed.empty())
		HWOCC.occq_refresh();
	else
	{

		//******* Occlusion testing of volume-limited light-sources
		Target->phase_occq();
		LP_normal.clear();
		LP_pending.clear();
		{
			// perform tests
			size_t	count = 0;
			light_Package& LP = Lights.package;

			// stats
			stats.l_shadowed = (u32)LP.v_shadowed.size();
			stats.l_unshadowed = (u32)(LP.v_point.size() + LP.v_spot.size());
			stats.l_total = stats.l_shadowed + stats.l_unshadowed;

			// perform tests
			count = std::max(count, LP.v_point.size());
			count = std::max(count, LP.v_spot.size());
			count = std::max(count, LP.v_shadowed.size());
			for (size_t it = 0; it < count; it++)
			{
				if (it < LP.v_point.size())
				{
					light* L = LP.v_point[it];
					if (L->flags.bOccq && !L->flags.bHudMode)
					{
						L->vis_prepare();
						if (L->vis.pending)	LP_pending.v_point.push_back(L);
						else				LP_normal.v_point.push_back(L);
					}
					else
						LP_normal.v_point.push_back(L);
				}

				if (it < LP.v_spot.size())
				{
					light* L = LP.v_spot[it];
					if (L->flags.bOccq && !L->flags.bHudMode)
					{
						L->vis_prepare();
						if (L->vis.pending)	LP_pending.v_spot.push_back(L);
						else				LP_normal.v_spot.push_back(L);
					}
					else
						LP_normal.v_spot.push_back(L);
				}

				if (it < LP.v_shadowed.size()) {
					light* L = LP.v_shadowed[it];
					if (L->flags.bOccq && !L->flags.bHudMode)
					{
						L->vis_prepare();
						if (L->vis.pending)	LP_pending.v_shadowed.push_back(L);
						else				LP_normal.v_shadowed.push_back(L);
					}
					else
						LP_normal.v_shadowed.push_back(L);
				}
			}
		}
		LP_normal.sort();
		LP_pending.sort();
	}
}

void CRender::RenderReflactionWater()
{
	if (RImplementation.o.offscreen_reflecitons && pLastSector)
	{
		OPTICK_EVENT("FORWARD_REFLECTIONS");

		is_render_cubemap = true;
		static Fmatrix cProj{}, cView{}, cTrans{};
		static Fvector cmNorm[6]{}, cmDir[6]{};

		auto& CurrentEnv = *g_pGamePersistent->Environment().CurrentEnv;
		u32 RefSize = Target->rt_Reflection->dwSize;

		Fvector4 fog_color4 = {
			CurrentEnv.fog_color.x / (1.0f + CurrentEnv.fog_color.x),
			CurrentEnv.fog_color.y / (1.0f + CurrentEnv.fog_color.y),
			CurrentEnv.fog_color.z / (1.0f + CurrentEnv.fog_color.z),
			CurrentEnv.far_plane
		};

		cProj.build_projection(PI_DIV_2 + 0.002f, 1.0f, Device.fHUDViewportNear, CurrentEnv.far_plane * ps_r4_vslr_distance);

		cmDir[2].mul(Device.vCameraTop, +1.0f);
		cmDir[3].mul(Device.vCameraTop, -1.0f);

		cmNorm[2].mul(Device.vCameraDirection, -1.0f);
		cmNorm[3].mul(Device.vCameraDirection, +1.0f);

		cmDir[0].mul(Device.vCameraRight, +1.0f);
		cmDir[1].mul(Device.vCameraRight, -1.0f);

		cmNorm[0].mul(Device.vCameraTop, +1.0f);
		cmNorm[1].mul(Device.vCameraTop, +1.0f);

		cmDir[4].mul(Device.vCameraDirection, +1.0f);
		cmDir[5].mul(Device.vCameraDirection, -1.0f);

		cmNorm[4].mul(Device.vCameraTop, +1.0f);
		cmNorm[5].mul(Device.vCameraTop, +1.0f);

		RCache.set_xform_project(cProj);

		phase = PHASE_REFLECT;

		r_pmask(true, false, true);

		ps_r_taa_jitter.set(0, 0, -1);
		ps_r_taa_jitter_full.set(ps_r_taa_jitter);

		Fvector PointPos = Device.vCameraPosition;
		RContext->CopyResource(Target->rt_Reflection_temp->pSurface, Target->rt_Reflection->pSurface);

		R_dsgraph::TaskRenderingGraph tasker;

		for (auto i = 0; i < 6; ++i)
		{

			cView.build_camera_dir(PointPos, cmDir[i], cmNorm[i]);
			cTrans.mul(cProj, cView);

			r_dsgraph_render_subspace(&tasker, pLastSector, cTrans, PointPos, FALSE, FALSE);

			RCache.set_xform_view(cView);
			tasker.mapWmark.clear();

			RContext->ClearRenderTargetView(Target->rt_Reflection->pRT[i], (FLOAT*)&fog_color4);
			RContext->ClearDepthStencilView(Target->rt_Depth->pZRT, D3D_CLEAR_DEPTH, 1.0f, 0);

			Target->u_setrt(RefSize, RefSize,
				Target->rt_Reflection->pRT[i], NULL, NULL, Target->rt_Depth->pZRT);

			RImplementation.rmNormal();

			RCache.set_Stencil(FALSE);
			RCache.set_ColorWriteEnable();

			r_dsgraph_render_graph(&tasker, 0);
		}

		RContext->GenerateMips(Target->rt_Reflection->pTexture->get_SRView());

		RCache.set_xform_project(Device.mProject);
		RCache.set_xform_view(Device.mView);

		is_render_cubemap = false;
	}

	// Device.Statistic->RenderWaterReflection.End();
}


void CRender::render_forward()
{
	OPTICK_EVENT("render_forward");

 	RImplementation.o.distortion = RImplementation.o.distortion_enabled;	// enable distorion

	//******* Main render - second order geometry (the one, that doesn't support deffering)
	//.todo: should be done inside "combine" with estimation of of luminance, tone-mapping, etc.

	Device.Statistic->Render_forward.Begin();
	{
		//	Igor: we don't want to render old lods on next frame.
		mapLOD.clear();

		{
			r_pmask(false, true);			// enable priority "1"
			phase = PHASE_NORMAL;
			render_main(false);				// Захватываем динамику !

  			r_dsgraph_render_graph(&task_render, 1);						// normal level, secondary priority
			PortalTraverser.fade_render();					// faded-portals
			
			r_dsgraph_render_sorted(&task_render, false);					// strict-sorted geoms
			r_dsgraph_render_particle();

			g_pGamePersistent->Environment().RenderLast();					// rain/thunder-bolts

			RContext->CopyResource(Target->rt_Accumulator->pSurface, Target->rt_Generic_0->pSurface);
			r_dsgraph_render_sorted_hud();
 		}

	}
	Device.Statistic->Render_forward.End();

	RImplementation.o.distortion = FALSE;				// disable distorion
}
 
extern int OffSun;
extern int OffLights;

void CRender::Render()
{
	// Чтобы был посчитаный Static Geom
	csLockThread.lock();
	csLockThread.unlock();

 	g_r = 1;
 
	bool	_menu_pp = g_pGamePersistent ? g_pGamePersistent->OnRenderPPUI_query() : false;
	if (_menu_pp) {
		render_menu();
		return;
	};

	IMainMenu* pMainMenu = g_pGamePersistent ? g_pGamePersistent->m_pMainMenu : 0;
	bool	bMenu = pMainMenu ? pMainMenu->CanSkipSceneRendering() : false;

	if (!(g_pGameLevel && g_hud) || bMenu) {
        Target->u_setrt((u32)RCache.get_target_width(), (u32)RCache.get_target_height(), RImplementation.Target->rt_BackbufferLUT->pRT, nullptr, nullptr, nullptr);
		return;
	}

	if (m_bFirstFrameAfterReset)
	{
		xrRender_apply_tf();
		m_bFirstFrameAfterReset = false;
		is_reseting_now.store(false);
		return;
	}
 
	// Water SSLR (IXRAY)
	HOM.Disable();

	RenderReflactionWater();
	 
	{
		phase = PHASE_NORMAL;
 		OPTICK_EVENT("Main RenderSky, FSR")

		if (ps_r_scale_mode > 1 || ps_r2_aa_type == 3)
		{
			int32_t jitterPhaseCount = ffxFsr2GetJitterPhaseCount((int32_t)RCache.get_width(), (int32_t)RCache.get_target_width());
			ffxFsr2GetJitterOffset(&ps_r_taa_jitter_full.x, &ps_r_taa_jitter_full.y, Device.dwFrame, jitterPhaseCount);

			ps_r_taa_jitter_full = ps_r_taa_jitter_full.mul(ps_r_taa_jitter_scale);

			ps_r_taa_jitter.x = 2.0f * ps_r_taa_jitter_full.x / RCache.get_width();
			ps_r_taa_jitter.y = -2.0f * ps_r_taa_jitter_full.y / RCache.get_height();
			ps_r_taa_jitter.z = float(Device.dwFrame % jitterPhaseCount) / float(jitterPhaseCount) + EPS;
		}
		else
		{
			ps_r_taa_jitter.set(0, 0, -1);
			ps_r_taa_jitter_full.set(ps_r_taa_jitter);
		}
 
		Target->u_setrt(Target->rt_Generic_0, Target->rt_Velocity, 0, 0);

		FLOAT ColorRGBA[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		RContext->ClearRenderTargetView(Target->rt_Generic_0->pRT, ColorRGBA);
		RContext->ClearRenderTargetView(Target->rt_Velocity->pRT, ColorRGBA);

		RCache.set_CullMode(CULL_NONE);
		RCache.set_Stencil(FALSE);

		g_pGamePersistent->Environment().RenderSky();
		RImplementation.o.distortion = FALSE;
		RCache.set_xform_world(Fidentity);

		ViewBase.CreateFromMatrix(Device.mFullTransform, FRUSTUM_P_LRTB + FRUSTUM_P_FAR);
		View = 0;
	}

	HOM.Enable();
 	HOM.Render(ViewBase);

	//******* Z-prefill calc - DEFERRER RENDERER
  	Target->phase_scene_prepare();
 	 
	{
		OPTICK_EVENT("Main Render Phase 0 Precalculation")

		//******* Main calc - DEFERRER RENDERER
		// Main calc
		Device.Statistic->RenderCALC.Begin();
		r_pmask(true, false, true);	// enable priority "0",+ capture wmarks
		phase = PHASE_NORMAL;

		render_main(true);
		r_pmask(true, false);	// disable priority "1"
		Device.Statistic->RenderCALC.End();
 
		Target->u_setrt((u32)RCache.get_width(), (u32)RCache.get_height(), nullptr, nullptr, nullptr, RDepth);
	}
	
	Fcolor sun_color = ((light*)Lights.sun_adapted._get())->color;
	bool bSUN = !o.sunstatic && u_diffuse2s(sun_color) > EPS;
   	rmNormal();

	//******* Main render :: PART-0	-- first
	{
		OPTICK_EVENT("MAIN RENDER PART - 0")

 		// level, DO NOT SPLIT
		Target->phase_scene_begin();
		r_dsgraph_render_hud();
		r_dsgraph_render_scope();

		Target->phase_scene_begin();
		r_dsgraph_render_graph(&task_render, 0, false);
		r_dsgraph_render_lods(true, true);
		{
			OPTICK_EVENT("MAIN RENDER DETAILS")
			if (Details)
				Details->Render();
		}
		Target->phase_scene_end(); 	  
 	}

	if (!OffLights)
		RenderLightUpdate();

   //******* Main render :: PART-1 (second)
 	{
		OPTICK_EVENT("Zbuffer copy")
		RCache.set_ZB(NULL);

		ID3D11Resource* res{};
		RDepth->GetResource(&res);

		RContext->CopyResource(Target->rt_Position->pSurface, res);
		_RELEASE(res);
	}

	// Wall marks
	if(Wallmarks)	
	{
		OPTICK_EVENT("Rendering Wallmarks")
		Target->phase_wallmarks					();
		g_r										= 0;
		Wallmarks->Render						();				// wallmarks has priority as normal geometry
	}

	// Update incremental shadowmap-visibility solver
	if (!OffLights)
	{
		OPTICK_EVENT("Lights Frame")

		u32 it=0;
		for (it=0; it<Lights_LastFrame.size(); it++)	
		{
			if (0==Lights_LastFrame[it])
				continue;
 			try
			{
				Lights_LastFrame[it]->svis.flushoccq();
			} 
			catch (...)
			{
				Msg	("! Failed to flush-OCCq on light [%d] %X",it,*(u32*)(&Lights_LastFrame[it]));
			}
		}
		Lights_LastFrame.clear	();
	}

	//	TODO: DX10: Implement DX10 rain.
	if (ps_r2_ls_flags.test(R3FLAG_DYN_WET_SURF))
	{
		OPTICK_EVENT("Rendering rain")
 		render_rain();
 	}

	rmNormal();

	// Directional light - fucking sun
	if (bSUN && !OffSun)
	{
		OPTICK_EVENT("Rendering Sun")

		RImplementation.stats.l_visible		++;
		Device.Statistic->RenderSun.Begin();
		render_sun_cascades();
		Device.Statistic->RenderSun.End();
		Target->increment_light_marker();
  	}

	phase = PHASE_NORMAL;

 	{
		OPTICK_EVENT("Rendering Emmisive")
 
		Target->phase_accumulator			();
		
		// Render emissive geometry, stencil - write 0x0 at pixel pos
		RCache.set_xform_project			(Device.mProject); 
		RCache.set_xform_view				(Device.mView);
		
		// Stencil - write 0x1 at pixel pos - 
		RCache.set_Stencil(TRUE, D3DCMP_ALWAYS, 0x01, 0xff, 0xff, D3DSTENCILOP_KEEP, D3DSTENCILOP_REPLACE, D3DSTENCILOP_KEEP);
 		RCache.set_CullMode					(CULL_CCW);
		RCache.set_ColorWriteEnable			();
		RImplementation.r_dsgraph_render_emissive(&task_render);
	}

	if(g_hud && g_hud->RenderActiveItemUIQuery()) 
	{
		OPTICK_EVENT("Rendering HUD UI")
		Target->phase_accumulator();
		r_dsgraph_render_hud_ui();
	}

	// Lighting, non dependant on OCCQ
	if (!OffLights)
	{
  		Device.Statistic->RenderLights.Begin();
		OPTICK_EVENT("Render Lighting")
  		Target->phase_accumulator				();
 		{
			OPTICK_EVENT("LP_Normal");
			render_lights(LP_normal);
		}

		{
			// OCC TEST
			OPTICK_EVENT("LP_pending");
			render_lights(LP_pending);
		}
  		Device.Statistic->RenderLights.End();
	}

	phase = PHASE_NORMAL;

	// Postprocess
	{
		OPTICK_EVENT("phase combine process");

		Device.Statistic->Render_postprocess.Begin();
		Target->phase_combine					();
		Device.Statistic->Render_postprocess.End();
	}
 
 	VERIFY	(0==mapDistort.size() + mapHUDDistort.size());
}
 
