#include "stdafx.h"

#include "r4_rendertarget.h"

void CRenderTarget::phase_gtao()
{
	// Calculate projection factor, to transform world radius to screen space
	float p_scale = RCache.get_height() / (tan(deg2rad(Device.fFOV) * 0.5f) * 2.0f);
	p_scale *= 0.5;
	FVF::TL* pv = nullptr;

	{
		// Render the AO and view-z into new rendertarget
		u_setrt(rt_gtao_0, nullptr, nullptr, nullptr);
		RCache.set_CullMode(CULL_NONE);
		RCache.set_Stencil(FALSE);

		//Go go power rangers
		RCache.set_Element(s_gtao->E[0]);
		RCache.set_c("gtao_parameters", p_scale);
		RCache.set_Geometry(FSTriangleGeom);
		RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);
	}

	{
		// Blur...
		u_setrt(rt_ssao_temp, nullptr, nullptr, nullptr);
		RCache.set_CullMode(CULL_NONE);
		RCache.set_Stencil(FALSE);

		// Go go power rangers
		RCache.set_Element(s_gtao->E[1]);
		RCache.set_Geometry(FSTriangleGeom);
		RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);
	}
}

void CRenderTarget::phase_sslr()
{
	{
		// Render the AO and view-z into new rendertarget
		u_setrt(rt_sslr, nullptr, nullptr, nullptr);
		RCache.set_CullMode(CULL_NONE);

		//Go go power rangers
		RCache.set_Element(s_gtao->E[2]);
		RCache.set_Geometry(FSTriangleGeom);
		RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);
	}

	{
		u_setrt(rt_sslr_temp, nullptr, nullptr, nullptr);
		RCache.set_CullMode(CULL_NONE);

		// Go go power rangers
		RCache.set_Element(s_gtao->E[3]);
		RCache.set_Geometry(FSTriangleGeom);
		RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);
	}

	{
		u_setrt(rt_sslr, nullptr, nullptr, nullptr);
		RCache.set_CullMode(CULL_NONE);

		// Go go power rangers
		RCache.set_Element(s_gtao->E[4]);
		RCache.set_Geometry(FSTriangleGeom);
		RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);
	}

	RContext->CopyResource(rt_sslr_old->pSurface, rt_sslr->pSurface);
}