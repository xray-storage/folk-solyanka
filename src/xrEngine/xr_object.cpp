#include "stdafx.h"
#include "igame_level.h"

#include "xr_object.h"
#include "../xrcdb/xr_area.h"
#include "render.h"
#include "xrLevel.h"
 
#include "../Include/xrRender/RenderVisual.h"
#include "../Include/xrRender/Kinematics.h"

#include "x_ray.h"
#include "GameFont.h"

#include "mp_logging.h"
#include "xr_collide_form.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <intrin.h>
#pragma warning(pop)

#pragma intrinsic(_InterlockedCompareExchange)

void CObject::cName_set			(shared_str N)
{ 
	NameObject	=	N; 
}
void CObject::cNameSect_set		(shared_str N)
{ 
	NameSection	=	N; 
}
 
void CObject::cNameVisual_set	(shared_str N)
{ 
	// check if equal
	if (*N && *NameVisual)
	if (N==NameVisual)	
		return;

	// replace model
	if (*N && N[0]) 
	{
		IRenderVisual			*old_v = renderable.visual;
 		NameVisual				= N;
		
		EVENT_PUSH("Visual Create")
		renderable.visual		= Render->model_Create	(*N);
		EVENT_POP

		if (!renderable.visual && ( !IsStalker() && !IsActor() ) )
		{ 
 			NameVisual = "fixer\\no_visual.ogf";
			renderable.visual = Render->model_Create(NameVisual.c_str());
			Msg("$ (Model: %s) Changed to fixed\\no_visual.ogf ", N.c_str());
		}
		 
		EVENT_PUSH("Visual Create Update")
 
		IKinematics* old_k	= old_v?old_v->dcast_PKinematics():NULL;
		IKinematics* new_k	= renderable.visual->dcast_PKinematics();
				
		if(old_k && new_k)
		{
			new_k->SetUpdateCallback(old_k->GetUpdateCallback());
			new_k->SetUpdateCallbackParam(old_k->GetUpdateCallbackParam());
		}

		EVENT_POP
		::Render->model_Delete	(old_v);
	} 
	else 
	{
		::Render->model_Delete	(renderable.visual);
		NameVisual				= 0;
 	}
 
	OnChangeVisual				();
}

#pragma warning (disable: 4995)
shared_str CObject::shedule_Name() const
{
	string256 tmp;
	sprintf(tmp, "Section: %s | Name : %s | SelfID: %u", *cNameSect(), *cName(), ID());
	return tmp;
};

// flagging
void CObject::processing_activate	()
{
	VERIFY3	(255!= Props.bActiveCounter, "Invalid sequence of processing enable/disable calls: overflow",*cName());
	Props.bActiveCounter			++;
	if (0==(Props.bActiveCounter-1))	
		g_pGameLevel->Objects.o_activate	(this);
}

void CObject::processing_deactivate	()
{
	VERIFY3	(0	!= Props.bActiveCounter, "Invalid sequence of processing enable/disable calls: underflow",*cName());
	Props.bActiveCounter			--;
	if (0==Props.bActiveCounter)	
		g_pGameLevel->Objects.o_sleep		(this);
}

void CObject::setEnabled			(BOOL _enabled)
{
	if (_enabled){
		Props.bEnabled							=	1;	
		if (collidable.model)
			SpatialComponent->spatial.type	|=	STYPE_COLLIDEABLE;
	}else{
		Props.bEnabled							=	0;
		SpatialComponent->spatial.type							&=	~STYPE_COLLIDEABLE;
	}
}
void CObject::setVisible			(BOOL _visible)
{
	if (_visible){				// Parent should control object visibility itself (??????)
		Props.bVisible							= 1;
		if (renderable.visual)	
			SpatialComponent->spatial.type	|=	STYPE_RENDERABLE;
	}
	else
	{
		Props.bVisible							= 0;
		SpatialComponent->spatial.type							&=	~STYPE_RENDERABLE;
	}
}


void	CObject::Center					(Fvector& C)	const	
{ 
	if (renderable.visual)
	{
 		Fvector P = renderable.visual->getVisData().sphere.P;
 		renderable.xform.transform_tiny(C, P);
	}
}

float	CObject::Radius					()				const	
{
	if (renderable.visual)
	{
		VERIFY2(renderable.visual, *cName());
		return renderable.visual->getVisData().sphere.R;
	}
	return 0.0f;		
}

const	Fbox&	CObject::BoundingBox	()				const	
{
	if (renderable.visual)
	{
		VERIFY2(renderable.visual, *cName());
		return renderable.visual->getVisData().box;
	}
	else
	{
		return Fbox();
	}
}

//----------------------------------------------------------------------
// Class	: CXR_Object
// Purpose	:
//----------------------------------------------------------------------
CObject::CObject		( )	
{
	// Transform
	Props.storage				= 0;
	mt_signature				= OBJECT_MT_FLAG;
	Parent						= NULL;

	NameObject					= NULL;
	NameSection					= NULL;
	NameVisual					= NULL;

	destroy_relcase = false;
}

CObject::~CObject				( )
{
	cNameVisual_set				( 0 );
	cName_set					( 0 );
	cNameSect_set				( 0 );

	mt_signature = 0;
	destroy_relcase = true;
}

void CObject::Load				(LPCSTR section )
{
	// Name
	R_ASSERT					(section);
	cName_set					(section);
	cNameSect_set				(section);
	
	// Visual and light-track
	if (pSettings->line_exist(section, "visual"))
	{
		string_path					tmp;
		xr_strcpy					(tmp, pSettings->r_string(section,"visual"));
		if(strext(tmp)) 
			*strext(tmp)			=0;
		xr_strlwr					(tmp);

		cNameVisual_set				(tmp);
	}
	setVisible					(false);
}

BOOL CObject::net_Spawn			(CSE_Abstract* data)
{
	OPTICK_EVENT("CObject::net_spawn")
	PositionStack.clear			();

	VERIFY						(_valid(renderable.xform));

	if (0==Visual() && pSettings->line_exist( cNameSect(), "visual" ) )
		cNameVisual_set			(pSettings->r_string( cNameSect(), "visual" ) );

	if (0==collidable.model) 
	{
		if (pSettings->line_exist(cNameSect(),"cform"))
		{
			VERIFY3				(*NameVisual, "Model isn't assigned for object, but cform requisted",*cName());
			collidable.model	= xr_new<CCF_Skeleton>	(this);
		}
	}

	R_ASSERT					(SpatialComponent->spatial.space);
	spatial_register			();

	if (register_schedule())
		shedule_register		();

	// reinitialize flags
	processing_activate			();
	setDestroy					(false);
 
	return TRUE					;
}

void CObject::net_Destroy		()
{
	VERIFY						(getDestroy());
	xr_delete					(collidable.model);
	if (register_schedule())
		shedule_unregister		();

	spatial_unregister			();
	cNameVisual_set				( 0 );
}

//////////////////////////////////////////////////////////////////////////
const	float	base_spu_epsP		= 0.05f;
const	float	base_spu_epsR		= 0.05f;
void	CObject::spatial_update		(float eps_P, float eps_R)
{
	//
	BOOL	bUpdate=FALSE;
	if (PositionStack.empty())
	{
		// Empty
		bUpdate							= TRUE;
		PositionStack.push_back			(SavedPosition());
		PositionStack.back().dwTime		= Device.dwTimeGlobal;
		PositionStack.back().vPosition	= Position();
	} else {
		if (PositionStack.back().vPosition.similar(Position(),eps_P))
		{
			// Just update time
			PositionStack.back().dwTime		= Device.dwTimeGlobal;
		} else {
			// Register _new_ record
			bUpdate							= TRUE;
			if (PositionStack.size()<4)		{
				PositionStack.push_back			(SavedPosition());
			} else {
				PositionStack[0]				= PositionStack[1];
				PositionStack[1]				= PositionStack[2];
				PositionStack[2]				= PositionStack[3];
			}
			PositionStack.back().dwTime		= Device.dwTimeGlobal;
			PositionStack.back().vPosition	= Position();
		}
	}

	if (bUpdate)		
	{
		spatial_move	();
	}
	else
	{
		if (SpatialComponent->spatial.node_ptr)
		{	// Object registered!
			if (!fsimilar(Radius(), SpatialComponent->spatial.sphere.R,eps_R))
				spatial_move();
			else			{
				Fvector			C;
				Center			(C);
				if (!C.similar(SpatialComponent->spatial.sphere.P,eps_P))
					spatial_move();
			}
			// else nothing to do :_)
		}
	}
}

// Updates
void CObject::UpdateCL			()
{
 	// consistency check
#ifdef DEBUG
	VERIFY2								(_valid(renderable.xform),*cName());

	if (Device.dwFrame==dbg_update_cl)								Debug.fatal	(DEBUG_INFO,"'UpdateCL' called twice per frame for %s",*cName());
	dbg_update_cl	= Device.dwFrame;

	if (Parent && spatial.node_ptr)									Debug.fatal	(DEBUG_INFO,"Object %s has parent but is still registered inside spatial DB",*cName());

	if ((0==collidable.model)&&(spatial.type&STYPE_COLLIDEABLE))	Debug.fatal	(DEBUG_INFO,"Object %s registered as 'collidable' but has no collidable model",*cName());
#endif

	spatial_update				(base_spu_epsP*5,base_spu_epsR*5);

	if (IsActor() || IsStalker())
		LastInDoor = ROS() ? ROS()->get_luminocity_hemi() < 0.01f : false;
}

void CObject::UpdateCL_Lua()
{

}


void CObject::shedule_Update	( u32 T )
{
	// consistency check
	// Msg						("-SUB-:[%x][%s] CObject::shedule_Update",dynamic_cast<void*>(this),*cName());
	ISheduled::shedule_Update	(T);
	spatial_update				(base_spu_epsP*1,base_spu_epsR*1);
}

void	CObject::spatial_register	()
{
	Center			( SpatialComponent->spatial.sphere.P);
	SpatialComponent->spatial.sphere.R			= Radius();
	ISpatialOwner::spatial_register	();
}

void	CObject::spatial_unregister()
{
	ISpatialOwner::spatial_unregister();
}

void	CObject::spatial_move()
{
	Center			( SpatialComponent->spatial.sphere.P);
	SpatialComponent->spatial.sphere.R			= Radius();
	ISpatialOwner::spatial_move		();
}

CObject::SavedPosition CObject::ps_Element(u32 ID) const
{
	VERIFY(ID<ps_Size());
	return PositionStack[ID];
}

void CObject::renderable_Render	()
{

}

#include "IGame_Persistent.h"

float CObject::shedule_Scale()
{
	// Ќе здесь в GameObject.cpp добалю чтобы провер€ть если мы на сервере
	if (g_dedicated_server)
 		return Device.vCameraPosition.distance_to(Position()) / 200;
	else 
		return xr_shedule_scale;
}

CObject* CObject::H_SetParent	(CObject* new_parent, bool just_before_destroy)
{
	if (new_parent==Parent)	
		return new_parent;

	CObject* old_parent	= Parent; 
	
	VERIFY2((new_parent==0)||(old_parent==0),"Before set parent - execute H_SetParent(0)");

 	if (0==old_parent)
		OnH_B_Chield		();	// before attach
	else			
		OnH_B_Independent	(just_before_destroy); // before detach

	if (new_parent)	
		spatial_unregister	();
	else			
		spatial_register	();

	Parent				= new_parent;
	if (0==old_parent)	
		OnH_A_Chield		();	// after attach
	else				
		OnH_A_Independent	(); // after detach
 
	return				old_parent;
}

void CObject::OnH_A_Chield		()
{
}
void CObject::OnH_B_Chield		()
{
	setVisible	(false);
}
void CObject::OnH_A_Independent	()
{
	setVisible	(true);
}

void CObject::OnH_B_Independent	(bool just_before_destroy)
{
}

void CObject::setDestroy			(BOOL _destroy)
{
 	if (_destroy == (BOOL)Props.bDestroy) return;
	Props.bDestroy	= _destroy?1:0;

	if (_destroy)
	{
		g_pGameLevel->Objects.register_object_to_destroy	(this);
	}
	else
		VERIFY		(!g_pGameLevel->Objects.registered_object_to_destroy(this));
}

Fvector CObject::get_new_local_point_on_mesh	( u16& bone_id ) const
{
	bone_id				= u16(-1);
	return				Fvector().random_dir().mul(.7f);
}

Fvector CObject::get_last_local_point_on_mesh	( Fvector const& local_point, u16 const bone_id ) const
{
	VERIFY				( bone_id == u16(-1) );

	Fvector				result;
	// Fetch data
	Fmatrix				mE;
	const Fmatrix&		M = XFORM();
	const Fbox&			B = CFORM()->getBBox();

	// Build OBB + Ellipse and X-form point
	Fvector				c,r;
	Fmatrix				T,mR,mS;
	B.getcenter			(c);
	B.getradius			(r);
	T.translate			(c);
	mR.mul_43			(M,T);
	mS.scale			(r);
	mE.mul_43			(mR,mS); 
	mE.transform_tiny	(result,local_point);

	return				result;
}