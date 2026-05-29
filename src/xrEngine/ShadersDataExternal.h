#pragma once

class ENGINE_API ShadersDataExternal
{
public:
	struct act_dat
	{
		float health;
		float stamina;
		float bleeding;
		BOOL helmet;

		act_dat()
		{
			helmet = false;
			health	= 0;
			stamina	= 0;
			bleeding	= 0;
		}
	};

	struct pda_data
	{
		float pda_display_factor;
		float pda_psy_influence;
		float pda_displaybrightness;

		pda_data()
		{
			pda_display_factor = 0;
			pda_psy_influence  = 0;
			pda_displaybrightness = 0;
		}
	};

	struct nv_data
	{
		float lum_factor;

		nv_data() { lum_factor = 0; }
	};


	act_dat  actor_data;
	pda_data pda_shader_data;
	nv_data  nv_shader_data;


	Fvector4 hud_params_gs;
	Fvector4 zoom_deviation;
	Fvector4 effects;
	Fvector4 actor_params;

	Fmatrix m_script_params; // Матрица, значения которой доступны из Lua
	Fvector4 hud_params;     // [zoom_rotate_factor, secondVP_zoom_factor, NULL, NULL] - Параметры худа оружия
	Fvector4 m_blender_mode; // x\y = [0 - default, 1 - night vision, 2 - thermo vision, ... см. common.h] - Режимы рендеринга
							 // x - основной вьюпорт, y - второй вьюпорт, z = ?, w = [0 - идёт рендер обычного объекта, 1 - идёт рендер детальных объектов (трава, мусор)]

	Fvector4 hud_fov_params;

	ShadersDataExternal()
	{
		hud_fov_params.set(0,0,0,0);

		hud_params.set(0.f, 0.f, 0.f, 0.f);
		zoom_deviation.set(0.f, 0.f, 0.f, 0.f);
		effects.set(0.f, 0.f, 0.f, 0.f);
		actor_params.set(0.f, 0.f, 0.f, 0.f);

	    m_script_params = Fmatrix();
 		m_blender_mode.set(0.f, 0.f, 0.f, 0.f);
	};

};

