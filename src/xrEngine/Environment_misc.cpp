#include "stdafx.h"


#include "Environment.h"
#include "xr_efflensflare.h"
#include "thunderbolt.h"
#include "rain.h"
#include "x_ray.h"

#include "IGame_Level.h"
#include "../xrServerEntities/object_broker.h"
#include "../xrServerEntities/LevelGameDef.h"

void CEnvModifier::load	(IReader* fs, u32 version)
{
	use_flags.one					();
	fs->r_fvector3	(position);
	radius			= fs->r_float	();
	power			= fs->r_float	();
	far_plane		= fs->r_float	();
	fs->r_fvector3	(fog_color);
	fog_density		= fs->r_float	();
	fs->r_fvector3	(ambient);
	fs->r_fvector3	(sky_color);
	fs->r_fvector3	(hemi_color);

	if(version>=0x0016)
	{
		use_flags.assign(fs->r_u16());
	}

	if (version>=0x0018)
	{
		fs->r_fvector3(sun_color);
	}

	//Msg("Sun Color: %f, %f, %f", VPUSH(sun_color));
}

float	CEnvModifier::sum	(CEnvModifier& M, Fvector3& view)
{
	float	_dist_sq	=	view.distance_to_sqr(M.position);
	if (_dist_sq>=(M.radius*M.radius))	
		return			0;

	float	_att		=	1-_sqrt(_dist_sq)/M.radius;	//[0..1];
	float	_power		=	M.power*_att;
	

	if(M.use_flags.test(eViewDist))
	{
		far_plane			+=	M.far_plane*_power;
		use_flags.set		(eViewDist, TRUE);
	}
	if(M.use_flags.test(eFogColor))
	{
		fog_color.mad		(M.fog_color,_power);
		use_flags.set		(eFogColor, TRUE);
	}
	if(M.use_flags.test(eFogDensity))
	{
		fog_density			+=	M.fog_density*_power;
		use_flags.set		(eFogDensity, TRUE);
	}

	if(M.use_flags.test(eAmbientColor))
	{
		ambient.mad			(M.ambient,_power);
		use_flags.set		(eAmbientColor, TRUE);
	}

	if(M.use_flags.test(eSkyColor))
	{
		sky_color.mad		(M.sky_color,_power);
		use_flags.set		(eSkyColor, TRUE);
	}

	if(M.use_flags.test(eHemiColor))
	{
		hemi_color.mad		(M.hemi_color,_power);
		use_flags.set		(eHemiColor, TRUE);
	}
	
	return				_power;
}

//-----------------------------------------------------------------------------
// Environment ambient
//-----------------------------------------------------------------------------
void CEnvAmbient::SSndChannel::load(CInifile& config, LPCSTR sect)
{
	m_load_section			= sect;

	m_sound_dist.x		= config.r_float		(m_load_section, "min_distance");
	m_sound_dist.y		= config.r_float		(m_load_section, "max_distance");
	m_sound_period.x	= config.r_s32			(m_load_section, "period0");
	m_sound_period.y	= config.r_s32			(m_load_section, "period1");
	m_sound_period.z	= config.r_s32			(m_load_section, "period2");
	m_sound_period.w	= config.r_s32			(m_load_section, "period3");

//	m_sound_period			= config.r_ivector4(sect,"sound_period");
	R_ASSERT				(m_sound_period.x <= m_sound_period.y && m_sound_period.z <= m_sound_period.w);
//	m_sound_period.mul		(1000);// now in ms
//	m_sound_dist			= config.r_fvector2(sect,"sound_dist"); 
	R_ASSERT2				(m_sound_dist.y > m_sound_dist.x, sect);

	LPCSTR snds				= config.r_string	(sect,"sounds");
	u32 cnt					= _GetItemCount			(snds);
	string_path				tmp;
	R_ASSERT3				(cnt,"sounds empty", sect);

	m_sounds.resize			(cnt);

	for (u32 k=0; k<cnt; ++k)
	{
		_GetItem			(snds,k,tmp);
		m_sounds[k].create	(tmp,st_Effect,sg_SourceType);
	}
}

CEnvAmbient::SEffect* CEnvAmbient::create_effect	(CInifile& config, LPCSTR id)
{
	SEffect*					result = xr_new<SEffect>();
	result->life_time			= iFloor(config.r_float(id,"life_time")*1000.f);
	result->particles			= config.r_string	(id,"particles");		
	VERIFY						(result->particles.size());
	result->offset				= config.r_fvector3	(id,"offset");
	result->wind_gust_factor	= config.r_float(id,"wind_gust_factor");
	
	if (config.line_exist(id,"sound"))
		result->sound.create	(config.r_string(id,"sound"),st_Effect,sg_SourceType);

	if (config.line_exist(id,"wind_blast_strength")) {
		result->wind_blast_strength		= config.r_float(id,"wind_blast_strength");
		result->wind_blast_direction.setHP	(deg2rad(config.r_float(id,"wind_blast_longitude")), 0.f);
		result->wind_blast_in_time		= config.r_float(id,"wind_blast_in_time");
		result->wind_blast_out_time		= config.r_float(id,"wind_blast_out_time");
		return							(result);
	}

	result->wind_blast_strength			= 0.f;
	result->wind_blast_direction.set	(0.f, 0.f, 1.f);
	result->wind_blast_in_time			= 0.f;
	result->wind_blast_out_time			= 0.f;

	return								(result);
}

CEnvAmbient::SSndChannel* CEnvAmbient::create_sound_channel	(CInifile& config, LPCSTR id)
{
	SSndChannel*			result = xr_new<SSndChannel>();
	result->load			(config, id);
	return					(result);
}

CEnvAmbient::~CEnvAmbient						()
{
	destroy					();
}

void CEnvAmbient::destroy ()
{
	delete_data				(m_effects);
	delete_data				(m_sound_channels);
}

void CEnvAmbient::load( 
		CInifile& ambients_config,
		CInifile& sound_channels_config,
		CInifile& effects_config,
		const shared_str& sect
	)
{
	m_ambients_config_filename = ambients_config.fname();
	m_load_section		= sect;
	string_path			tmp;
	
	// sounds
	LPCSTR channels			= ambients_config.r_string	(sect,"sound_channels");
	u32 cnt					= _GetItemCount(channels);
//	R_ASSERT3				(cnt,"sound_channels empty", sect.c_str());
	m_sound_channels.resize	(cnt);

	for (u32 i=0; i<cnt; ++i)
		m_sound_channels[i]	= create_sound_channel(sound_channels_config, _GetItem(channels,i,tmp));

	// effects
	m_effect_period.set		(
		iFloor(
			ambients_config.r_float(sect,"min_effect_period")*1000.f
		),
		iFloor(
			ambients_config.r_float(sect,"max_effect_period")*1000.f
		)
	);
	LPCSTR effs				= ambients_config.r_string	(sect,"effects");
	cnt						= _GetItemCount(effs);
 
	m_effects.resize		(cnt);
	for (u32 k=0; k<cnt; ++k)
		m_effects[k]		= create_effect(effects_config, _GetItem(effs,k,tmp));

	R_ASSERT					(!m_sound_channels.empty() || !m_effects.empty());
}

//-----------------------------------------------------------------------------
// Environment descriptor
//-----------------------------------------------------------------------------
CEnvDescriptor::CEnvDescriptor	(shared_str const& identifier) :
	m_identifier		(identifier)
{
	exec_time			= 0.0f;
	exec_time_loaded	= 0.0f;
	exec_time_fGameTime = 0.0f;
	
	clouds_color.set	(1,1,1,1);
	sky_color.set		(1,1,1);
	sky_rotation		= 0.0f;

	far_plane			= 400.0f;;

	fog_color.set		(1,1,1);
	fog_density			= 0.0f;
	fog_distance		= 400.0f;

	bolt_period			= 0.0f;
	bolt_duration		= 0.0f;

    wind_velocity		= 0.0f;
    wind_direction		= 0.0f;
    
	ambient.set			(0,0,0);
	hemi_color.set		(1,1,1,1);
	sun_color.set		(1,1,1);
	sun_dir.set			(0,-1,0);

	m_fSunShaftsIntensity = 0;
	m_fWaterIntensity = 1;

    lens_flare_id		= "";
	tb_id				= "";
    
	env_ambient			= NULL;

	// Dance Maniac: Advanced X-Ray Aurora
	m_fAuroraIntensity	= 0.0f;
	m_fAuroraGradientStretch = 1.0f;
	aurora_color.set	(0.0f, 0.0f, 0.0f);
	aurora_color_1.set	(0.0f, 0.0f, 0.0f, 0.0f);
	aurora_color_2.set	(0.0f, 0.0f, 0.0f, 0.0f);
	aurora_color_3.set	(0.0f, 0.0f, 0.0f, 0.0f);
	aurora_color_4.set	(0.0f, 0.0f, 0.0f, 0.0f);
	aurora_color_5.set	(0.0f, 0.0f, 0.0f, 0.0f);


	// Ixray Weather Settings 

	rain_type = "default";
	rain_density = 0.0f;
	rain_color.set(0, 0, 0);

	rain_angle = 0.0f;
	rain_length = 5.0f;
	rain_width = 0.3f;
	rain_speed_min = 40.0f;
	rain_speed_max = 80.0f;
	rain_angle_rotation = 0.f;

	trees_amplitude = 0.005f;
	trees_speed = 1.00f;
	trees_rotation = 10.0f;
	trees_wave.set(.1f, .01f, .11f);
}

#define	C_CHECK(C)	if (C.x<0 || C.x>2 || C.y<0 || C.y>2 || C.z<0 || C.z>2)	{ Msg("! Invalid '%s' in env-section '%s'",#C,m_identifier.c_str());}
void CEnvDescriptor::load	(CEnvironment& environment, CInifile& config, LPCSTR weather_name)
{
	START_PROFILE("m_cfg_file")
	m_cfg_file._set(weather_name);
	STOP_PROFILE;

	START_PROFILE("CEnvDescriptor::load")

	Ivector3 tm				={0,0,0};
#pragma warning(disable: 4996)
	sscanf					(m_identifier.c_str(),"%d:%d:%d",&tm.x,&tm.y,&tm.z);
#pragma warning(default: 4996)
	R_ASSERT3				((tm.x>=0)&&(tm.x<24)&&(tm.y>=0)&&(tm.y<60)&&(tm.z>=0)&&(tm.z<60),"Incorrect weather time",m_identifier.c_str());
	exec_time				= tm.x*3600.f+tm.y*60.f+tm.z;
	exec_time_loaded		= exec_time;
	string_path				st,st_env;
	xr_strcpy				(st,config.r_string	(m_identifier.c_str(),"sky_texture"));
	strconcat				(sizeof(st_env),st_env,st,"#small"		);
	sky_texture_name		= st;
	sky_texture_env_name	= st_env;
	clouds_texture_name		= config.r_string	(m_identifier.c_str(),"clouds_texture");
	LPCSTR	cldclr			= config.r_string	(m_identifier.c_str(),"clouds_color");
	float	multiplier		= 0, save=0;

#pragma warning(disable: 4996)
	sscanf					(cldclr,"%f,%f,%f,%f,%f",&clouds_color.x,&clouds_color.y,&clouds_color.z,&clouds_color.w,&multiplier);
#pragma warning(default: 4996)
	save=clouds_color.w;	clouds_color.mul		(.5f*multiplier);		
	clouds_color.w			= save; 
	
	sky_color				= config.r_fvector3	(m_identifier.c_str(),"sky_color");		
	
	if (config.line_exist(m_identifier.c_str(),"sky_rotation"))	
		sky_rotation	= deg2rad(config.r_float(m_identifier.c_str(),"sky_rotation"));
	else									
		sky_rotation	= 0;

	far_plane				= config.r_float	(m_identifier.c_str(),"far_plane");
	fog_color				= config.r_fvector3	(m_identifier.c_str(),"fog_color");
	fog_density				= config.r_float	(m_identifier.c_str(),"fog_density");
	fog_distance			= config.r_float	(m_identifier.c_str(),"fog_distance");
		
	wind_velocity			= config.r_float	(m_identifier.c_str(),"wind_velocity");
	wind_direction			= deg2rad(config.r_float(m_identifier.c_str(),"wind_direction"));
	ambient					= config.r_fvector3	(m_identifier.c_str(),"ambient_color");
	hemi_color				= config.r_fvector4	(m_identifier.c_str(),"hemisphere_color");
	sun_color				= config.r_fvector3	(m_identifier.c_str(),"sun_color");

	sun_dir.setHP			(
			deg2rad(config.r_float(m_identifier.c_str(),"sun_altitude")),
			deg2rad(config.r_float(m_identifier.c_str(),"sun_longitude"))
		);

	R_ASSERT				( _valid(sun_dir) );

	VERIFY2					(sun_dir.y < 0, "Invalid sun direction settings while loading");

	lens_flare_id			= environment.eff_LensFlare->AppendDef(environment, environment.m_suns_config, config.r_string(m_identifier.c_str(),"sun"));
	tb_id					= environment.eff_Thunderbolt->AppendDef(environment, environment.m_thunderbolt_collections_config, environment.m_thunderbolts_config, config.r_string(m_identifier.c_str(),"thunderbolt_collection"));
	bolt_period				= (tb_id.size())?config.r_float	(m_identifier.c_str(),"thunderbolt_period"):0.f;
	bolt_duration			= (tb_id.size())?config.r_float	(m_identifier.c_str(),"thunderbolt_duration"):0.f;
	env_ambient				= config.line_exist(m_identifier.c_str(),"ambient")?environment.AppendEnvAmb	(config.r_string(m_identifier.c_str(),"ambient")):0;

	if (config.line_exist(m_identifier.c_str(),"sun_shafts_intensity"))
		m_fSunShaftsIntensity = config.r_float(m_identifier.c_str(),"sun_shafts_intensity");

	if (config.line_exist(m_identifier.c_str(),"water_intensity"))
		m_fWaterIntensity = config.r_float(m_identifier.c_str(),"water_intensity");

	// Dance Maniac: Advanced X-Ray Aurora
	if (config.line_exist(m_identifier.c_str(), "aurora_intensity"))
		m_fAuroraIntensity = config.r_float(m_identifier.c_str(), "aurora_intensity");

	if (config.line_exist(m_identifier.c_str(), "aurora_color"))
		aurora_color = config.r_fvector3(m_identifier.c_str(), "aurora_color");

	m_fAuroraGradientStretch = READ_IF_EXISTS(pSettings, r_float, m_identifier.c_str(), "aurora_gradient_stretch", 4.0f);

	aurora_color_1 = READ_IF_EXISTS(pSettings, r_fvector4, m_identifier.c_str(), "aurora_color_1", Fvector4().set(0.1f, 0.3f, 0.8f, 0.5f));
	aurora_color_2 = READ_IF_EXISTS(pSettings, r_fvector4, m_identifier.c_str(), "aurora_color_2", Fvector4().set(0.8f, 0.2f, 0.4f, 0.3f));
	aurora_color_3 = READ_IF_EXISTS(pSettings, r_fvector4, m_identifier.c_str(), "aurora_color_3", Fvector4().set(0.3f, 0.9f, 0.4f, 0.4f));
	aurora_color_4 = READ_IF_EXISTS(pSettings, r_fvector4, m_identifier.c_str(), "aurora_color_4", Fvector4().set(0.9f, 0.5f, 0.1f, 0.2f));
	aurora_color_5 = READ_IF_EXISTS(pSettings, r_fvector4, m_identifier.c_str(), "aurora_color_5", Fvector4().set(0.6f, 0.2f, 0.8f, 0.3f));

	/** IXRAY CODE **/

	// Se7kills IXray Rain Parrams
	rain_type = config.line_exist(m_identifier.c_str(), "rain_type") ? config.r_string(m_identifier.c_str(), "rain_type") : "default";

	rain_density = config.r_float(m_identifier.c_str(), "rain_density");		clamp(rain_density, 0.f, 1.f);
	rain_color = config.r_fvector3(m_identifier.c_str(), "rain_color");

	rain_angle = config.line_exist(m_identifier.c_str(), "rain_angle") ? config.r_float(m_identifier.c_str(), "rain_angle") : 0.0f;
	clampr(-30.0f, 30.0f, rain_angle);

	rain_length = config.line_exist(m_identifier.c_str(), "rain_length") ? config.r_float(m_identifier.c_str(), "rain_length") : 5.0f;
	rain_width = config.line_exist(m_identifier.c_str(), "rain_width") ? config.r_float(m_identifier.c_str(), "rain_width") : 0.3f;

	rain_speed_min = config.line_exist(m_identifier.c_str(), "rain_speed_min") ? config.r_float(m_identifier.c_str(), "rain_speed_min") : 40.0f;
	rain_speed_max = config.line_exist(m_identifier.c_str(), "rain_speed_max") ? config.r_float(m_identifier.c_str(), "rain_speed_max") : 80.0f;

	rain_angle_rotation = deg2rad(config.line_exist(m_identifier.c_str(), "rain_angle_rotation") ? config.r_float(m_identifier.c_str(), "rain_angle_rotation") : 0.0f);
	clampr(0.0f, 360.f, rain_angle_rotation);

	if (config.line_exist(m_identifier.c_str(), "tree_amplitude_intensity"))
		trees_amplitude = config.r_float(m_identifier.c_str(), "tree_amplitude_intensity");
	// Older Settings

	// LA: Swing desc
	// normal
	m_cSwingDesc[0].amp1 = config.line_exist(m_identifier.c_str(), "swing_normal_amp1") ? config.r_float(m_identifier.c_str(), "swing_normal_amp1") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_normal_amp1", 0.011f);
	m_cSwingDesc[0].amp2 = config.line_exist(m_identifier.c_str(), "swing_normal_amp2") ? config.r_float(m_identifier.c_str(), "swing_normal_amp2") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_normal_amp2", 0.006f);
	m_cSwingDesc[0].rot1 = config.line_exist(m_identifier.c_str(), "swing_normal_rot1") ? config.r_float(m_identifier.c_str(), "swing_normal_rot1") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_normal_rot1", 300.0f);
	m_cSwingDesc[0].rot2 = config.line_exist(m_identifier.c_str(), "swing_normal_rot2") ? config.r_float(m_identifier.c_str(), "swing_normal_rot2") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_normal_rot2", 15.0f);
	m_cSwingDesc[0].speed = config.line_exist(m_identifier.c_str(), "swing_normal_speed") ? config.r_float(m_identifier.c_str(), "swing_normal_speed") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_normal_speed", 2.0f);
	// fast
	m_cSwingDesc[1].amp1 = config.line_exist(m_identifier.c_str(), "swing_fast_amp1") ? config.r_float(m_identifier.c_str(), "swing_fast_amp1") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_fast_amp1", 0.4f);
	m_cSwingDesc[1].amp2 = config.line_exist(m_identifier.c_str(), "swing_fast_amp2") ? config.r_float(m_identifier.c_str(), "swing_fast_amp2") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_fast_amp2", 0.3f);
	m_cSwingDesc[1].rot1 = config.line_exist(m_identifier.c_str(), "swing_fast_rot1") ? config.r_float(m_identifier.c_str(), "swing_fast_rot1") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_fast_rot1", 5.5f);
	m_cSwingDesc[1].rot2 = config.line_exist(m_identifier.c_str(), "swing_fast_rot2") ? config.r_float(m_identifier.c_str(), "swing_fast_rot2") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_fast_rot2", 0.6f);
	m_cSwingDesc[1].speed = config.line_exist(m_identifier.c_str(), "swing_fast_speed") ? config.r_float(m_identifier.c_str(), "swing_fast_speed") : READ_IF_EXISTS(pSettings, r_float, "details", "swing_fast_speed", 0.6f);

	C_CHECK					(clouds_color);
	C_CHECK					(sky_color	);
	C_CHECK					(fog_color	);
	C_CHECK					(rain_color	);
	C_CHECK					(ambient	);
	C_CHECK					(hemi_color	);
	C_CHECK					(sun_color	);
	C_CHECK					(aurora_color);
	C_CHECK					(aurora_color_1);
	C_CHECK					(aurora_color_2);
	C_CHECK					(aurora_color_3);
	C_CHECK					(aurora_color_4);
	C_CHECK					(aurora_color_5);
	STOP_PROFILE
	
	START_PROFILE("ON DEVICE CREATE (LOAD TEXTURES)") // LOADING TEXTURES

	on_device_create		();

	STOP_PROFILE
}

void CEnvDescriptor::on_device_create	()
{
	m_pDescriptor->OnDeviceCreate(*this);
}

void CEnvDescriptor::on_device_destroy	()
{
	m_pDescriptor->OnDeviceDestroy();
}

void CEnvDescriptor::EnvSwingValue::lerp(const EnvSwingValue& A, const EnvSwingValue& B, float f)
{
	float fi = 1.f - f;
	amp1 = fi * A.amp1 + f * B.amp1;
	amp2 = fi * A.amp2 + f * B.amp2;
	rot1 = fi * A.rot1 + f * B.rot1;
	rot2 = fi * A.rot2 + f * B.rot2;
	speed = fi * A.speed + f * B.speed;
}

void CEnvDescriptor::EnvSwingValue::lerp_with_wind(const EnvSwingValue& v1, const EnvSwingValue& v2, CEnvDescriptor& A, CEnvDescriptor& B, float f)
{
	float fi = 1.f - f;

	auto getWindInfluencedAmplitudeIntensity = [](float amplitude, float windVelocity, float koef)
		{
			return amplitude * (windVelocity / koef);
		};

	amp1 = (fi * getWindInfluencedAmplitudeIntensity(v1.amp1, A.wind_velocity, bWeatherWindInfluenceCoef / 6.66f)) +
		(f * getWindInfluencedAmplitudeIntensity(v2.amp1, B.wind_velocity, bWeatherWindInfluenceCoef / 6.66f));
	amp2 = (fi * getWindInfluencedAmplitudeIntensity(v1.amp2, A.wind_velocity, bWeatherWindInfluenceCoef / 6.66f)) +
		(f * getWindInfluencedAmplitudeIntensity(v2.amp2, B.wind_velocity, bWeatherWindInfluenceCoef / 6.66f));

	rot1 = fi * v1.rot1 + f * v2.rot1;
	rot2 = fi * v1.rot2 + f * v2.rot2;

	speed = (fi * getWindInfluencedAmplitudeIntensity(v1.speed, A.wind_velocity, bWeatherWindInfluenceCoef * 3.33f)) +
		(f * getWindInfluencedAmplitudeIntensity(v2.speed, B.wind_velocity, bWeatherWindInfluenceCoef * 3.33f));

	clamp(amp1, 0.01f, 0.5f);
	clamp(amp2, 0.006f, 0.5f);
	clamp(speed, 2.0f, 4.0f);
}

//-----------------------------------------------------------------------------
// Environment Mixer
//-----------------------------------------------------------------------------
CEnvDescriptorMixer::CEnvDescriptorMixer(shared_str const& identifier) :
	CEnvDescriptor	(identifier)
{
}

void CEnvDescriptorMixer::destroy()
{
	m_pDescriptorMixer->Destroy();
	//	Reuse existing code
	on_device_destroy();
}

void CEnvDescriptorMixer::clear	()
{
	m_pDescriptorMixer->Clear();
}

int get_ref_count(IUnknown* ii);

constexpr float NO_RAIN_TO_RAINY_TIME_OFFSET = 0.4f;

void CEnvDescriptorMixer::lerp	(CEnvironment* Env , CEnvDescriptor& A, CEnvDescriptor& B, float f, CEnvModifier& Mdf, float modifier_power)
{
	/* IXRAY Rain Calculation */ 

	// rain specific time weght, for making smoother rain and thunder
	float rain_f = f;
	{
		if (A.rain_density <= 0.01f) // if the previous desc did not have the rain at all - make a
		// delayed rain begining
		if (f < NO_RAIN_TO_RAINY_TIME_OFFSET) // dont start rain and rain effects, untill we are
			// close to the half of the cycle time
			rain_f = 0.f;
		else // if we are close to the half of the cycle time - start lerping rain
			rain_f = (f - NO_RAIN_TO_RAINY_TIME_OFFSET) /
			(1.f -
				NO_RAIN_TO_RAINY_TIME_OFFSET); // get the 0.0 - 1.0 value from offseted
	// weight for the rest of the time, when we
	// need the rain and rain effects enabled

		else if (B.rain_density <= 0.01f) // if next weather is not rainy at all - then DO rain only
		// untill half of the cycle time is past
		if (f <
			1.f - NO_RAIN_TO_RAINY_TIME_OFFSET) // dont start rain and rain effects, untill we
			// are at least close to the half of the cycle
			rain_f =
			f /
			(1.f -
				NO_RAIN_TO_RAINY_TIME_OFFSET); // get the 0.0 - 1.0 value from offseted weight
		else // if we passed half of the time - stop rain and effects
			rain_f = 1.f;
	}

	float rain_fi = 1.f - rain_f;


	//** ORIGINAL MODIFYERS ***/

	float	modif_power		=	1.f/(modifier_power+1);	// the environment itself
	float	fi				=	1-f;

	m_pDescriptorMixer->lerp(&*A.m_pDescriptor, &*B.m_pDescriptor);
	 
	weight					=	f;

	clouds_color.lerp		(A.clouds_color,B.clouds_color,f);

	sky_rotation			=	(fi*A.sky_rotation + f*B.sky_rotation);
	
	extern int MaximalDistanceWeather;
	int far_plane_check = (fi * A.far_plane + f * B.far_plane);
 	clamp(far_plane_check, 30, MaximalDistanceWeather);
 	far_plane				= far_plane_check * psVisDistance;
	
	int far_distance_check = (fi * A.fog_distance + f * B.fog_distance);
	clamp(far_distance_check, 30, MaximalDistanceWeather - 30);
	fog_distance = far_distance_check;

	
 	fog_color.lerp			(A.fog_color,B.fog_color,f);
	if(Mdf.use_flags.test(eFogColor))
		fog_color.add(Mdf.fog_color).mul(modif_power);
 	fog_density				=	(fi*A.fog_density + f*B.fog_density);
	if(Mdf.use_flags.test(eFogDensity))
	{
		fog_density			+= Mdf.fog_density;
		fog_density			*= modif_power;
	}
	 
	fog_near				=	(1.0f - fog_density)*0.85f * fog_distance;
	fog_far					=	0.99f * fog_distance;
	
	// wind
	wind_velocity			=	fi*A.wind_velocity + f*B.wind_velocity;
	wind_direction			=	fi*A.wind_direction + f*B.wind_direction;

	m_fSunShaftsIntensity	=	fi*A.m_fSunShaftsIntensity + f*B.m_fSunShaftsIntensity;
	m_fWaterIntensity		=	fi*A.m_fWaterIntensity + f*B.m_fWaterIntensity;

	// colors
//.	sky_color.lerp			(A.sky_color,B.sky_color,f).add(Mdf.sky_color).mul(modif_power);
	sky_color.lerp			(A.sky_color,B.sky_color,f);
	if(Mdf.use_flags.test(eSkyColor))
		sky_color.add(Mdf.sky_color).mul(modif_power);

//.	ambient.lerp			(A.ambient,B.ambient,f).add(Mdf.ambient).mul(modif_power);
	ambient.lerp			(A.ambient,B.ambient,f);
	if(Mdf.use_flags.test(eAmbientColor))
		ambient.add(Mdf.ambient).mul(modif_power);

	hemi_color.lerp			(A.hemi_color,B.hemi_color,f);

	if(Mdf.use_flags.test(eHemiColor))
	{
		hemi_color.x			+= Mdf.hemi_color.x;
		hemi_color.y			+= Mdf.hemi_color.y; 
		hemi_color.z			+= Mdf.hemi_color.z;
		hemi_color.x			*= modif_power;
		hemi_color.y			*= modif_power;
		hemi_color.z			*= modif_power;
	}

	sun_color.lerp			(A.sun_color,B.sun_color,f);
	 

	R_ASSERT(_valid(A.sun_dir));
	R_ASSERT(_valid(B.sun_dir));
	sun_dir.lerp(A.sun_dir, B.sun_dir, f).normalize();
	R_ASSERT(_valid(sun_dir));

	VERIFY2(sun_dir.y < 0, "Invalid sun direction settings while lerp");

	// Dance Maniac: Advanced X-Ray Aurora
	m_fAuroraIntensity = fi * A.m_fAuroraIntensity + f * B.m_fAuroraIntensity;
	m_fAuroraGradientStretch = fi * A.m_fAuroraGradientStretch + f * B.m_fAuroraGradientStretch;

	aurora_color.lerp(A.aurora_color, B.aurora_color, f);
	aurora_color_1.lerp(A.aurora_color_1, B.aurora_color_1, f);
	aurora_color_2.lerp(A.aurora_color_2, B.aurora_color_2, f);
	aurora_color_3.lerp(A.aurora_color_3, B.aurora_color_3, f);
	aurora_color_4.lerp(A.aurora_color_4, B.aurora_color_4, f);
	aurora_color_5.lerp(A.aurora_color_5, B.aurora_color_5, f);

	/** IXRAY CODE **/
	rain_density = rain_fi * A.rain_density + rain_f * B.rain_density;
	// clamp(rain_density, 0.f, 1.f); // Обезательно иле дроп FPS !

	rain_color.lerp(A.rain_color, B.rain_color, rain_f);

	rain_angle = fi * A.rain_angle + f * B.rain_angle;
	rain_length = fi * A.rain_length + f * B.rain_length;
	rain_width = fi * A.rain_width + f * B.rain_width;

	rain_speed_min = fi * A.rain_speed_min + f * B.rain_speed_min;
	rain_speed_max = fi * A.rain_speed_max + f * B.rain_speed_max;

	rain_angle_rotation = fi * A.rain_angle_rotation + f * B.rain_angle_rotation;

	bolt_period = rain_fi * A.bolt_period + rain_f * B.bolt_period;
	bolt_duration = rain_fi * A.bolt_duration + rain_f * B.bolt_duration;

	if (fis_zero(bWeatherWindInfluenceCoef))
	{
		// Dance Maniac: Trees amplitude wind influence
		trees_amplitude = (fi * A.trees_amplitude) + (f * B.trees_amplitude);

		// Dance Maniac: Grass swing wind influence
		m_cSwingDesc[0].lerp(A.m_cSwingDesc[0], B.m_cSwingDesc[0], f);
		m_cSwingDesc[1].lerp(A.m_cSwingDesc[1], B.m_cSwingDesc[1], f);
	}
	else
	{
		// Dance Maniac: Trees amplitude wind influence
		auto getWindInfluencedAmplitudeIntensity = [](float amplitude, float windVelocity, float koef)
			{
				return amplitude * (windVelocity / koef);
			};

		trees_amplitude = (fi * getWindInfluencedAmplitudeIntensity(A.trees_amplitude, A.wind_velocity, bWeatherWindInfluenceCoef)) +
			(f * getWindInfluencedAmplitudeIntensity(B.trees_amplitude, B.wind_velocity, bWeatherWindInfluenceCoef));

		clamp(trees_amplitude, 0.01f, 0.25f);

		// Dance Maniac: Grass swing wind influence
		m_cSwingDesc[0].lerp_with_wind(A.m_cSwingDesc[0], B.m_cSwingDesc[0], A, B, f);
		m_cSwingDesc[1].lerp_with_wind(A.m_cSwingDesc[1], B.m_cSwingDesc[1], A, B, f);
	}

	if (rain_density > 0.f) {
		Env->wetness_factor += (rain_density * 4.0) / 10000.f;
	}
	else
	{
		Env->wetness_factor -= 0.0001f * 2.0;
	}

	clamp(Env->wetness_factor, 0.f, 1.f);
}
 
//-----------------------------------------------------------------------------
// Environment IO
//-----------------------------------------------------------------------------
CEnvAmbient* CEnvironment::AppendEnvAmb		(const shared_str& sect)
{
	for (EnvAmbVecIt it=Ambients.begin(); it!=Ambients.end(); it++)
		if ((*it)->name().equal(sect))
			return						(*it);

	Ambients.push_back		(xr_new<CEnvAmbient>());
	Ambients.back()->load	(
		*m_ambients_config,
		*m_sound_channels_config,
		*m_effects_config,
		sect
	);
	return					(Ambients.back());
}

void	CEnvironment::mods_load			()
{
	Modifiers.clear			();
	string_path							path;
	if (FS.exist(path,"$level$","level.env_mod"))	
	{
		IReader*	fs	= FS.r_open		(path);
		u32			id	= 0;
		u32 ver		= 0x0015;
		u32 sz;

		while( 0!=(sz=fs->find_chunk(id)) )	
		{
			if(id==0 && sz==sizeof(u32))
			{
				ver				= fs->r_u32();
			}else
			{
				CEnvModifier		E;
				E.load				(fs, ver);
				Modifiers.push_back	(E);
			}
			id					++;
		}
		FS.r_close	(fs);
	}

	load_level_specific_ambients ();
}

void	CEnvironment::mods_unload		()
{
	Modifiers.clear			();
}

void    CEnvironment::load_level_specific_ambients ()
{
	const shared_str level_name = g_pGameLevel->name();

	string_path path;
	strconcat(sizeof(path), path, "environment\\ambients\\", level_name.c_str(), ".ltx");

	string_path full_path;
	CInifile* level_ambients = xr_new<CInifile>(
			FS.update_path(full_path, "$game_config$", path),
			TRUE,
			TRUE,
			FALSE);

	for ( EnvAmbVecIt I=Ambients.begin(), E=Ambients.end(); I!=E; ++I )
	{
		CEnvAmbient* ambient = *I;

		shared_str section_name = ambient->name();

		// choose a source ini file
		CInifile* source = (level_ambients && level_ambients->section_exist(section_name)) ? 
							level_ambients : m_ambients_config;


		// check and reload if needed
		if ( xr_strcmp( ambient->get_ambients_config_filename().c_str(), source->fname() ) )
		{
			ambient->destroy();
			ambient->load(*source, *m_sound_channels_config, *m_effects_config, section_name);
		}
	}

	xr_delete(level_ambients);
}

CEnvDescriptor* CEnvironment::create_descriptor	(shared_str const& identifier, CInifile* config, LPCSTR weather_name)
{
	CEnvDescriptor*	result = xr_new<CEnvDescriptor>(identifier);
	if (config)
		result->load(*this, *config, weather_name);
	return			(result);
}

void Verify(LPCSTR value, int leanght)
{
	VERIFY(length >= 4);
	VERIFY(value[length - 4] == '.');
	VERIFY(value[length - 3] == 'l');
	VERIFY(value[length - 2] == 't');
	VERIFY(value[length - 1] == 'x');
}

void CEnvironment::load_weathers		()
{
	if (!WeatherCycles.empty())
		return;

	typedef xr_vector<LPSTR>		file_list_type;
	file_list_type*					file_list = FS.file_list_open("$game_weathers$","");
	VERIFY							(file_list);

	//START_PROFILE("ENV_MISC FILELIST")
	file_list_type::const_iterator	i = file_list->begin();
	file_list_type::const_iterator	e = file_list->end();
	for ( ; i != e; ++i)
	{
		u32							length = xr_strlen(*i); Verify(*i, length);
		
 		u32							new_length = length - 4;
		LPSTR						identifier = (LPSTR)_alloca( (new_length + 1) * sizeof(char));
		Memory.mem_copy				(identifier, *i, new_length * sizeof(char));
		identifier[new_length]		= 0;
	
		LPCSTR weather_name			= identifier;
		EnvVec& env					= WeatherCycles[identifier];

		string_path					file_name;
		FS.update_path				(file_name, "$game_weathers$", identifier);
		xr_strcat					(file_name, ".ltx");
		CInifile*					config = CInifile::Create(file_name);
 
 		typedef CInifile::Root		sections_type;
		sections_type&				sections = config->sections();
		env.reserve					(sections.size());

		sections_type::const_iterator	i = sections.begin();
		sections_type::const_iterator	e = sections.end();
		for ( ; i != e; ++i)
		{
			CEnvDescriptor*			object = create_descriptor((*i)->Name, config, weather_name);
			env.push_back			(object);
		}
 
 		CInifile::Destroy			(config);
 	}
	//STOP_PROFILE

	FS.file_list_close				(file_list);


	//START_PROFILE("SORTING WEATHER ENV")
	// sorting weather envs
	EnvsMapIt _I=WeatherCycles.begin();
	EnvsMapIt _E=WeatherCycles.end();
	for (; _I!=_E; _I++)
	{
		R_ASSERT3	(_I->second.size()>1,"Environment in weather must >=2",*_I->first);
		std::sort(_I->second.begin(),_I->second.end(),sort_env_etl_pred);
	}

	//STOP_PROFILE

	R_ASSERT2	(!WeatherCycles.empty(),"Empty weathers.");
	SetWeather	((*WeatherCycles.begin()).first.c_str());
}

void CEnvironment::load_weather_effects	()
{
	if (!WeatherFXs.empty())
		return;

	typedef xr_vector<LPSTR>		file_list_type;
	file_list_type*					file_list = FS.file_list_open("$game_weather_effects$","");
	VERIFY							(file_list);

	//START_PROFILE("ENV_MISC (FX_EFFECTS) FILELIST")
	file_list_type::const_iterator	i = file_list->begin();
	file_list_type::const_iterator	e = file_list->end();
	
	for ( ; i != e; ++i) 
	{
		u32							length = xr_strlen(*i); Verify(*i, length);

		u32							new_length = length - 4;
		LPSTR						identifier = (LPSTR)_alloca((new_length + 1)*sizeof(char));
		Memory.mem_copy				(identifier, *i, new_length*sizeof(char));
		identifier[new_length]		= 0;

		LPCSTR weather_name = identifier;
		EnvVec& env					= WeatherFXs[identifier];

		string_path					file_name;
		FS.update_path				(file_name, "$game_weather_effects$", identifier);
		xr_strcat					(file_name, ".ltx");
		CInifile*					config = CInifile::Create(file_name);

		typedef CInifile::Root		sections_type;
		sections_type&				sections = config->sections();

		env.reserve					(sections.size() + 2);
		env.push_back				(create_descriptor("00:00:00", false, weather_name));

		sections_type::const_iterator	i = sections.begin();
		sections_type::const_iterator	e = sections.end();
		for ( ; i != e; ++i) 
		{
			CEnvDescriptor*			object = create_descriptor((*i)->Name, config, weather_name);
			env.push_back			(object);
		}

		CInifile::Destroy			(config);

		env.push_back				(create_descriptor("24:00:00", false, weather_name));
		env.back()->exec_time_loaded = DAY_LENGTH;

	}
	//STOP_PROFILE;
	FS.file_list_close				(file_list);


	//START_PROFILE("ENV_MISC (FX_EFFECTS) SORT")
	// sorting weather envs
	EnvsMapIt _I=WeatherFXs.begin();
	EnvsMapIt _E=WeatherFXs.end();
	for (; _I!=_E; _I++){
		R_ASSERT3	(_I->second.size()>1,"Environment in weather must >=2",*_I->first);
		std::sort	(_I->second.begin(),_I->second.end(),sort_env_etl_pred);
	}
	//STOP_PROFILE
}

void CEnvironment::load		()
{
	if (!CurrentEnv)
		create_mixer		();
	m_pRender->OnLoad();
	//tonemap					= Device.Resources->_CreateTexture("$user$tonemap");	//. hack
	if (!eff_Rain)    	
		eff_Rain 		= xr_new<CEffect_Rain>();
	if (!eff_LensFlare)	
		eff_LensFlare 	= xr_new<CLensFlare>();
	if (!eff_Thunderbolt)
		eff_Thunderbolt	= xr_new<CEffect_Thunderbolt>();
	load_weathers			();
	load_weather_effects	();
}

void CEnvironment::unload	()
{
//	START_PROFILE("Unload Weathers")

	EnvsMapIt _I,_E;
	// clear weathers
	_I		= WeatherCycles.begin();
	_E		= WeatherCycles.end();
	for (; _I!=_E; _I++){
		for (EnvIt it=_I->second.begin(); it!=_I->second.end(); it++)
			xr_delete	(*it);
	}

	WeatherCycles.clear		();
	// clear weather effect
	_I		= WeatherFXs.begin();
	_E		= WeatherFXs.end();
	for (; _I!=_E; _I++){
		for (EnvIt it=_I->second.begin(); it!=_I->second.end(); it++)
			xr_delete	(*it);
	}
	WeatherFXs.clear		();
	// clear ambient
	for (EnvAmbVecIt it=Ambients.begin(); it!=Ambients.end(); it++)
		xr_delete		(*it);
	Ambients.clear		();
	// misc
	xr_delete			(eff_Rain);
	xr_delete			(eff_LensFlare);
	xr_delete			(eff_Thunderbolt);
	CurrentWeather		= 0;
	CurrentWeatherName	= 0;
	CurrentEnv->clear	();
	Invalidate			();
	
//	STOP_PROFILE

//	START_PROFILE("Render OnUnload")
	m_pRender->OnUnload	();
//	STOP_PROFILE;

//	tonemap				= 0;
}

void CEnvironment::OnDisconnect()
{
	//unload();
	//load();
}
