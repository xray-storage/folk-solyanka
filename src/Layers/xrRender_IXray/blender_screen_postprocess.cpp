#include "stdafx.h"

#include "blender_screen_postprocess.h"
#include "uber_deffer.h"

CBlender_SPP::CBlender_SPP() { description.CLS = 0; }
CBlender_SPP::~CBlender_SPP() {}

void CBlender_SPP::Compile(CBlender_Compile& C)
{
    IBlender::Compile(C);

    switch (C.iElement)
    {
        case ScreenPostProcessType::Vignette:
            C.r_Pass("stub_fullscreen_triangle", "vignette", FALSE, FALSE, FALSE);
            break;
        case ScreenPostProcessType::Aberration:
            C.r_Pass("stub_fullscreen_triangle", "chromatic_aberration", FALSE, FALSE, FALSE);
            break;
        case ScreenPostProcessType::Saturation:
            C.r_Pass("stub_fullscreen_triangle", "saturation", FALSE, FALSE, FALSE);
            break;
        case ScreenPostProcessType::Raindrops:
        {
            C.r_Pass("stub_fullscreen_triangle", "raindrops", FALSE, FALSE, FALSE);
            C.r_dx10Texture("s_droplets", "shaders\\fx_hud_droplets");
            break;
        }
    }

    C.r_dx10Texture("s_image", r2_RT_backbuffer_final);

    C.r_dx10Sampler("smp_nofilter");
    C.r_dx10Sampler("smp_rtlinear");

    C.r_End();
}