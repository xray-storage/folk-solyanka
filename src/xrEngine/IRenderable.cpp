#include "stdafx.h"
#include "../xrcdb/ispatial.h"
#include "irenderable.h"


extern ENGINE_API BOOL g_bRendering;
IRenderable::IRenderable()
{
	ISpatialOwner::spatial_create(g_SpatialSpace, this, STYPE_RENDERABLE);

	renderable.xform.identity			();
	renderable.visual					= nullptr;
	renderable.pROS						= nullptr;
	renderable.pROS_Allowed				= TRUE;
}

IRenderable::~IRenderable()
{
	VERIFY								(!g_bRendering); 
	Render->model_Delete				(renderable.visual);
	if (renderable.pROS)			
		Render->ros_destroy					(renderable.pROS);
	renderable.visual					= nullptr;
	renderable.pROS						= nullptr;

	mt_signature = 0;
}

IRender_ObjectSpecific*				IRenderable::renderable_ROS				()	
{
	if (!renderable.pROS_Allowed)	return nullptr;

	if (0==renderable.pROS)	
		renderable.pROS	= Render->ros_create(this);
	return renderable.pROS	;
}
