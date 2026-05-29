#pragma once
#include "Animation.h"
#include "XRayKinematics.h"

//*** Bone Instance *******************************************************************************
#pragma pack(push,8)
class CBlendInstance	// Bone Instance Blend List (per-bone data)
{
public:
	typedef svector<CBlend*, MAX_BLENDED>	BlendSVec;
	typedef BlendSVec::iterator				BlendSVecIt;
	typedef BlendSVec::const_iterator		BlendSVecCIt;
private:
	BlendSVec			Blend;
public:
 
	// methods
	IC	BlendSVec& blend_vector() { return Blend; }
	void				construct();
	void				blend_add(CBlend* H);
	void				blend_remove(CBlend* H);

	size_t					mem_usage()
	{
		size_t sz = sizeof(*this);
		for (BlendSVecIt it = Blend.begin(); it != Blend.end(); it++)
			sz += (*it)->mem_usage();
		return			sz;
	}
};
#pragma pack(pop)

class CDS0_KinematicsAnimated:
	public CDS0_Kinematics,
	public IKinematicsAnimated
{
	typedef CDS0_Kinematics						inherited;
	friend class								CBoneData;
	friend class								CMotionDef;
	friend class								CSkeletonX;
private:
	// Motion control
	void						Bone_Motion_Start(CBoneData* bd, CBlend* handle);	// with recursion
	void						Bone_Motion_Stop(CBoneData* bd, CBlend* handle);	// with recursion

	void						Bone_Motion_Start_IM(CBoneData* bd, CBlend* handle);
	void						Bone_Motion_Stop_IM(CBoneData* bd, CBlend* handle);
private:

	void						LL_BuldBoneMatrixDequatize(const CBoneData* bd, u8 channel_mask, SKeyTable& keys);
	void						LL_BoneMatrixBuild(CBoneInstance& bi, const Fmatrix* parent, const SKeyTable& keys);
	virtual	void				BuildBoneMatrix(const CBoneData* bd, CBoneInstance& bi, const Fmatrix* parent, u8 mask_channel = (1 << 0));
public:

	virtual void				OnCalculateBones();
	LPCSTR						LL_MotionDefName_dbg(MotionID ID) override;	// se7kills возращаем дебаг имя

private:
 
	u32											Update_LastTime;

	CBlendInstance* blend_instances;

	struct SMotionsSlot {
		shared_motions							motions;
		BoneMotionsVec							bone_motions;
	};
	
	using MotionsSlotVec = xr_vector<SMotionsSlot>;
	using MotionsSlotVecIt = MotionsSlotVec::iterator;
	
	MotionsSlotVec								m_Motions;

	CPartition* m_Partition;

	IBlendDestroyCallback* m_blend_destroy_callback;
	IUpdateTracksCallback* m_update_tracks_callback;
	// Blending
	svector<CBlend, MAX_BLENDED_POOL>			blend_pool;
	BlendSVec									blend_cycles[MAX_PARTS];
	BlendSVec									blend_fx;
	animation::channels							channels;
protected:
	// internal functions
	virtual void				IBoneInstances_Create();
	virtual void				IBoneInstances_Destroy();

	void						IBlend_Startup();
	void						ChannelFactorsStartup();
	CBlend*						IBlend_Create();

private:
	void						IBlendSetup(CBlend& B, u16 part, u8 channel, MotionID motion_ID, BOOL  bMixing, float blendAccrue, float blendFalloff, float Speed, BOOL noloop, PlayCallback Callback, LPVOID CallbackParam);
	void						IFXBlendSetup(CBlend& B, MotionID motion_ID, float blendAccrue, float blendFalloff, float Power, float Speed, u16 bone);
 
public:

	u32							LL_PartBlendsCount(u32 bone_part_id);
	CBlend* LL_PartBlend(u32 bone_part_id, u32 n);
	void						LL_IterateBlends(IterateBlendsCallback& callback);

	void						SetUpdateTracksCalback(IUpdateTracksCallback* callback) override;
	IUpdateTracksCallback*		GetUpdateTracksCalback()								override  { return m_update_tracks_callback; }

	u16							LL_MotionsSlotCount() { return (u16)m_Motions.size(); }
	const shared_motions& LL_MotionsSlot(u16 idx) { return m_Motions[idx].motions; }

	IC CMotionDef*					LL_GetMotionDef(MotionID id)  override { return m_Motions[id.slot].motions.motion_def(id.idx); }
	IC CMotion*						LL_GetRootMotion(MotionID id)  override  { return &m_Motions[id.slot].bone_motions[iRoot]->at(id.idx); }
	IC CMotion*						LL_GetMotion(MotionID id, u16 bone_id) override  { return &m_Motions[id.slot].bone_motions[bone_id]->at(id.idx); }

	virtual IBlendDestroyCallback* GetBlendDestroyCallback() override;
	virtual void					SetBlendDestroyCallback(IBlendDestroyCallback* cb) override;

	// Low level interface
	MotionID					LL_MotionID(LPCSTR B) override;
	u16							LL_PartID(LPCSTR B) override;

	CBlend*						LL_PlayFX(u16 bone, MotionID motion, float blendAccrue, float blendFalloff, float Speed, float Power);
	CBlend*						LL_PlayCycle(u16 partition, MotionID motion, BOOL  bMixing, float blendAccrue, float blendFalloff, 
		float Speed, BOOL noloop, PlayCallback Callback, LPVOID CallbackParam, u8 channel = 0) override;
	CBlend*						LL_PlayCycle(u16 partition, MotionID motion, BOOL bMixIn, PlayCallback Callback, LPVOID CallbackParam, u8 channel = 0) override;
	void						LL_FadeCycle(u16 partition, float	falloff, u8 mask_channel = (1 << 0));
	void						LL_CloseCycle(u16 partition, u8 mask_channel = (1 << 0));
	void						LL_SetChannelFactor(u16 channel, float factor);
	CBlendInstance&				LL_GetBlendInstance(u16 bone_id) { VERIFY(bone_id < LL_BoneCount()); return blend_instances[bone_id]; }

	// Main functionality
	void						UpdateTracks();								// Update motions
	void LoadOmf(const char* path, const char* name);
	void						LL_UpdateTracks(float dt, bool b_force, bool leave_blends);						// Update motions
	void						LL_UpdateFxTracks(float dt);
	void						DestroyCycle(CBlend& B);

	// cycles
	MotionID					ID_Cycle(LPCSTR  N) override;
	MotionID					ID_Cycle_Safe(LPCSTR  N) override;
	MotionID					ID_Cycle(shared_str  N) override;
	MotionID					ID_Cycle_Safe(shared_str  N) override;
	CBlend*						PlayCycle(LPCSTR  N, BOOL bMixIn = TRUE, PlayCallback Callback = 0, LPVOID CallbackParam = 0, u8 channel = 0) override;
	CBlend*						PlayCycle(MotionID M, BOOL bMixIn = TRUE, PlayCallback Callback = 0, LPVOID CallbackParam = 0, u8 channel = 0) override;
	CBlend*						PlayCycle(u16 partition, MotionID M, BOOL bMixIn = TRUE, PlayCallback Callback = 0, LPVOID CallbackParam = 0, u8 channel = 0) override;
	
	// fx'es
	MotionID					ID_FX(LPCSTR  N) override;
	MotionID					ID_FX_Safe(LPCSTR  N) override;
	CBlend* PlayFX(LPCSTR  N, float power_scale) override;
	CBlend* PlayFX(MotionID M, float power_scale) override;

 	const CPartition& partitions()  const  override { return *m_Partition; };

	// General "Visual" stuff
	virtual void				Copy(CDS0_RenderVisual* pFrom) override;
	virtual void				Load(const char* N, IReader* data, u32 dwFlags) override;
	virtual void				Spawn() override;
	virtual	IKinematicsAnimated* dcast_PKinematicsAnimated() override { return this; }
	virtual IRenderVisual* _BCL	dcast_RenderVisual() override  { return this; }
	virtual IKinematics* _BCL 	dcast_PKinematics() override { return this; }
 
	IC	const BlendSVec& blend_cycle(const size_t& bone_part_id) const
	{
		VERIFY(bone_part_id < MAX_PARTS);
		return					(blend_cycles[bone_part_id]);
	}

	virtual float				get_animation_length(MotionID motion_ID);
	virtual bool				get_animation_valid(MotionID motion_ID);
	virtual int					get_animation_size(int slot);

 	virtual CBlend* PlayFX_Safe(LPCSTR	 N, float power_scale) { return nullptr; };


public : // constructor

	virtual						~CDS0_KinematicsAnimated();
	CDS0_KinematicsAnimated();
};