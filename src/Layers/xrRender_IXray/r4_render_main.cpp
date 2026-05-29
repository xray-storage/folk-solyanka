#include "stdafx.h"

#include "../../xrEngine/IGame_Persistent.h"
#include "FBasicVisual.h"
#include "../../xrEngine/xr_object.h"
#include "../../xrEngine/CustomHUD.h"
#include "../../Include/xrRender/ParticleCustom.h"

static	float	CalcSSADynamic(const Fvector& C, float R)
{
	Fvector4 v_res1, v_res2;
	Device.mFullTransform.transform(v_res1, C);
	Device.mFullTransform.transform(v_res2, Fvector(C).mad(Device.vCameraRight, R));
	return	v_res1.sub(v_res2).magnitude();
}
constexpr float base_fov = 67.f;
  
// Aproximate, adjusted by fov, distance from camera to position (For right work when looking though binoculars and scopes)
static float GetDistFromCamera(const Fvector& from_position)
{
	float distance = Device.vCameraPosition.distance_to(from_position);
	float fov_K = base_fov / Device.fFOV;
	float adjusted_distane = distance / fov_K;

	return adjusted_distane;
}

// Регистрация визовов для on_frame выполнения !
 

void CRender::render_main(bool deffered, bool zfill)
{
	OPTICK_EVENT("render_main");
  	marker++;
	bool dont_test_sectors = Sectors.size() <= 1;
 
	Device.Statistic->RenderMain.Begin();
	 
	// Calculate sector(s) and their objects
	if (pLastSector)
	{	
		// Determine visibility for static geometry hierrarhy
		 
 		{
 			OPTICK_EVENT("render qFrustrum");

			// Traverse object database
			g_SpatialSpace->q_frustum
			(
				lstRenderablesMain,
				ISpatial_DB::O_ORDERED,
				STYPE_RENDERABLE + STYPE_RENDERABLESHADOW + STYPE_PARTICLE + STYPE_LIGHTSOURCE,
				ViewBase);//nearest sorting

			// Determine visibility for dynamic part of scene
			set_Object(0);
			u32 uID_LTRACK = 0xffffffff;
			if (phase == CRender::PHASE_NORMAL)
			{
				// update light-vis for current entity / actor
				if (CObject* O = g_pGameLevel->CurrentViewEntity())
				{
					if (!O->getDestroy())
					{
						if (CROS_impl* R = (CROS_impl*)O->ROS())
							R->update(O);
					}
				}

				if (lstRenderablesMain.size())
				{
					uLastLTRACK++;
					uID_LTRACK = uLastLTRACK % lstRenderablesMain.size();

					// update light-vis for selected entity
					// track lighting environment
					if (IRenderable* renderable = (IRenderable*)lstRenderablesMain[uID_LTRACK]->dcast_Renderable())
					{
						if (CROS_impl* T = (CROS_impl*)renderable->renderable_ROS())
							T->update(renderable);
					}
				}
			}
  		}

		Device.Statistic->RenderMainVIS_Static.Begin();

		// Из текущего потока 
		OPTICK_PUSH("Building Static - Traverse");

		// Traverse sector/portal structure
		PortalTraverser.traverse
		(
			pLastSector,
			ViewBase,
			Device.vCameraPosition,
			Device.mFullTransform,
			CPortalTraverser::VQ_HOM + CPortalTraverser::VQ_SSA + CPortalTraverser::VQ_FADE
		);
		OPTICK_POP();


		if (deffered)
		{
			OPTICK_PUSH("Building Static - Graph");

			task_render.clear_data();	// Полная очистка !
			task_render.mask_data[0] = true;
			task_render.mask_data[1] = true;
			task_render.mask_data[2] = true;
			task_render.PhaseID = PHASE_NORMAL;

			// Главное так передавать !
			for (auto& K : PortalTraverser.hash_map_sectors)
			{
				CSector* Sector = K.key;
				auto& Frustrom = K.val; // Frustrums

				// Сектора одни для всех поэтому data буферы под потоки сделал
				for (auto& F : Frustrom)
				{
					// не Добовлять геометрию !
					add_Geometry_tasked(&task_render, Sector->root(), &F);
				}
			}
			OPTICK_POP();

			Device.Statistic->RenderMainVIS_Static.End();
		}
		
   
		{
			Device.Statistic->RenderMainVIS_Dynamic.Begin();

			OPTICK_EVENT("render dynamic"); 
			extern int PDistance;
			extern int LDistance;
 			for (u32 o_it = 0; o_it < lstRenderablesMain.size(); o_it++)
			{
				ISpatialShared spatial = lstRenderablesMain[o_it];
				if (0 == spatial) continue;

				spatial->spatial_updatesector();
				CSector* sector = (CSector*)spatial->spatial.sector;
				if (0 == sector) continue;
 
				// se7kills and v2v3v4 code (Lighting distance)
				if (spatial->spatial.type & STYPE_LIGHTSOURCE && deffered)
				{
					// lightsource
					light* L = (light*)(spatial->dcast_Light());
					if (!L)	continue;
					
					float	lod = L->get_LOD();
					if (lod > EPS_L)
					{
						vis_data& vis = L->get_homdata();
						if (L->get_hud_mode() || HOM.visible(vis) && vis.sphere.P.distance_to_xz(Device.vCameraPosition) < LDistance)
						{
							Lights.add_light(L);
						}
					}

					continue;
				}

				if (!HOM.visible(spatial->spatial.sphere))	continue;


				// Dynamic Render
				{
					auto& Frustum = PortalTraverser.get_frustums(sector);
  					for (u32 v_it = 0; v_it < Frustum.size(); v_it++)
					{
						CFrustum& view = Frustum[v_it];
						if (!view.testSphere_dirty(spatial->spatial.sphere.P, spatial->spatial.sphere.R))	continue;

						if (spatial->spatial.type & STYPE_RENDERABLE && deffered)
						{
							// renderable
							if (IRenderable* renderable = spatial->dcast_Renderable() )
							{
								if (Device.vCameraPosition.distance_to_sqr(spatial->spatial.sphere.P) < _sqr(g_pGamePersistent->Environment().CurrentEnv->fog_distance))
								{
									if (CalcSSADynamic(spatial->spatial.sphere.P, spatial->spatial.sphere.R) > spatial->spatial.ssa_dyn_factor)
 									{
 										if (spatial->spatial.sphere.R > 1.f)
										{
											// Rendering
											set_Object(renderable);
											renderable->renderable_Render();
											set_Object(0);
										}
									}

									if (spatial->spatial.sphere.R <= 1.f)
									{
										// Rendering
										set_Object(renderable);
										renderable->renderable_Render();
										set_Object(0);
									}
								}
							}
						}

						if (spatial->spatial.type & STYPE_PARTICLE && !deffered)
						{
 							// Если и сдохнет то не должно упасть 
 							if (PDistance < spatial->spatial.sphere.P.distance_to_xz(Device.vCameraPosition)) continue;

							IRenderable* API = spatial->dcast_Renderable();
							if (API && API->mt_signature == SIGNATURE_MT_RENDERABLE)
							{
								set_Object(API);
								API->renderable_Render();
								set_Object(0);
							}
 
						}
					}
				}
			}
			Device.Statistic->RenderMainVIS_Dynamic.End();

		}

		if (g_pGameLevel && psDeviceFlags.test(rsDrawDynamic) && (phase == PHASE_NORMAL))
		{
 			g_hud->Render_Last();		// HUD
		}
 	}
	else
	{
		set_Object(0);
		if (g_pGameLevel && psDeviceFlags.test(rsDrawDynamic) && (phase == PHASE_NORMAL))
		{
 			g_hud->Render_Last();		// HUD
		}
	}


	Device.Statistic->RenderMain.End();
}
