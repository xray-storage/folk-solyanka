#include "stdafx.h"
#include "../../xrEngine/Rain.h"

void CRenderTarget::RenderEffect(ScreenPostProcessType postProcessType)
{
    // Set render target
    u_setrt(rt_Back_Buffer_AA, nullptr, nullptr, nullptr);

    // Configure rendering settings
    RCache.set_CullMode(CULL_NONE);
    RCache.set_Stencil(false);

    // Set shader and geometry
    RCache.set_Element(s_spp->E[postProcessType]);
    RCache.set_Geometry(FSTriangleGeom);

    // Render
    RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);

    // Copy resource
    RContext->CopyResource(rt_Back_Buffer->pSurface, rt_Back_Buffer_AA->pSurface);
}

void CRenderTarget::PhaseAberration() {
    RenderEffect(ScreenPostProcessType::Aberration);
}

void CRenderTarget::PhaseVignette() {
    RenderEffect(ScreenPostProcessType::Vignette);
}

void CRenderTarget::PhaseSaturation() {
    RenderEffect(ScreenPostProcessType::Saturation);
}

void CRenderTarget::PhaseRaindrops()
{
	const bool ItemCfgHudRainDropsAvialable = g_pGamePersistent->ShaderParams.ItemCfgHudRainDropsAvialable;
	if (!ItemCfgHudRainDropsAvialable)
	{
		return;
	}

	const float condition = g_pGamePersistent->ShaderParams.HelmetCondition;
	if (condition < 0)
	{
		return;
	}

	if (g_pGamePersistent->Environment().eff_Rain && g_pGamePersistent->Environment().eff_Rain->GetRainHemi() < 0.15f)
	{
		return;
	}
	
	if (g_pGamePersistent->ShaderParams.DropletsClear)
		return;

	if (g_pGamePersistent->Environment().wetness_factor < EPS_L)
	{
		return;
	}

	RenderEffect(ScreenPostProcessType::Raindrops);
}

void CRenderTarget::PhaseGasmask()
{
	const bool ItemCfgHudGasMaskAvialable = g_pGamePersistent->ShaderParams.ItemCfgHudGasMaskAvialable;
	if (!ItemCfgHudGasMaskAvialable)
	{
		return;
	}

	const float condition = g_pGamePersistent->ShaderParams.HelmetCondition;
	if (condition < 0)
	{
		return;
	}

	size_t currentState = 4 - ((1.f * condition) * 4);
	clamp(currentState, 0ull, 3ull);

	// Set render target
	u_setrt(rt_Back_Buffer_AA, nullptr, nullptr, nullptr);

	// Configure rendering settings
	RCache.set_CullMode(CULL_NONE);
	RCache.set_Stencil(false);

	// Set shader and geometry
	RCache.set_Element(s_gasmask->E[currentState]);
	RCache.set_Geometry(FSTriangleGeom);

	// Render
    RCache.Render(D3DPT_TRIANGLELIST, 0, 0, 3, 0, 1);

	// Copy resource
	RContext->CopyResource(rt_Back_Buffer->pSurface, rt_Back_Buffer_AA->pSurface);
}
