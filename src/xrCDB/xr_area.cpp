#include "stdafx.h"
//#include "igame_level.h"
#pragma warning(disable: 4995)

#include "xr_area.h"
#include "../xrengine/xr_object.h"
#include "../xrengine/xrLevel.h"
#include "../xrengine/xr_collide_form.h"
//#include "../xrsound/sound.h"
//#include "x_ray.h"
//#include "GameFont.h"


using namespace	collide;



//----------------------------------------------------------------------
// Class	: CObjectSpace
// Purpose	: stores space slots
//----------------------------------------------------------------------
CObjectSpace::CObjectSpace	( ) 
{
	m_BoundingVolume.invalidate	();
}
//----------------------------------------------------------------------
CObjectSpace::~CObjectSpace	( )
{
}
//----------------------------------------------------------------------

//----------------------------------------------------------------------
int CObjectSpace::GetNearest		( xr_vector<ISpatialShared>& q_spatial, xr_vector<CObject*>&	q_nearest, const Fvector &point, float range, CObject* ignore_object )
{
	q_spatial.clear		( );
	q_nearest.clear		( );

	Fsphere				Q;	Q.set	(point,range);
	Fvector				B;	B.set	(range,range,range);
	g_SpatialSpace->q_box(q_spatial,0,STYPE_COLLIDEABLE,point,B);

	// Iterate
 	for (auto& SP : q_spatial)	
	{
		CObject* O				= SP->dcast_CObject		();
		if (0==O)				continue;
		if (O==ignore_object)	continue;

		Fsphere mS				= { O->SpatialComponent->spatial.sphere.P, O->SpatialComponent->spatial.sphere.R	};
		if (Q.intersect(mS))	
			q_nearest.push_back(O);
	}

	return q_nearest.size();
}

//----------------------------------------------------------------------
int   CObjectSpace::GetNearest( xr_vector<CObject*>&	q_nearest, ICollisionForm* obj, float range)
{
	CObject*	O		= obj->Owner	();
	return				GetNearest( q_nearest, O->SpatialComponent->spatial.sphere.P, range + O->SpatialComponent->spatial.sphere.R, O );
}

//----------------------------------------------------------------------
void CObjectSpace::Load	( CDB::build_callback build_callback, bool use_cdb_tree)
{
	Load("$level$","level.cform", build_callback, use_cdb_tree);
}

void	CObjectSpace::Load(  LPCSTR path, LPCSTR fname, CDB::build_callback build_callback, bool use_cdb_tree)
{
	IReader *F					= FS.r_open	(path, fname);
	R_ASSERT					(F);
	Load( F, build_callback, use_cdb_tree);
}

void	CObjectSpace::Load(  IReader* F, CDB::build_callback build_callback, bool use_cdb_tree  )
{
	hdrCFORM					H;
	F->r						(&H,sizeof(hdrCFORM));
	Fvector*	verts			= (Fvector*)F->pointer();
	CDB::TRI*	tris			= (CDB::TRI*)(verts+H.vertcount);
	Create						( verts, tris, H, build_callback, use_cdb_tree );
	FS.r_close					(F);
}

 
void CObjectSpace::Create(Fvector* verts, CDB::TRI* tris, const hdrCFORM& H, CDB::build_callback build_callback, bool LoadCDBTREE)
{
	R_ASSERT(CFORM_CURRENT_VERSION == H.version);

	if (LoadCDBTREE)
	{
 		string_path file_tree;
		sprintf_s(file_tree, "%slevel.cdbtree", FS.get_path("$level$")->m_Path);
	
		if (FS.exist(file_tree))
		{
			Static.build_internal_load(file_tree, verts, H.vertcount, tris, H.facecount, build_callback);
		}
		else
		{
			Static.build(verts, H.vertcount, tris, H.facecount, build_callback);
 	
			if (strstr(Core.Params, "--cdbtree"))
				Static.BuildCDBTREE_FILE(file_tree);
		}
	}
	else
	{
		Msg("Default Build");
		Static.build(verts, H.vertcount, tris, H.facecount, build_callback);
	}

	m_BoundingVolume.set(H.aabb);
	g_SpatialSpace->initialize(m_BoundingVolume);
	g_SpatialSpacePhysic->initialize(m_BoundingVolume);
}
