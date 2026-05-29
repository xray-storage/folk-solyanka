#include "stdafx.h"
#pragma hdrstop

#include "ModelPool.h"

#include "../../xrEngine/Fmesh.h"
#include "../../xrEngine/IGame_Persistent.h"
#ifndef _EDITOR
#	include "FLOD.h"
#	include "FTreeVisual.h"
#endif

#include "FVisual.h"
#include "FProgressive.h"
#include "ParticleEffect.h"
#include "ParticleGroup.h"
#include "FSkinned.h"
#include "FHierrarhyVisual.h"
#include "SkeletonAnimated.h"

dxRender_Visual* CModelPool::Instance_Create(u32 type)
{
	dxRender_Visual *V = nullptr;

	// Check types
	switch (type) {
	case MT_NORMAL:				// our base visual
		V	= new Fvisual				();
		break;
	case MT_HIERRARHY:
		V	= new FHierrarhyVisual		();
		break;
	case MT_PROGRESSIVE:		// dynamic-resolution visual
		V	= new FProgressive			();
		break;
	case MT_SKELETON_ANIM:
		V	= new CKinematicsAnimated	();
		break;
	case MT_SKELETON_RIGID:
		V	= new CKinematics			();
		break;
	case MT_SKELETON_GEOMDEF_PM:
		V	= new CSkeletonX_PM			();
		break;
	case MT_SKELETON_GEOMDEF_ST:
		V	= new CSkeletonX_ST			();
		break;
	case MT_PARTICLE_EFFECT:
		V	= new PS::CParticleEffect	();
		break;
	case MT_PARTICLE_GROUP:
		V	= new PS::CParticleGroup	();
		break;
#ifndef _EDITOR
	case MT_LOD:
		V	= new FLOD					();
		break;
	case MT_TREE_ST:
		V	= new FTreeVisual_ST		();
		break;
	case MT_TREE_PM:
		V	= new FTreeVisual_PM		();
		break;
#endif
	default:
		FATAL	("Unknown visual type");
		break;
	}
	R_ASSERT	(V);
	V->Type		= type;
	return		V;
}

dxRender_Visual*	CModelPool::Instance_Duplicate	(dxRender_Visual* V)
{
	R_ASSERT(V);
	dxRender_Visual* N		= Instance_Create(V->Type);
	N->Copy			(V);
	N->Spawn		();
    // inc ref counter
	for (xr_vector<ModelDef>::iterator I=Models.begin(); I!=Models.end(); I++) 
		if (I->model==V)
		{ 
			I->refs++; 
			break;
		}
	return N;
}

dxRender_Visual* CModelPool::Instance_Load(const char* N, BOOL allow_register)
{
	dxRender_Visual* V;
	string_path		fn;
	string_path		name;

	// Add default ext if no ext at all
	if (0 == strext(N))	xr_strconcat(name, N, ".ogf");
	else				xr_strcpy(name, sizeof(name), N);

	// Load data from MESHES or LEVEL
	if (!FS.exist(N))
	{
		if (!FS.exist(fn, "$level$", name))
			if (!FS.exist(fn, "$game_meshes$", name)) 
			{
				Debug.fatal(DEBUG_INFO, "Can't find model file '%s'.", name);
			}
	}
	else {
		xr_strcpy(fn, N);
	}


	// Actual loading
	IReader* data = FS.r_open(fn);
	if (!data)
	{
		Msg("Model is Corupted: %s", fn);
		return 0;
	}

	ogf_header			H;
	data->r_chunk_safe	(OGF_HEADER,&H,sizeof(H));
	V = Instance_Create (H.type);
	V->Load				(N,data,0);
	FS.r_close			(data);
	g_pGamePersistent->RegisterModel(V);

	// Registration
	if (allow_register)
		Instance_Register(N,V);

	return V;
}

dxRender_Visual* CModelPool::Instance_Load(const char* name, IReader* data, BOOL allow_register)
{
	dxRender_Visual	*V;
	
	ogf_header			H;
	data->r_chunk_safe	(OGF_HEADER,&H,sizeof(H));
	V = Instance_Create (H.type);
	V->Load				(name,data,0);

	// Registration
	if (allow_register) Instance_Register(name,V);
	return V;
}

void CModelPool::Instance_Register(const char* N, dxRender_Visual* V)
{
	// Registration
	ModelDef			M;
	M.name				= N;
	M.model				= V;
	Models.push_back	(M);

}


void CModelPool::Destroy()
{
	// Pool
	Pool.clear();

	// Registry
	while(!Registry.empty())
	{
		REGISTRY_IT it	= Registry.begin();
		if (it == Registry.end())
			break;

		dxRender_Visual* V=(dxRender_Visual*)it->first;
		DeleteInternal	(V,TRUE);
	}

	// Base/Reference
	xr_vector<ModelDef>::iterator	I = Models.begin();
	xr_vector<ModelDef>::iterator	E = Models.end();
	for (; I!=E; I++)
	{
		I->model->Release();
		xr_delete(I->model);
	}
	
	Models.clear();

	// cleanup motions container
	g_pMotionsContainer->clean(false);
}

CModelPool::CModelPool()
{
    bForceDiscard 			= FALSE;
    bAllowChildrenDuplicate	= TRUE; 
	g_pMotionsContainer		= new motions_container();
}

CModelPool::~CModelPool()
{
	Destroy					();
	xr_delete				(g_pMotionsContainer);
}

dxRender_Visual* CModelPool::Instance_Find(const char* N)
{
	dxRender_Visual*				Model=0;
	xr_vector<ModelDef>::iterator	I;
	for (I=Models.begin(); I!=Models.end(); I++)
	{
		if (I->name[0] && (0==xr_strcmp(*I->name,N))) 
		{
			Model = I->model;
			break;
		}
	}
	return Model;
}

dxRender_Visual* CModelPool::Create(const char* name, IReader* data)
{
	string_path low_name;	VERIFY	(xr_strlen(name)<sizeof(low_name));
	xr_strcpy(low_name,name);	_strlwr	(low_name);
	if (strext(low_name))	*strext	(low_name)=0;
 
	OPTICK_EVENT("Model:: Create");

	// 0. Search POOL
	POOL_IT	it			=	Pool.find	(low_name);
	if (it!=Pool.end())
	{
		// 1. Instance found
        dxRender_Visual*		Model	= it->second;
		Model->Spawn		();
		Pool.erase			(it);
		return				Model;
	} else {
		// 1. Search for already loaded model (reference, base model)
		dxRender_Visual* Base		= Instance_Find		(low_name);

		if (0==Base){
			// 2. If not found
			bAllowChildrenDuplicate	= FALSE;
			if (data)		Base = Instance_Load(low_name,data,TRUE);
            else			Base = Instance_Load(low_name,TRUE);
			bAllowChildrenDuplicate	= TRUE;

			if (!Base)	
				return 0;
		}
        // 3. If found - return (cloned) reference
        dxRender_Visual*		Model	= Instance_Duplicate(Base);
        Registry.insert		( std::make_pair(Model,low_name) );
        return				Model;
	}
}

dxRender_Visual* CModelPool::CreateChild(LPCSTR name, IReader* data)
{
	string256 low_name;		VERIFY	(xr_strlen(name)<256);
	xr_strcpy(low_name,name);	_strlwr	(low_name);
	if (strext(low_name))	*strext	(low_name) = 0;

	OPTICK_EVENT("Model:: CreateChild");

	// 1. Search for already loaded model
	dxRender_Visual* Base	= Instance_Find(low_name);
	if(0==Base)
	{
		if (data)	
			Base = Instance_Load	(low_name,data,FALSE);
		else		
			Base = Instance_Load	(low_name,FALSE);
		if (!Base)
		{
			Msg("Model is Corupted: %s", low_name);
			return 0;
		}
	}

    dxRender_Visual* Model	= bAllowChildrenDuplicate?Instance_Duplicate(Base):Base;
    return					Model;
}
 
extern BOOL g_bRendering;
void	CModelPool::DeleteInternal	(dxRender_Visual* &V, BOOL bDiscard)
{
	VERIFY					(!g_bRendering);
    if (!V)					return;

	OPTICK_EVENT("Model:: DeleteInternal");

	V->Depart				();
	if (bDiscard||bForceDiscard){
    	Discard	(V, TRUE); 
	}else{
		//
		REGISTRY_IT	it		= Registry.find	(V);
		if (it!=Registry.end())
		{
			// Registry entry found - move it to pool
			Pool.insert			(std::make_pair(it->second,V));
		} else {
			// Registry entry not-found - just special type of visual / particles / etc.
			xr_delete			(V);
		}
	}
	V	=	nullptr;
}

void CModelPool::DeleteDeffered(dxRender_Visual* &V)
{
	if (nullptr==V)		return;

	std::lock_guard guard(deffered_del_lock);
 	ModelsToDeleteDeffer.insert(V);
	V = nullptr;
}

void CModelPool::Delete(dxRender_Visual* &V, BOOL bDiscard)
{
	if (nullptr==V)
		return;

	if (g_bRendering)
	{
		VERIFY(!bDiscard);
		ModelsToDelete.push_back(V);
	} 
	else
	{
		DeleteInternal(V,bDiscard);
	}

	V =	nullptr;
}

void CModelPool::DeleteQueue()
{
	for (u32 it = 0; it < ModelsToDelete.size(); it++)
		DeleteInternal(ModelsToDelete[it]);
	ModelsToDelete.clear();
}

void CModelPool::DeleteQueuedDeffer()
{
	std::lock_guard guard(deffered_del_lock);

	for (dxRender_Visual* Vis : ModelsToDeleteDeffer)
		DeleteInternal(Vis);

	ModelsToDeleteDeffer.clear();
}

void CModelPool::Discard(dxRender_Visual*& V, BOOL b_complete)
{
	//
	REGISTRY_IT	it = Registry.find(V);
	if (it != Registry.end())
	{
		// Base
		const shared_str& name = it->second;
		xr_vector<ModelDef>::iterator I   = Models.begin();
		xr_vector<ModelDef>::iterator I_e = Models.end();

		for (; I != I_e; ++I)
		{
			if (I->name == name)
			{
				if (b_complete || strchr(*name, '#'))
				{
					VERIFY(I->refs > 0);
					I->refs--;
					if (0 == I->refs)
					{
						bForceDiscard = TRUE;
						I->model->Release();
						xr_delete(I->model);
						Models.erase(I);
						bForceDiscard = FALSE;
					}
					break;
				}
				else {
					if (I->refs > 0)
						I->refs--;
					break;
				}
			}
		}
		// Registry
		xr_delete(V);
		Registry.erase(it);
	}
	else
	{
		// Registry entry not-found - just special type of visual / particles / etc.
		xr_delete(V);
	}

	V = nullptr;
}

void CModelPool::Prefetch()
{
}

void CModelPool::ClearPool( BOOL b_complete)
{
	POOL_IT	_I			=	Pool.begin();
	POOL_IT	_E			=	Pool.end();
	for (;_I!=_E;_I++)	{
		Discard	(_I->second, b_complete)	;
	}
	Pool.clear			();
}

dxRender_Visual* CModelPool::CreatePE	(PS::CPEDef* source)
{
	PS::CParticleEffect* V	= (PS::CParticleEffect*)Instance_Create(MT_PARTICLE_EFFECT);
	V->Compile		(source);
	return V;
}

dxRender_Visual* CModelPool::CreatePG	(PS::CPGDef* source)
{
	PS::CParticleGroup* V	= (PS::CParticleGroup*)Instance_Create(MT_PARTICLE_GROUP);
	V->Compile		(source);
	return V;
}
