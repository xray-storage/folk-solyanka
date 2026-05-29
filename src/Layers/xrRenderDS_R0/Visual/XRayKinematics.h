#pragma once
#include "XRayFHierrarhyVisual.h"

class CDS0_SkeletonX;

class CDS0_Kinematics : public CDS0_FHierrarhyVisual, public IKinematics
{
public:
	void CLBone(const CBoneData* bd, CBoneInstance& bi, const Fmatrix* parent, u8 mask_channel = (1 << 0));
	virtual CBoneData* CreateBoneData(u16 ID) { return new CBoneData(ID); }
	virtual void BuildBoneMatrix(const CBoneData* bd, CBoneInstance& bi, const Fmatrix* parent, u8 mask_channel = (1 << 0));
	void BoneChain_Calculate(const CBoneData* bd, CBoneInstance& bi, u8 channel_mask, bool ignore_callbacks);
	CDS0_SkeletonX* LL_GetChild(u32 idx);
	virtual void OnCalculateBones();
	void LL_Validate();
	CBoneData* LL_GetBoneData(u16 bone_id)
	{
		u32 sz = sizeof(vecBones);
		u32 sz1 = sizeof(((*bones)[bone_id])->children);
		CBoneData* bd = ((*bones)[bone_id]);
		return bd;
	}

	Flags64						visimask; 
	IC void Visibility_Invalidate() { Update_Visibility = TRUE; };
	void Visibility_Update();
	virtual void IBoneInstances_Create();
	virtual void IBoneInstances_Destroy();
public:
	virtual shared_str getDebugName() override;
	virtual ~CDS0_Kinematics();
	CDS0_Kinematics();
	virtual void Bone_Calculate(CBoneData* bd, Fmatrix* parent);

	virtual void Bone_GetAnimPos(Fmatrix& pos, u16 id, u8 channel_mask, bool ignore_callbacks);

	virtual bool PickBone(const Fmatrix& parent_xform, pick_result& r, float dist, const Fvector& start, const Fvector& dir, u16 bone_id);
	virtual void EnumBoneVertices(SEnumVerticesCallback& C, u16 bone_id);

	// Low level interface
	virtual u16 LL_BoneID(LPCSTR B) override;
	virtual u16 LL_BoneID(const shared_str& B) override;
	virtual LPCSTR LL_BoneName_dbg(u16 ID) override;

	virtual CInifile* LL_UserData() override
	{ return pUserData; }
	virtual accel* LL_Bones()  override
	{ return bone_map_N; }

	virtual CBoneInstance& LL_GetBoneInstance(u16 bone_id) override
	{
		VERIFY(bone_id < LL_BoneCount());
		VERIFY(bone_instances);
		return bone_instances[bone_id];
	}

	virtual CBoneData& LL_GetData(u16 bone_id) override
	{
		VERIFY(bone_id < LL_BoneCount());
		VERIFY(bones);
		CBoneData& bd = *((*bones)[bone_id]);
		return bd;
	}

	virtual const IBoneData& GetBoneData(u16 bone_id) const override
	{
		VERIFY(bone_id < LL_BoneCount());
		VERIFY(bones);
		CBoneData& bd = *((*bones)[bone_id]);
		return bd;
	}

	virtual u16 LL_BoneCount() const override { return u16(bones->size()); }

public:
	u16     LL_VisibleBoneCount() { u64 F = visimask.flags & ((u64(1) << u64(LL_BoneCount())) - 1); return (u16)btwCount1(F); }
	const	CBoneInstance& LL_GetBoneInstance(u16 bone_id) const { VERIFY(bone_id < LL_BoneCount()); VERIFY(bone_instances); return bone_instances[bone_id]; }

	virtual  Fmatrix& LL_GetTransform(u16 bone_id) { return LL_GetBoneInstance(bone_id).mTransform; }
	virtual const Fmatrix& LL_GetTransform(u16 bone_id) const { return LL_GetBoneInstance(bone_id).mTransform; }
	virtual   Fmatrix& LL_GetTransform_R(u16 bone_id) { return LL_GetBoneInstance(bone_id).mRenderTransform; } // rendering only

	virtual Fobb& LL_GetBox(u16 bone_id)
	{
		VERIFY(bone_id < LL_BoneCount());
		return (*bones)[bone_id]->obb;
	}
	virtual const Fbox& GetBox() const { return Vis.box; }

	virtual void LL_GetBindTransform(xr_vector<Fmatrix>& matrices);
	virtual int  LL_GetBoneGroups(xr_vector<xr_vector<u16>>& groups);

	virtual u16  LL_GetBoneRoot() { return iRoot; }
	virtual void LL_SetBoneRoot(u16 bone_id)
	{
		VERIFY(bone_id < LL_BoneCount());
		iRoot = bone_id;
	}

	BOOL LL_GetBoneVisible(u16 bone_id) { VERIFY(bone_id < LL_BoneCount()); return visimask.is(bone_id); }
	virtual void LL_SetBoneVisible(u16 bone_id, BOOL val, BOOL bRecursive);
	u64 LL_GetBonesVisible() { return visimask.flags; }
	void LL_SetBonesVisible(u64 mask);
	void LL_SetBonesVisibleAll() { visimask.set_all(); };

	virtual void				Release();
	
	// Main functionality
	xrCriticalSection csLocks;
	
	virtual void CalculateBones(BOOL bForceExact = FALSE); // Recalculate skeleton
	virtual void CalculateBones_Invalidate();
	virtual void Callback(UpdateCallback C, void* Param)
	{
		csLocks.lock();
		Update_Callback = C;
		Update_Callback_Param = Param;
		csLocks.unlock();
	}

	virtual void SetUpdateCallback(UpdateCallback pCallback) 
	{
		csLocks.lock();
		Update_Callback = pCallback;
		csLocks.unlock();
	}
	virtual void SetUpdateCallbackParam(void* pCallbackParam)
	{
		csLocks.lock();
		Update_Callback_Param = pCallbackParam;
		csLocks.unlock();
	}

	virtual UpdateCallback GetUpdateCallback() 
	{
		csLocks.lock();
		auto& O = Update_Callback;
		csLocks.unlock();
		return O;
	}
	virtual void* GetUpdateCallbackParam() 
	{
		csLocks.lock();
		auto& O = Update_Callback_Param;
		csLocks.unlock();
		return O;
	}
	virtual IKinematicsAnimated* dcast_PKinematicsAnimated() { return 0; }
	virtual IRenderVisual* dcast_RenderVisual() { return this; }
	virtual IKinematics* dcast_PKinematics() { return this; }
	 
	xrCriticalSection			UCalc_Mutex;
	xrCriticalSection			UCalc_Mutex2;

	void				_BCL	LL_GetBoneLocalPosition(u16 bone_id, Fvector& result)
	{
		{
			std::lock_guard g(UCalc_Mutex);
			result = LL_GetBoneInstance(bone_id).mTransform.c;
		}
	}

	void				_BCL	LL_GetBoneLocalTransform(u16 bone_id, Fmatrix& result)
	{
		{
			std::lock_guard g(UCalc_Mutex);
			result = LL_GetBoneInstance(bone_id).mTransform;
		}
	}

	void				_BCL	LL_GetBoneWorldPosition(u16 bone_id, const Fmatrix& xform, Fvector& result)
	{
		LL_GetBoneLocalPosition(bone_id, result);
		xform.transform_tiny(result);
	}

	void				_BCL	LL_GetBoneWorldTransform(u16 bone_id, const Fmatrix& xform, Fmatrix& result)
	{
		LL_GetBoneLocalTransform(bone_id, result);
		result.mulA_43(xform);
	}

public:
	UpdateCallback Update_Callback;
	void* Update_Callback_Param;
	virtual void Load(const char* N, IReader* data, u32 dwFlags);
	virtual void Copy(CDS0_RenderVisual* from);
	virtual void Spawn();
	virtual void Depart();
public:
	CDS0_RenderVisual* m_lod;

	CBoneInstance* bone_instances; // bone instances
protected:
	//SkeletonWMVec				wallmarks;
	u32 wm_frame;

	xr_vector<CDS0_RenderVisual*> children_invisible;

	// Globals
	CInifile* pUserData;
	vecBones* bones;			   // all bones	(shared)
	u16 iRoot;					   // Root bone index

	// Fast search
	accel* bone_map_N; // bones  associations	(shared)	- sorted by name
	accel* bone_map_P; // bones  associations	(shared)	- sorted by name-pointer

	BOOL Update_Visibility;
	u32 UCalc_Time;
	s32 UCalc_Visibox;


private:
	bool m_is_original_lod;
};