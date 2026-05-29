#pragma once

#include "../xrCore/xrPool.h"
#include "xr_collide_defs.h"

#pragma pack(push,4)

/*
Requirements:
0. Generic
	* O(1) insertion
		- radius completely determines	"level"
		- position completely detemines "node"
	* O(1) removal
	*
1. Rendering
	* Should live inside spatial DB
	* Should have at least "bounding-sphere" or "bounding-box"
	* Should have pointer to "sector" it lives in
	* Approximate traversal order relative to point ("camera")
2. Spatial queries
	* Should live inside spatial DB
	* Should have at least "bounding-sphere" or "bounding-box"
*/

const float						c_spatial_min = 8.f;
//////////////////////////////////////////////////////////////////////////
enum
{
	STYPE_RENDERABLE = (1 << 0),
	STYPE_LIGHTSOURCE = (1 << 1),
	STYPE_COLLIDEABLE = (1 << 2),
	STYPE_VISIBLEFORAI = (1 << 3),
	STYPE_REACTTOSOUND = (1 << 4),
	STYPE_PHYSIC = (1 << 5),
	STYPE_OBSTACLE = (1 << 6),
	STYPE_SHAPE = (1 << 7),
	STYPE_LIGHTSOURCEHEMI = (1 << 8),

	STYPE_RENDERABLESHADOW = (1 << 9),
	STYPE_PARTICLE = (1 << 10),

	STYPEFLAG_INVALIDSECTOR = (1 << 16)
};
namespace Feel { class Sound; }

class 				ISpatial_NODE;
class 				IRender_Sector;
class 				ISpatial_DB;


class 				IRenderable;
class 				IRender_Light;
class				CPHObject;
class				CGlow;


class				ISpatialOwner;

class XRCDB_API				ISpatial   : public std::enable_shared_from_this<ISpatial>
{

private:
	ISpatialOwner* RawOwner = nullptr;

public:
	IC bool spatial_inside()
	{
		float dr = -(-spatial.node_radius + spatial.sphere.R);
		if (spatial.sphere.P.x < spatial.node_center.x - dr) return false;
		if (spatial.sphere.P.x > spatial.node_center.x + dr) return false;
		if (spatial.sphere.P.y < spatial.node_center.y - dr) return false;
		if (spatial.sphere.P.y > spatial.node_center.y + dr) return false;
		if (spatial.sphere.P.z < spatial.node_center.z - dr) return false;
		if (spatial.sphere.P.z > spatial.node_center.z + dr) return false;
		return true;
	}
	IC bool verify_sp(Fvector& node_center, float node_radius)
	{
		float dr = -(-node_radius + spatial.sphere.R);
		if (spatial.sphere.P.x < node_center.x - dr) return false;
		if (spatial.sphere.P.x > node_center.x + dr) return false;
		if (spatial.sphere.P.y < node_center.y - dr) return false;
		if (spatial.sphere.P.y > node_center.y + dr) return false;
		if (spatial.sphere.P.z < node_center.z - dr) return false;
		if (spatial.sphere.P.z > node_center.z + dr) return false;
		return true;
	}

public:
	friend class ISpatialOwner;

	struct	SpatialData
	{
		u32						type = 0;
		Fsphere					sphere;
		Fvector					node_center;	// Cached node center for TBV optimization
		float					node_radius;	// Cached node bounds for TBV optimization

		float ssa_dyn_factor	= 0.002f;
		float ssa_d_cam			= 220.f;
		bool					hud_spatial;


		// Cached parent node for "empty-members" optimization
		ISpatial_NODE* node_ptr;		
		IRender_Sector* sector;

		// allow different spaces
		ISpatial_DB* space;			
	}							spatial;

public:
 	void						spatial_updatesector_internal();

public:
	virtual		void			Register();
	virtual		void			Unregister();
	virtual		void			Move();
 
	ICF			void			spatial_updatesector()
	{
		if (0 == (spatial.type & STYPEFLAG_INVALIDSECTOR))	return;

		spatial_updatesector_internal();
	};
 
	CObject* dcast_CObject();
	Feel::Sound* dcast_FeelSound();
	IRenderable* dcast_Renderable();
	IRender_Light* dcast_Light();
	CPHObject* dcast_CPHObject();
	CGlow* dcast_CGlow();

	ISpatial(ISpatial_DB* space, ISpatialOwner* owner) : RawOwner(owner)
	{
		spatial.sphere.P.set(0, 0, 0);
		spatial.sphere.R = 0;
		spatial.node_center.set(0, 0, 0);
		spatial.node_radius = 0;
		spatial.node_ptr = NULL;
		spatial.sector = NULL;
		spatial.space = space;
	}

	virtual ~ISpatial(void)
	{
		Unregister();
	}

	void ISpatial::OwnerReset(ISpatialOwner* ptr)
	{
		RawOwner = ptr;
	}
};

using ISpatialShared = std::shared_ptr<ISpatial>;

class ISpatialOwner
{
public:
	ISpatialShared SpatialComponent;

	virtual void spatial_create(ISpatial_DB* db, ISpatialOwner* owner, u32 type) { SpatialComponent = std::make_shared<ISpatial>(db, owner); SpatialComponent->spatial.type = type; }
	virtual void spatial_register() { SpatialComponent->Register(); };
	virtual void spatial_unregister() { SpatialComponent->Unregister(); };

	virtual void	spatial_move() { SpatialComponent->Move(); };
	virtual Fvector	spatial_sector_point() { return SpatialComponent->spatial.sphere.P; }


	virtual CObject* dcast_CObject() { return nullptr; };
	virtual Feel::Sound* dcast_FeelSound() { return nullptr; };
	virtual IRenderable* dcast_Renderable() { return nullptr; };
	virtual IRender_Light* dcast_Light() { return nullptr; };
	virtual CPHObject* dcast_CPHObject() { return nullptr; };
	virtual CGlow* dcast_CGlow() { return nullptr; };

	virtual ~ISpatialOwner() { SpatialComponent->OwnerReset(nullptr); }
};

//////////////////////////////////////////////////////////////////////////
//class ISpatial_NODE;
struct 	ISpatial_NODE
{
public:
	// children nodes
	ISpatial_NODE* children[8]
	{
		nullptr,
		nullptr,
		nullptr,
		nullptr,
		nullptr,
		nullptr,
		nullptr,
		nullptr,
	};

	// children nodes
	xr_vector<ISpatialShared>		items;				// own items
	u32 childs_size = u32(0);
	ISpatial_NODE* parent = nullptr;					// parent node for "empty-members" optimization


	u32 octant_in_parent = u32(-1);
	ISpatial_NODE(ISpatial_NODE* _parent, u32 octant) : parent(_parent), octant_in_parent(octant)
	{
		if (_parent)
			_parent->childs_size++;

		items.reserve(64);
	}
	~ISpatial_NODE()
	{
		if (parent)
			parent->childs_size--;
	}

	IC void _insert(ISpatialShared S)
	{
		S->spatial.node_ptr = this;
		items.push_back(S);
	}

	IC void _remove(ISpatialShared S)
	{
		S->spatial.node_ptr = nullptr;

		for (size_t i = 0; i < items.size(); ++i)
		{
			if (items[i] == S)
			{
				if (i != items.size() - 1)
					items[i] = items.back();
				items.pop_back();
				break;
			}
		}
	}

	IC bool _empty() const
	{
		return !!(items.empty() && childs_size == 0U);
	}
};
////////////

#	define DLL_API

//////////////////////////////////////////////////////////////////////////
class XRCDB_API	ISpatial_DB
{
private:
	xr_vector<ISpatial_NODE*>		nodes;

public:
	xrSRWLock						db_lock;

	ISpatial_NODE*					m_root				= nullptr;
	ISpatialShared					rt_insert_object	=  nullptr;

	Fvector							m_center			= zero_vel;
	float							m_bounds			= 0.0f;
 
private:
	IC u32							_octant(u32 x, u32 y, u32 z) { return z * 4 + y * 2 + x; }
	IC u32							_octant(Fvector& base, Fvector& rel)
	{
		u32 o = 0;
		if (rel.x > base.x) o += 1;
		if (rel.y > base.y) o += 2;
		if (rel.z > base.z) o += 4;
		return	o;
	}

	IC ISpatial_NODE* _node_create(ISpatial_NODE* parent = nullptr, u32 octant = u32(-1))
	{
		return nodes.emplace_back(new ISpatial_NODE(parent, octant));
	}

	IC void _node_destroy(ISpatial_NODE*& P)
	{
		if (P)
		{
			auto it = std::find(nodes.begin(), nodes.end(), P);

			if (it != nodes.end())
				nodes.erase(it);

			xr_delete(P);
		}
	}


	// construction data-base
	void							db_insert(ISpatialShared S, ISpatial_NODE* N, Fvector& n_center, float n_radius);
	void							db_remove(ISpatial_NODE* N, ISpatial_NODE* N_sub);
public:
	~ISpatial_DB()
	{
		_node_destroy(m_root);
	}

	// managing
	void							initialize(Fbox& BB);
	void							insert(ISpatialShared S);
	void							remove(ISpatialShared S);
 
public:
	enum
	{
		O_ONLYFIRST = (1 << 0),
		O_ONLYNEAREST = (1 << 1),
		O_ORDERED = (1 << 2),
		O_force_u32 = u32(-1)
	};

	// query
	void							q_ray(xr_vector<ISpatialShared>& R, u32 _o, u32 _mask_and, const Fvector& _start, const Fvector& _dir, float _range);
	void							q_box(xr_vector<ISpatialShared>& R, u32 _o, u32 _mask_or, const Fvector& _center, const Fvector& _size);
	void							q_sphere(xr_vector<ISpatialShared>& R, u32 _o, u32 _mask_or, const Fvector& _center, const float _radius);
	void							q_frustum(xr_vector<ISpatialShared>& R, u32 _o, u32 _mask_or, const CFrustum& _frustum);
};

XRCDB_API extern ISpatial_DB* g_SpatialSpace;
XRCDB_API extern ISpatial_DB* g_SpatialSpacePhysic;

#pragma pack(pop)
