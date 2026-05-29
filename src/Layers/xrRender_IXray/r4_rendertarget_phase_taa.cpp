#include "stdafx.h"
#include "r4_rendertarget.h"

void CRenderTarget::phase_taa()
{
    // Output directly to rt_Generic_0 hence we didn't call CopyResource before
    u_setrt(rt_Generic_2, nullptr, nullptr, nullptr);
    RCache.set_CullMode(CULL_NONE);
    RCache.set_Stencil(FALSE);

    RCache.set_Element(s_taa->E[0]);
    RCache.set_Geometry(FSTriangleGeom);
    RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);

	// Save previous frame
	RContext->CopyResource(rt_Generic_0_prev->pSurface, rt_Generic_2->pSurface);

	// Copy to rt_Generic_0... waste more perf...
	RContext->CopyResource(rt_Generic_0->pSurface, rt_Generic_2->pSurface);
}
