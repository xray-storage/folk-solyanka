#ifndef EnvironmentH
#define EnvironmentH

// refs
class ENGINE_API	IRender_Visual;
class ENGINE_API	CInifile;
class ENGINE_API 	CEnvironment;

// refs - effects
class ENGINE_API	CEnvironment;
class ENGINE_API	CLensFlare;
class ENGINE_API	CEffect_Rain;
class ENGINE_API	CEffect_Thunderbolt;

class ENGINE_API	CPerlinNoise1D;

ENGINE_API extern  bool engine_run_server;

struct SThunderboltDesc;
struct SThunderboltCollection;
class CLensFlareDescriptor;

#define DAY_LENGTH		86400.f

#include "../Include/xrRender/FactoryPtr.h"
#include "../Include/xrRender/EnvironmentRender.h"

// t-defs
class ENGINE_API	CEnvModifier
{
public:
	Fvector3			position;
	float				radius;
	float				power;

	float				far_plane;
	Fvector3			fog_color;
	float				fog_density;
	Fvector3			ambient;
	Fvector3			sky_color;		
	Fvector3			hemi_color;
	Flags16				use_flags;
	Fvector3			sun_color;


	void				load		(IReader* fs, u32 version);
	float				sum			(CEnvModifier&	_another, Fvector3& view);
};

class ENGINE_API	CEnvAmbient
{
public:
	struct SEffect{
		u32 			life_time;
		ref_sound		sound;		
		shared_str		particles;
		Fvector			offset;
		float			wind_gust_factor;
		float			wind_blast_in_time;
		float			wind_blast_out_time;
		float			wind_blast_strength;
		Fvector			wind_blast_direction;

		~SEffect				()	{}
	};
	DEFINE_VECTOR(SEffect*,EffectVec,EffectVecIt);
	struct SSndChannel
	{
		shared_str				m_load_section;
		Fvector2				m_sound_dist;
		Ivector4				m_sound_period;

		typedef xr_vector<ref_sound>	sounds_type;

		void					load					(CInifile& config, LPCSTR sect);
		ref_sound&				get_rnd_sound			()	{return sounds()[Random.randI(sounds().size())];}
		u32						get_rnd_sound_time		()	{return (m_sound_period.z < m_sound_period.w) ? Random.randI(m_sound_period.z,m_sound_period.w) : 0;}
		u32						get_rnd_sound_first_time()	{return (m_sound_period.x < m_sound_period.y) ? Random.randI(m_sound_period.x,m_sound_period.y) : 0;}
		float					get_rnd_sound_dist		()	{return (m_sound_dist.x < m_sound_dist.y) ? Random.randF(m_sound_dist.x, m_sound_dist.y) : 0;}
		~SSndChannel			()	{}
		inline sounds_type& sounds()  {return m_sounds;}

	protected:
		xr_vector<ref_sound>	m_sounds;
	};
	DEFINE_VECTOR(SSndChannel*,SSndChannelVec,SSndChannelVecIt);
protected:
	shared_str				m_load_section;

	EffectVec				m_effects;
	Ivector2				m_effect_period;

	SSndChannelVec			m_sound_channels;
	shared_str              m_ambients_config_filename;

public:
	IC const shared_str&	name				()	{return m_load_section;}
	IC const shared_str&	get_ambients_config_filename ()	{return m_ambients_config_filename;}

	void	load		(
								CInifile& ambients_config,
								CInifile& sound_channels_config,
								CInifile& effects_config,
								const shared_str& section
							);
	IC SEffect*				get_rnd_effect		()	{return effects().empty()?0:effects()[Random.randI(effects().size())];}
	IC u32					get_rnd_effect_time ()	{return Random.randI(m_effect_period.x, m_effect_period.y);}

	SEffect*		create_effect			(CInifile& config, LPCSTR id);
	SSndChannel*	create_sound_channel	(CInifile& config, LPCSTR id);
					~CEnvAmbient			();
							void			destroy					();
	inline EffectVec&			effects			() { return m_effects; }
	inline SSndChannelVec&	get_snd_channels() { return m_sound_channels; }
};

class ENGINE_API	CEnvDescriptor
{
public:
	// SSS Code
	float m_fHemiVibrance;
	float m_fHemiContrast;
	float m_fWetSurfaces;


	// Original code
	float				exec_time;
	float				exec_time_loaded;
	float				exec_time_fGameTime;

	shared_str			sky_texture_name	;
	shared_str			sky_texture_env_name;
	shared_str			clouds_texture_name	;
 
	FactoryPtr<IEnvDescriptorRender>	m_pDescriptor;

	Fvector4			clouds_color	;
	Fvector3			sky_color		;
	float				sky_rotation	;

	float				far_plane;

	Fvector3			fog_color;
	float				fog_density;
	float				fog_distance;

	float				rain_density;
	shared_str			rain_type;
	Fvector3			rain_color;

	float				rain_angle;
	float				rain_length;
	float				rain_width;
	float				rain_speed_min;
	float				rain_speed_max;
	float				rain_angle_rotation;

	float				trees_amplitude;
	float				trees_speed;
	float				trees_rotation;
	Fvector3			trees_wave;


	float				bolt_period;
	float				bolt_duration;

    float				wind_velocity;
    float				wind_direction;  
    
	Fvector3			ambient		;
	Fvector4			hemi_color	;	// w = R2 correction
	Fvector3			sun_color	;
	Fvector3			sun_dir		;
	float				m_fSunShaftsIntensity;
	float				m_fWaterIntensity;

	shared_str			lens_flare_id;
	shared_str			tb_id;
    
	CEnvAmbient*		env_ambient;

	//LA: Swing values
	struct EnvSwingValue
	{
		float			rot1;
		float			rot2;
		float			amp1;
		float			amp2;
		float			speed;
		void			lerp(const EnvSwingValue& v1, const EnvSwingValue& v2, float factor);
		void			lerp_with_wind(const EnvSwingValue& v1, const EnvSwingValue& v2, CEnvDescriptor& A, CEnvDescriptor& B, float factor);
	};
	EnvSwingValue		m_cSwingDesc[2];

	// SSS Stuff
	float bloom_threshold;
	float bloom_exposure;
	float bloom_sky_intensity;

	float				m_fAuroraIntensity;
	float				m_fAuroraGradientStretch;
	Fvector3			aurora_color;
	Fvector4			aurora_color_1;
	Fvector4			aurora_color_2;
	Fvector4			aurora_color_3;
	Fvector4			aurora_color_4;
	Fvector4			aurora_color_5;


						CEnvDescriptor	(shared_str const& identifier);

	void				load			(CEnvironment& environment, CInifile& config, LPCSTR identifier);
	void				copy			(const CEnvDescriptor& src)
	{
		float tm0		= exec_time;
		float tm1		= exec_time_loaded; 
		*this			= src;
		exec_time		= tm0;
		exec_time_loaded= tm1;
	}

	void				CopyFromCurrent(CEnvDescriptor* env)
	{
		sky_texture_name		= env->sky_texture_name;
		sky_texture_env_name	= env->sky_texture_env_name;
		clouds_texture_name		= env->clouds_texture_name;
 
		clouds_color	= env->clouds_color;
		sky_color		= env->sky_color;
		sky_rotation	= env->sky_rotation;

		far_plane		= env->far_plane;

		fog_color		= env->fog_color;
		fog_density		= env->fog_density;
		fog_distance	= env->fog_distance;

		rain_density = env->rain_density;
		rain_color	 = env->rain_color;

		bolt_period = env->bolt_period;
		bolt_duration = env->bolt_duration;

		wind_velocity = env->wind_velocity;
		wind_direction = env->wind_direction;

		ambient = env->ambient;
		hemi_color = env->hemi_color;
		sun_color = env->sun_color;
		sun_dir = env->sun_dir;
		m_fSunShaftsIntensity = env->m_fSunShaftsIntensity;
		m_fWaterIntensity = env->m_fWaterIntensity;
 
		env_ambient = env->env_ambient;
	}

	void				on_device_create	();
	void				on_device_destroy	();

	shared_str			m_identifier;
	shared_str			m_cfg_file;
};

class ENGINE_API		CEnvDescriptorMixer: public CEnvDescriptor{
public:
	/*
	STextureList		sky_r_textures;		
	STextureList		sky_r_textures_env;	
	STextureList		clouds_r_textures;	
	*/
	FactoryPtr<IEnvDescriptorMixerRender>	m_pDescriptorMixer;
	float				weight;				

	float				fog_near;		
	float				fog_far;		
public:
						CEnvDescriptorMixer	(shared_str const& identifier);
	void lerp			(CEnvironment* parent, CEnvDescriptor& A, CEnvDescriptor& B, float f, CEnvModifier& M, float m_power);
	void				clear				();
	void				destroy				();
};

class ENGINE_API	CEnvironment
{
	friend class dxEnvironmentRender;
	struct str_pred 
	{	
		IC bool operator()(const shared_str& x, const shared_str& y) const
		{	return xr_strcmp(x,y)<0;	}
	};
public:
	DEFINE_VECTOR			(CEnvAmbient*,EnvAmbVec,EnvAmbVecIt);
	DEFINE_VECTOR			(CEnvDescriptor*,EnvVec,EnvIt);
	DEFINE_MAP_PRED			(shared_str,EnvVec,EnvsMap,EnvsMapIt,str_pred);


	// SSS Stuff

	Fvector4 wind_anim = { 0.0f, 0.0f, 0.0f, 0.0f };





private:
	// clouds
	FvectorVec				CloudsVerts;
	U16Vec					CloudsIndices;
private:
	float					NormalizeTime	(float tm);
	float					TimeDiff		(float prev, float cur);
	float					TimeWeight		(float val, float min_t, float max_t);
	void					SelectEnvs		(EnvVec* envs, CEnvDescriptor*& e0, CEnvDescriptor*& e1, float tm);
	void					SelectEnv		(EnvVec* envs, CEnvDescriptor*& e, float tm);

	void					calculate_dynamic_sun_dir();
public:
	static bool sort_env_pred	(const CEnvDescriptor* x, const CEnvDescriptor* y)
	{	return x->exec_time < y->exec_time;	}
	static bool sort_env_etl_pred	(const CEnvDescriptor* x, const CEnvDescriptor* y)
	{	return x->exec_time_loaded < y->exec_time_loaded;	}
protected:
	CPerlinNoise1D*			PerlinNoise1D;

	
public:
	float					fGameTime;
	FactoryPtr<IEnvironmentRender>	m_pRender;
	BOOL					bNeed_re_create_env;

	float					wind_strength_factor;	
	float					wind_gust_factor;

	// ixray stuff
	float					wetness_factor = 0.f;

	// wind blast params
	float					wind_blast_strength;
	Fvector					wind_blast_direction;
	Fquaternion				wind_blast_start_time;
	Fquaternion				wind_blast_stop_time;
	float					wind_blast_strength_start_value;
	float					wind_blast_strength_stop_value;
	Fquaternion				wind_blast_current;
	
	// Environments
	CEnvDescriptorMixer*	CurrentEnv;
	CEnvDescriptor*			Current[2];
 
	bool					bWFX;
	
 
	float					wfx_time;
	CEnvDescriptor*			WFX_end_desc[2];
    
    EnvVec*					CurrentWeather;
	shared_str				PrevWeatherName;

    shared_str				CurrentWeatherName;
	shared_str				CurrentCycleName;

	EnvsMap					WeatherCycles;
	EnvsMap					WeatherFXs;
	xr_vector<CEnvModifier>	Modifiers;
	EnvAmbVec				Ambients;

	CEffect_Rain*			eff_Rain;
	CLensFlare*				eff_LensFlare;
	CEffect_Thunderbolt*	eff_Thunderbolt;

	float					fTimeFactor;


	virtual u64						GetGameTime() { return fGameTime; };


    void					SelectEnvs			(float gt);

	CEnvAmbient* AppendEnvAmb	(const shared_str& sect);

	void					Invalidate			();
public:
							CEnvironment		();

	~CEnvironment		();

	void	load			();
    void	unload			();

	void					mods_load			();
	void					mods_unload			();

	void					OnFrame				();
	bool					lerp				(float& current_weight);

	void					RenderSky			();
	void					RenderClouds		();
	void					RenderFlares		();
	void					RenderLast			();

	bool					SetWeatherFX		(shared_str name);

	bool					StartWeatherFXFromTime	(shared_str name, float time);
	bool					IsWFXPlaying		(){return bWFX;}
	void					StopWFX				();

	void					SetWeather			(shared_str name, bool forced=false);
    shared_str				GetWeather			()					{ return CurrentWeatherName;}
	void					ChangeGameTime		(float game_time);
	float					SignedTimeDiff(float prev, float cur);


	void					SetGameTime			(float game_time, float time_factor);

	void					OnDeviceCreate		();
	void					OnDeviceDestroy		();


	void                    OnDisconnect		();
	bool					m_paused;
	 
	CInifile*				m_ambients_config;
	CInifile*				m_sound_channels_config;
	CInifile*				m_effects_config;
	CInifile*				m_suns_config;
	CInifile*				m_thunderbolt_collections_config;
	CInifile*				m_thunderbolts_config;

protected:
	CEnvDescriptor* create_descriptor	(shared_str const& identifier, CInifile* config, LPCSTR weather_name);
	void load_weathers					();
	void load_weather_effects			();
	void create_mixer					();
							void destroy_mixer					();

							void load_level_specific_ambients   ();

public:
	SThunderboltDesc* thunderbolt_description		(CInifile& config, shared_str const& section);
	SThunderboltCollection* thunderbolt_collection	(CInifile* pIni, CInifile* thunderbolts, LPCSTR section);
	SThunderboltCollection* thunderbolt_collection	(xr_vector<SThunderboltCollection*>& collection,  shared_str const& id);
	CLensFlareDescriptor*	add_flare				(xr_vector<CLensFlareDescriptor*>& collection, shared_str const& id);

public:
	float						p_var_alt;
	float						p_var_long;
	float						p_min_dist;
	float						p_tilt;
	float						p_second_prop;
	float						p_sky_color;
	float						p_sun_color;
	float						p_fog_color;


	float						source_offset;
	float						max_distance;
	float						sink_offset;

	float						drop_angle;
	float						drop_max_angle;
	float						drop_max_wind_vel;

	int							max_desired_items;
	int							max_particles;
	int							particles_cache;
	float						particles_time;

	float						source_rain_radius_render;
	float						add_const_dist_coefficient;
	float						add_const_dist_coefficient_render;

	// se7kills
	// void					GetDebugData(CGameFont* font);
	void					SetGameTimeWFX(float game_time, float time_factor);


	bool					StartWeatherMP(shared_str name1, shared_str name2, shared_str descr1, shared_str descr2, float ex1, float ex2, float exG1, float exG2);
	void					SelectEnvsMP(EnvVec* envs0, EnvVec* envs1, CEnvDescriptor*& e0, CEnvDescriptor*& e1, shared_str descr1, shared_str descr2, float ex1, float ex2, float exG1, float exG2);
};

ENGINE_API extern Flags32	psEnvFlags;
ENGINE_API extern float		psVisDistance;

#endif //EnvironmentH