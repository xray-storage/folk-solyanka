#include "stdafx.h"
#include "../../xrEngine/IGame_Persistent.h"
#include "../../xrEngine/Environment.h"

#include "dxEnvironmentRender.h"

void CRenderTarget::DoAsyncScreenshot()
{
	//	Igor: screenshot will not have postprocess applied.
	//	TODO: fox that later
	if (RImplementation.m_bMakeAsyncSS)
	{
		HRESULT hr;
		ID3DTexture2D* pBuffer = nullptr;
		hr = RSwapchain->GetBuffer(0, IID_PPV_ARGS(&pBuffer));
		RContext->CopyResource( t_ss_async, pBuffer );
		

		RImplementation.m_bMakeAsyncSS = false;
	}
}

float hclip(float v, float dim) {
	return 2.f * v / dim - 1.f;
}

struct v_aa {
	Fvector4 p;
	Fvector2 uv0;
	Fvector2 uv1;
	Fvector2 uv2;
	Fvector2 uv3;
	Fvector2 uv4;
	Fvector4 uv5;
	Fvector4 uv6;
};

void CRenderTarget::phase_combine( )
{
	
	//	TODO: DX10: Remove half poxel offset
	bool _menu_pp = g_pGamePersistent ? g_pGamePersistent->OnRenderPPUI_query() : false;

	u32 Offset = 0;
	Fvector2 p0, p1;

	//*** exposure-pipeline
	{
		if (t_LUM_src != rt_LUM_pool[0]->pTexture)
			t_LUM_src->surface_set(rt_LUM_pool[0]->pSurface);
		if (t_LUM_dest != rt_LUM_pool[1]->pTexture)
			t_LUM_dest->surface_set(rt_LUM_pool[1]->pSurface);
	}
	{
		//PROF_EVENT("PHASE_AMBIENT_OCCLUSION");

		switch(ps_r_ssao_mode) {
			case 0:
			{
				FLOAT ColorRGBA[4] = {1.0f, 1.0f, 1.0f, 1.0f};
				RContext->ClearRenderTargetView(rt_ssao_temp->pRT, ColorRGBA);
				break;
			}
			case 1:
			{
				phase_ssao();
				break;
			}
			case 2:
			{
				phase_gtao();
				break;
			}
		}
	}

	if(RImplementation.o.deffered_reflecitons) {
		phase_sslr();
	}

	FLOAT ColorRGBA[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	u_setrt(rt_Generic_0, 0, 0, RDepth);

	RCache.set_CullMode(CULL_NONE);
	RCache.set_Stencil(FALSE);

	// draw skybox
	g_pGamePersistent->Environment().RenderClouds();

	RCache.set_Stencil(TRUE, D3DCMP_LESSEQUAL, 0x01, 0xff, 0x00);	// stencil should be >= 1

	if (RImplementation.o.nvstencil) {
		u_stencil_optimize(CRenderTarget::SO_Combine);
		RCache.set_ColorWriteEnable();
	}

	// Draw full-screen quad textured with our scene image
	if (!_menu_pp)
	{
				// Compute params
		Fmatrix		m_v2w;			m_v2w.invert				(Device.mView		);
		CEnvDescriptorMixer& envdesc= *g_pGamePersistent->Environment().CurrentEnv		;
		const float minamb			= 0.001f;
		Fvector4	ambclr			= { _max(envdesc.ambient.x*2,minamb),	_max(envdesc.ambient.y*2,minamb),			_max(envdesc.ambient.z*2,minamb),	0	};
					ambclr.mul		(ps_r2_sun_lumscale_amb);

//.		Fvector4	envclr			= { envdesc.sky_color.x*2+EPS,	envdesc.sky_color.y*2+EPS,	envdesc.sky_color.z*2+EPS,	envdesc.weight					};
		Fvector4	envclr			= { envdesc.hemi_color.x*2+EPS,	envdesc.hemi_color.y*2+EPS,	envdesc.hemi_color.z*2+EPS,	envdesc.weight					};

		Fvector4	fogclr			= { envdesc.fog_color.x,	envdesc.fog_color.y,	envdesc.fog_color.z,		0	};
					envclr.x		*= 2*ps_r2_sun_lumscale_hemi; 
					envclr.y		*= 2*ps_r2_sun_lumscale_hemi; 
					envclr.z		*= 2*ps_r2_sun_lumscale_hemi;
		Fvector4	sunclr,sundir;

		float		fSSAONoise = 2.0f;
					fSSAONoise *= tan(deg2rad(67.5f/2.0f));
					fSSAONoise /= tan(deg2rad(Device.fFOV/2.0f));

		float		fSSAOKernelSize = 150.0f;
					fSSAOKernelSize *= tan(deg2rad(67.5f/2.0f));
					fSSAOKernelSize /= tan(deg2rad(Device.fFOV/2.0f));


		// sun-params
		{
			light*		fuckingsun		= (light*)RImplementation.Lights.sun_adapted._get()	;
			Fvector		L_dir,L_clr;	float L_spec;
			L_clr.set					(fuckingsun->color.r,fuckingsun->color.g,fuckingsun->color.b);
			L_spec						= u_diffuse2s	(L_clr);
			Device.mView.transform_dir	(L_dir,fuckingsun->direction);
			L_dir.normalize				();

			sunclr.set				(L_clr.x,L_clr.y,L_clr.z,L_spec);
			sundir.set				(L_dir.x,L_dir.y,L_dir.z,0);
		}

		dxEnvDescriptorMixerRender &envdescren = *(dxEnvDescriptorMixerRender*)(&*envdesc.m_pDescriptorMixer);

		// Setup textures
		ID3DBaseTexture*	e0	= _menu_pp?0:envdescren.sky_r_textures_env[0].second->surface_get();
		ID3DBaseTexture*	e1	= _menu_pp?0:envdescren.sky_r_textures_env[1].second->surface_get();
		t_envmap_0->surface_set		(e0);	_RELEASE(e0);
		t_envmap_1->surface_set		(e1);	_RELEASE(e1);
	
		// Draw
		RCache.set_Element			(s_combine->E[0]	);
		RCache.set_Geometry			(FSTriangleGeom);

		RCache.set_c				("m_v2w",			m_v2w	);
		RCache.set_c				("L_ambient",		ambclr	);

		RCache.set_c				("Ldynamic_color",	sunclr	);
		RCache.set_c				("Ldynamic_dir",	sundir	);

		RCache.set_c				("env_color",		envclr	);
		RCache.set_c				("fog_color",		fogclr	);

		RCache.set_c				("ssao_noise_tile_factor",	fSSAONoise	);
		RCache.set_c				("ssao_kernel_size",		fSSAOKernelSize	);

        RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);
	}

	if(ps_r2_ls_flags_ext.test(R4FLAG_PUDDLES))
	{
				phase_puddles();
	}

	// Forward rendering
	{
				phase_scene_forward();

		RCache.set_CullMode (CULL_CCW);
		RCache.set_Stencil (FALSE);
		RCache.set_ColorWriteEnable ();

		RImplementation.render_forward	();
		if (g_pGamePersistent) {
			g_pGamePersistent->OnRenderPPUI_main();	// PP-UI
		}
	}

	//	Igor: for volumetric lights
	//	combine light volume here
	if(m_bHasActiveVolumetric)
 		phase_combine_volumetric();
 
	// Distortion filter
	BOOL bDistort = RImplementation.o.distortion_enabled; // This can be modified
	{
		u32 count =  RImplementation.mapDynamicDistort.size() + RImplementation.mapHUDDistort.size();
		if((count < 1 && !_menu_pp)) {
			bDistort= FALSE;
		}

		if(bDistort) 
		{
//			OPTICK_EVENT("render_distort_objects");
			FLOAT ColorRGBA_[4] = {127.0f / 255.0f, 127.0f / 255.0f, 0.0f, 127.0f / 255.0f};
			u_setrt(rt_Generic_1, 0, 0, RDepth);		// Now RT is a distortion mask

			RImplementation.rmNormal();

			RContext->ClearRenderTargetView(rt_Generic_1->pRT, ColorRGBA_);
			RCache.set_CullMode(CULL_CCW);
			RCache.set_Stencil(FALSE);
			RCache.set_ColorWriteEnable();
			
			// Distort Rendering 
			RImplementation.r_dsgraph_render_distort(&RImplementation.task_render);

			if(g_pGamePersistent) 
				g_pGamePersistent->OnRenderPPUI_PP();	// PP-UI

			u_setrt(rt_Generic_2, 0, 0, 0);

			// Draw COLOR
			RCache.set_Element(s_combine->E[1]);
            RCache.set_Geometry(FSTriangleGeom);

            RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);
			RContext->CopyResource(rt_Generic_0->pSurface, rt_Generic_2->pSurface);
		}
	}

	if(ps_r_scale_mode < 2) 
	{
		if(ps_r2_aa_type == 1) 
		{
						phase_fxaa();
			RCache.set_Stencil(FALSE);
		}
		else if(ps_r2_aa_type == 2) 
		{
						phase_smaa();
			RCache.set_Stencil(FALSE);
		}
		else if(ps_r2_aa_type == 3) 
		{
						phase_taa();
		}
	}

	u_setrt(get_width(), get_height(), 0, 0, 0, 0);
	RImplementation.rmNormal();

	switch(ps_r_scale_mode)
	{
		// Переключаемся на 1й
 		case 3:
		{
			if(!phase_fsr()) 
			{
				ps_proxy_r_scale_mode = ps_r_scale_mode = 1;
			}
			break;
		}
		case 2:
		{
			if(!phase_dlss())
			{
				ps_proxy_r_scale_mode = ps_r_scale_mode = 1;
			}
			break;
		}

		default:
		{
			phase_scale();
		}
		break;
	}

	dwWidth = get_target_width();
	dwHeight = get_target_height();

	RImplementation.rmNormal();

	// HDR RT invalidated here
	// Perform blooming filter and distortion if needed
	RCache.set_Stencil(FALSE);
	phase_bloom();

	u_setrt(rt_Back_Buffer, 0, 0, 0);			// LDR RT

	RImplementation.rmNormal();

	RCache.set_CullMode(CULL_NONE);
	RCache.set_Stencil(FALSE);
	{
		//	Set up variable
		Fvector2 vDofKernel;
		vDofKernel.set(0.5f / Device.TargetWidth, 0.5f / Device.TargetHeight);
		vDofKernel.mul(ps_r2_dof_kernel_size);

		// Draw COLOR
		RCache.set_Element(s_combine->E[2]);	// look at blender_combine.cpp

		Fvector3 dof;
		g_pGamePersistent->GetCurrentDof(dof);
		RCache.set_c("dof_params", dof.x, dof.y, dof.z, ps_r2_dof_sky);
		RCache.set_c("dof_kernel", vDofKernel.x, vDofKernel.y, ps_r2_dof_kernel_size, 0);

        RCache.set_Geometry(FSTriangleGeom);
        RCache.Render(D3DPT_TRIANGLELIST, Offset, 0, 3, 0, 1);
	}

	RCache.set_Stencil		(FALSE);

	//	if FP16-BLEND !not! supported - draw flares here, overwise they are already in the bloom target
	g_pGamePersistent->Environment().RenderFlares();	// lens-flares

	if(ps_r4_cas_sharpening > EPS) {
				phase_cas();
	}

	PhaseGasmask();
	PhaseRaindrops();

	if (ps_r2_ls_flags_ext.test(R2FLAG_SPP_SATURATION)) {
				PhaseSaturation();
	}

	if(ps_r2_ls_flags_ext.test(R2FLAG_SPP_VIGNETTE)) {
				PhaseVignette();
	}

	if(ps_r2_ls_flags_ext.test(R2FLAG_SPP_ABERRATION)) {
				PhaseAberration();
	}
	{
				phase_pp();
	}

	//	Re-adapt luminance
	RCache.set_Stencil(FALSE);

	//*** exposure-pipeline-clear
	{
		std::swap(rt_LUM_pool[0], rt_LUM_pool[1]);
		t_LUM_src->surface_set		(nullptr);
		t_LUM_dest->surface_set		(nullptr);
	}
 
}

void CRenderTarget::phase_wallmarks		()
{
	// Targets
	u_setrt(rt_Color, nullptr, nullptr, RDepth);
	// Stencil	- draw only where stencil >= 0x1
	RCache.set_Stencil					(TRUE,D3DCMP_LESSEQUAL,0x01,0xff,0x00);
	RCache.set_CullMode					(CULL_CCW);
	RCache.set_ColorWriteEnable			(D3DCOLORWRITEENABLE_RED|D3DCOLORWRITEENABLE_GREEN|D3DCOLORWRITEENABLE_BLUE);
}

void CRenderTarget::phase_combine_volumetric()
{
	u_setrt(rt_Generic_0, 0, 0, RDepth);
	//	Sets limits to both render targets
	RCache.set_ColorWriteEnable(D3DCOLORWRITEENABLE_RED|D3DCOLORWRITEENABLE_GREEN|D3DCOLORWRITEENABLE_BLUE);
	{
		// Draw
		RCache.set_Element			(s_combine_volumetric->E[0]	);
		RCache.set_Geometry			(FSTriangleGeom);
		RCache.Render				(D3DPT_TRIANGLELIST,0,0,3,0,1);
	}
	RCache.set_ColorWriteEnable();
}
