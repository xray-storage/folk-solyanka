#pragma once

#include "pure.h"
#include "../xrcore/ftimer.h"
#include "stats.h"

ENGINE_API extern float VIEWPORT_NEAR;
ENGINE_API extern float VIEWPORT_NEAR_HUD;

ENGINE_API extern int OnImguiSecondRender;
ENGINE_API extern int CurrentEditing;

ENGINE_API extern int NeedSetFont;

#define DEVICE_RESET_PRECACHE_FRAME_COUNT 10

#include "../Include/xrRender/FactoryPtr.h"
#include "../Include/xrRender/RenderDeviceRender.h"
#include "D3Dcommon.h"


#include "EngineThreading.h"

class engine_impl;

#pragma pack(push,4)
enum class APILevel
{
	DX9,
	DX11
};
 
class IRenderDevice
{
protected:

public:
	float		RenderScale = 1;

	virtual		CStatsPhysics*	_BCL		StatPhysics		()							= 0;

 

	virtual				bool				InitRenderDevice(HWND& hwnd, APILevel API) = 0;
	virtual				void				DestroyRenderDevice() = 0;

	virtual				void*				GetRenderDevice() = 0;
	virtual				void*				GetRenderContext() = 0;
	virtual				void*				GetRenderTexture() = 0;
	virtual				void*				GetDepthTexture() = 0;
	virtual				void*				GetSwapchainTexture() = 0;

	virtual				void*				GetSwapchain() = 0;
	virtual				u32					GetSwapchainWidth() = 0;
	virtual				u32					GetSwapchainHeight() = 0;

	virtual				void				ResizeWindow(u32 width, u32 height) = 0;
	virtual				D3D_FEATURE_LEVEL	GetFeatureLevel() = 0;
  
};

enum class EditorStage
{
    None,
    Light,
    Full,

    Count,
};
 
extern ENGINE_API EditorStage imgui_stage ;
 
class ENGINE_API CRenderDeviceData
{

public:
	u32										TargetWidth;
	u32										TargetHeight;
	float									HalfTargetWidth, HalfTargetHeight;
  
 	u32										dwWidth;
	u32										dwHeight;
	
	u32										dwPrecacheFrame;

	BOOL									b_isLoadTextures;
	BOOL									b_is_Ready;
	std::atomic<bool>						b_is_Active;

	class ENGINE_API CSecondVPParams //--#SM+#-- +SecondVP+
	{
		bool isActive; // Oeaa aeoeaaoee ?aiaa?a ai aoi?ie au?ii?o
		u8 frameDelay;  // Ia eaeii eaa?a n iiiaioa i?ioeiai ?aiaa?a ai aoi?ie au?ii?o iu ia?i?i iiaue
		//(ia ii?ao auou iaiuoa 2 - ea?aue aoi?ie eaa?, ?ai aieuoa oai aieaa ieceee FPS ai aoi?ii au?ii?oa)

	public:
		bool isCamReady; // Oeaa aioiaiinoe eaia?u (FOV, iiceoey, e o.i) e ?aiaa?o aoi?iai au?ii?oa

		IC bool IsSVPActive() { return isActive; }
		void	SetSVPActive(bool bState);
		bool    IsSVPFrame() { return false; };

		IC u8 GetSVPFrameDelay() { return frameDelay; }
		void  SetSVPFrameDelay(u8 iDelay)
		{
			frameDelay = iDelay;
			clamp<u8>(frameDelay, 2, u8(-1));
		}
	};

	CSecondVPParams m_SecondViewport;

public:

		// Engine flow-control
	u32										dwFrame;
									
	float									fTimeDelta;
	float									fTimeGlobal;
	u32										dwTimeDelta;
	u32										dwTimeGlobal;
	u32										dwTimeContinual;
	u64										dwTimeGlobalTick;


	Fvector									vCameraPosition;
	Fvector									vCameraDirection;
	Fvector									vCameraTop;
	Fvector									vCameraRight;

	// View 
	Fmatrix									mView;
	Fmatrix									mProject;
	Fmatrix									mFullTransform;

	Fmatrix									mView_old;
	Fmatrix									mProject_old;
	Fmatrix									mFullTransform_old;


	// View HUD
	Fmatrix									mView_hud;
	Fmatrix									mProject_hud;
	Fmatrix									mFullTransform_hud;

	Fmatrix									mView_hud_old;
	Fmatrix									mProject_hud_old;
	Fmatrix									mFullTransform_hud_old;

	// Copies of corresponding members. Used for synchronization.
	Fvector									vCameraPosition_saved;
    
	Fvector									vCameraDirection_saved;
	Fvector									vCameraRight_saved;
	Fvector									vCameraTop_saved;

	Fmatrix									mView_saved;
	Fmatrix									mProject_saved;
	Fmatrix									mFullTransform_saved;

	float									fFOV;
	float									fASPECT;

	float									fViewportNear = 0.2f;
	float									fHUDViewportNear = 0.01f;

protected:

	u32										Timer_MM_Delta;
	CTimer_paused							Timer;
	CTimer_paused							TimerGlobal;
public:

// Registrators
	CRegistrator	<pureRender			>			seqRender;
	CRegistrator	<pureAppActivate	>			seqAppActivate;
	CRegistrator	<pureAppDeactivate	>			seqAppDeactivate;
	CRegistrator	<pureAppStart		>			seqAppStart;
	CRegistrator	<pureAppEnd			>			seqAppEnd;
	CRegistrator	<pureFrame			>			seqFrame;
	CRegistrator	<pureScreenResolutionChanged>	seqResolutionChanged;
 
	concurrency::task_group							details_tasks;
 	concurrency::task_group							secondary_tasks;

	shared_str		PhysicData;

	HWND									m_hWnd;
	
	
 	
// SSS Stuff
	Fmatrix mInvView;
	Fmatrix mInvProject;
	Fmatrix mInvProjectHud;
	Fmatrix mInvFullTransform;

	Fvector& hud_to_world(Fvector& v, const Fmatrix& p)
	{
		mView.transform_tiny(v);
		p.transform_tiny(v);

		v.z -= fViewportNear;

		mInvProject.transform_tiny(v);
		mInvView.transform_tiny(v);

		return v;
	}

	Fvector& hud_to_world(Fvector& v)
	{
		return hud_to_world(v, mProject_hud);
	}

	Fvector& hud_to_world_dir(Fvector& v, const Fmatrix& p)
	{
		mView.transform_dir(v);
		p.transform_dir(v);

		mInvProject.transform_dir(v);
		mInvView.transform_dir(v);

		return v;
	}

	Fvector& hud_to_world_dir(Fvector& v)
	{
		return hud_to_world_dir(v, mProject_hud);
	}

	Fmatrix& hud_to_world(Fmatrix& m, const Fmatrix& p)
	{
		hud_to_world(m.c, p);
		hud_to_world_dir(m.i, p).normalize();
		hud_to_world_dir(m.j, p).normalize();
		hud_to_world_dir(m.k, p).normalize();
		return m;
	}

	Fmatrix& hud_to_world(Fmatrix& m)
	{
		return hud_to_world(m, mProject_hud);
	}

	Fvector& world_to_hud(Fvector& v, const Fmatrix& p)
	{
		mInvView.transform_tiny(v);
		mInvProject.transform_tiny(v);

		v.z += fViewportNear;

		p.transform_tiny(v);
		mView.transform_tiny(v);
		return v;
	}

	Fvector& world_to_hud(Fvector& v)
	{
		return world_to_hud(v, mProject_hud);
	}

	Fvector& world_to_hud_dir(Fvector& v, const Fmatrix& p)
	{
		mInvView.transform_dir(v);
		mInvProject.transform_dir(v);

		p.transform_dir(v);
		mView.transform_dir(v);

		return v;
	}

	Fvector& world_to_hud_dir(Fvector& v)
	{
		return world_to_hud_dir(v, mProject_hud);
	}

	Fmatrix& world_to_hud(Fmatrix& m, const Fmatrix& p)
	{
		world_to_hud(m.c, p);
		world_to_hud_dir(m.i, p).normalize();
		world_to_hud_dir(m.j, p).normalize();
		world_to_hud_dir(m.k, p).normalize();
		return m;
	}

	Fmatrix& world_to_hud(Fmatrix& m)
	{
		return world_to_hud(m, mProject_hud);
	}

};

class	ENGINE_API CRenderDeviceBase :
	public IRenderDevice,
	public CRenderDeviceData
{
public:
};

#pragma pack(pop)

// refs
class ENGINE_API CRenderDevice : public CRenderDeviceBase
{
	// Render Initialize:
public:
	APILevel			current_api;

	virtual				bool				InitRenderDevice(HWND& hwnd, APILevel API);
	virtual				void				DestroyRenderDevice() override;

	virtual				void*				GetRenderDevice() override;
	virtual				void*				GetRenderContext() override;
	virtual				void*				GetRenderTexture() override;
	virtual				void*				GetDepthTexture() override;
	virtual				void*				GetSwapchainTexture() override;

	virtual				void*				GetSwapchain() override;
	virtual				u32					GetSwapchainWidth() override;
	virtual				u32					GetSwapchainHeight() override;

	virtual				void				ResizeWindow(u32 width, u32 height) override;
	virtual				D3D_FEATURE_LEVEL	GetFeatureLevel() override;



private:
    // Main objects used for creating and rendering the 3D scene
    u32										m_dwWindowStyle;
    RECT									m_rcWindowBounds;
    RECT									m_rcWindowClient;

	CTimer									TimerMM;

	void									_Create		(LPCSTR shName);
	void									_Destroy	(BOOL	bKeepTextures);
	void									_SetupStates();
public:
	LRESULT									MsgProc		(HWND,UINT,WPARAM,LPARAM);

	u32										dwPrecacheTotal;

	float									fWidth_2, fHeight_2;
	void									OnWM_Activate(WPARAM wParam, LPARAM lParam);
public:
	IRenderDeviceRender						*m_pRender;

	BOOL									m_bNearer;
	void									SetNearer	(BOOL enabled)
	{
		if (enabled&&!m_bNearer){
			m_bNearer						= TRUE;
			mProject._43					-= EPS_L;
		}else if (!enabled&&m_bNearer){
			m_bNearer						= FALSE;
			mProject._43					+= EPS_L;
		}
		m_pRender->SetCacheXform(mView, mProject);
	}

	void									DumpResourcesMemoryUsage() { m_pRender->ResourcesDumpMemoryUsage();}
public:
	
	RecursiveSpinLock	lua_locks;

	// Registrators
	CRegistrator	<pureDeviceReset	>			seqDeviceReset;

	xr_delegate<void()> ModelDefferClear;
	xr_delegate<void()> BuildStaticGeom;
 
	CStats*									Statistic;
	Fmatrix									mInvFullTransform;

	u32										MainThreadID;
	
	CRenderDevice			() : m_pRender(0)
	{
	    m_hWnd              = NULL;
		b_is_Active			= FALSE;
		b_is_Ready			= FALSE;
		Timer.Start			();
		m_bNearer			= FALSE;
	};

	void	Pause							(BOOL bOn, BOOL bTimer, BOOL bSound, LPCSTR reason);
	BOOL	Paused							();

	// Scene control
	void PreCache							(u32 amount, bool b_draw_loadscreen, bool b_wait_user_input);
	BOOL Begin								();
	void Clear								();
	void End								();
	void FrameMove							();
	
	void overdrawBegin						();
	void overdrawEnd						();

	// Mode control
	void DumpFlags							();
	IC	 CTimer_paused* GetTimerGlobal		()	{ return &TimerGlobal;								}
	u32	 TimerAsync							()	{ return TimerGlobal.GetElapsed_ms();				}
	u32	 TimerAsync_MMT						()	{ return TimerMM.GetElapsed_ms() +	Timer_MM_Delta; }

	// Creation & Destroying
	void ConnectToRender();
	void Create								(void);
	void Run								(void);
	void Destroy							(void);
	void Reset								(bool precache = true);

	void Initialize							(void);
 
public:
	void time_factor						(const float &time_factor)
	{
		Timer.time_factor		(time_factor);
		TimerGlobal.time_factor	(time_factor);
	}
	
	IC	const float &time_factor			() const
	{
		VERIFY					(Timer.time_factor() == TimerGlobal.time_factor());
		return					(Timer.time_factor());
	}

public:
	// Matrix Of View Camera
	void UpdateMatrixView();
	void xr_stdcall		on_deffered();
	void xr_stdcall		on_idle				();
	bool xr_stdcall		on_message			(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT &result);

private:
						void					message_loop		();
			// virtual		void			_BCL	AddSeqFrame			( pureFrame* f, bool mt );
			// virtual		void			_BCL	RemoveSeqFrame		( pureFrame* f );
			virtual		CStatsPhysics*	_BCL	StatPhysics			()	{ return  Statistic ;}
};

extern		ENGINE_API		CRenderDevice		Device;

#define	RDEVICE	Device
 
typedef fastdelegate::FastDelegate0<bool>		LOADING_EVENT;
extern	ENGINE_API xr_list<LOADING_EVENT>		g_loading_events;

class ENGINE_API CLoadScreenRenderer :public pureRender
{
public:
					CLoadScreenRenderer	();
	void			start				(bool b_user_input);
	void			stop				();
	virtual void	OnRender			();

	bool			b_registered;
	bool			b_need_user_input;
};
extern ENGINE_API CLoadScreenRenderer load_screen_renderer;
 