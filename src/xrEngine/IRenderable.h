#pragma once 

#include "render.h"
#define SIGNATURE_MT_RENDERABLE 0xAA33FF54
//////////////////////////////////////////////////////////////////////////
// definition ("Renderable")
class	ENGINE_API	IRenderable : public ISpatialOwner
{
public:
	struct 
	{
		Fmatrix							xform						;
		IRenderVisual*					visual						;
		IRender_ObjectSpecific*			pROS						;
		BOOL							pROS_Allowed				;
	}	renderable;
public:
	u32									mt_signature				= SIGNATURE_MT_RENDERABLE;
										IRenderable					();
	virtual								~IRenderable				();
	IRender_ObjectSpecific*				renderable_ROS				()	;
 	virtual	void						renderable_Render			()	= 0;
	virtual	BOOL						renderable_ShadowGenerate	()	{ return FALSE; };
	virtual	BOOL						renderable_ShadowReceive	()	{ return FALSE; };


	// SSS
	virtual float GetHotness() { return 0.0; }			//--DSR-- HeatVision
	virtual float GetTransparency() { return 0.0; }		//--DSR-- HeatVision
	virtual float GetGlowing() { return 0.0; }			//--DSR-- SilencerOverheat


	// Renderable Spatial
	virtual IRenderable* dcast_Renderable() override { return this; }
};
