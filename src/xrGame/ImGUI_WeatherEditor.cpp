#include "stdafx.h"
#include "../../xrEngine/Environment.h"
#include "../../xrEngine/IGame_Level.h"
#include "../../xrEngine/thunderbolt.h"
#include "../../xrEngine/xr_efflensflare.h"
#include "../../xrEngine/x_ray.h"
#include "GamePersistent.h"
#include "Level.h"
#include "ai_space.h"
#include "../xrServerEntities/script_engine.h"

#include "ImGUI_Loader.h"

#pragma warning(disable:4995)
#include <imgui.h>
#include "imgui_internal.h"
#pragma warning(default:4995)

Fvector convert(const Fvector& v)
{
	Fvector result;
	result.set(v.z, v.y, v.x);
	return result;
}

Fvector4 convert(const Fvector4& v)
{
	Fvector4 result;
	result.set(v.z, v.y, v.x, v.w);
	return result;
}

bool enumCycle(void* data, int idx, const char** item)
{
	xr_vector<shared_str>* cycles = (xr_vector<shared_str>*)data;
	*item = (*cycles)[idx].c_str();
	return true;
}

bool enumWeather(void* data, int idx, const char** item)
{
	xr_vector<CEnvDescriptor*>* envs = (xr_vector<CEnvDescriptor*>*)data;
	*item = (*envs)[idx]->m_identifier.c_str();
	return true;
}

const char* empty = "";
bool enumIniWithEmpty(void* data, int idx, const char** item)
{
	if (idx == 0)
		*item = empty;
	else
	{
		CInifile* ini = (CInifile*)data;
		*item = ini->sections()[idx - 1]->Name.c_str();
	}

	return true;
}

bool enumIni(void* data, int idx, const char** item)
{
	CInifile* ini = (CInifile*)data;
	*item = ini->sections()[idx]->Name.c_str();
	return true;
}

bool getScriptWeather()
{
	luabind::object benchmark = ai().script_engine().name_space("benchmark");
	return benchmark["weather"].type() == LUA_TBOOLEAN ? !luabind::object_cast<bool>(benchmark["weather"]) : true;
}

void setScriptWeather(bool b)
{
	luabind::object benchmark = ai().script_engine().name_space("benchmark");
	benchmark["weather"] = !b;
}

xr_set<shared_str> modifiedWeathers;

void saveWeather(shared_str name, const xr_vector<CEnvDescriptor*>& env)
{
	CInifile f(nullptr, FALSE, FALSE, FALSE);

	for (auto el : env)
	{
		if (el->env_ambient)
			f.w_string(el->m_identifier.c_str(), "ambient", el->env_ambient->name().c_str());

		f.w_fvector3(el->m_identifier.c_str(), "ambient_color", el->ambient);
		f.w_fvector4(el->m_identifier.c_str(), "clouds_color", el->clouds_color);
		f.w_string(el->m_identifier.c_str(), "clouds_texture", el->clouds_texture_name.c_str());
		f.w_float(el->m_identifier.c_str(), "far_plane", el->far_plane);
		f.w_float(el->m_identifier.c_str(), "fog_distance", el->fog_distance);
		f.w_float(el->m_identifier.c_str(), "fog_density", el->fog_density);
		f.w_fvector3(el->m_identifier.c_str(), "fog_color", el->fog_color);
		f.w_fvector3(el->m_identifier.c_str(), "rain_color", el->rain_color);
		f.w_float(el->m_identifier.c_str(), "rain_density", el->rain_density);
		f.w_fvector3(el->m_identifier.c_str(), "sky_color", el->sky_color);
		f.w_float(el->m_identifier.c_str(), "sky_rotation", rad2deg(el->sky_rotation));
		f.w_string(el->m_identifier.c_str(), "sky_texture", el->sky_texture_name.c_str());
		f.w_fvector3(el->m_identifier.c_str(), "sun_color", el->sun_color);
		f.w_float(el->m_identifier.c_str(), "sun_shafts_intensity", el->m_fSunShaftsIntensity);
		f.w_string(el->m_identifier.c_str(), "sun", el->lens_flare_id.c_str());
		f.w_string(el->m_identifier.c_str(), "thunderbolt_collection", el->tb_id.c_str());
		f.w_float(el->m_identifier.c_str(), "thunderbolt_duration", el->bolt_duration);
		f.w_float(el->m_identifier.c_str(), "thunderbolt_period", el->bolt_period);
		f.w_float(el->m_identifier.c_str(), "water_intensity", el->m_fWaterIntensity);
		f.w_float(el->m_identifier.c_str(), "wind_direction", rad2deg(el->wind_direction));
		f.w_float(el->m_identifier.c_str(), "wind_velocity", el->wind_velocity);
		f.w_fvector4(el->m_identifier.c_str(), "hemisphere_color", el->hemi_color);
		f.w_float(el->m_identifier.c_str(), "sun_altitude", rad2deg(el->sun_dir.getH()));
		f.w_float(el->m_identifier.c_str(), "sun_longitude", rad2deg(el->sun_dir.getP()));
		f.w_float(el->m_identifier.c_str(), "tree_amplitude_intensity", el->trees_amplitude);
		f.w_float(el->m_identifier.c_str(), "aurora_intensity", el->m_fAuroraIntensity);
		f.w_float(el->m_identifier.c_str(), "aurora_gradient_stretch", el->m_fAuroraGradientStretch);
		f.w_fvector3(el->m_identifier.c_str(), "aurora_color", el->aurora_color);
		f.w_fvector4(el->m_identifier.c_str(), "aurora_color_1", el->aurora_color_1);
		f.w_fvector4(el->m_identifier.c_str(), "aurora_color_2", el->aurora_color_2);
		f.w_fvector4(el->m_identifier.c_str(), "aurora_color_3", el->aurora_color_3);
		f.w_fvector4(el->m_identifier.c_str(), "aurora_color_4", el->aurora_color_4);
		f.w_fvector4(el->m_identifier.c_str(), "aurora_color_5", el->aurora_color_5);
		f.w_float(el->m_identifier.c_str(), "swing_normal_amp1", el->m_cSwingDesc[0].amp1);
		f.w_float(el->m_identifier.c_str(), "swing_normal_amp2", el->m_cSwingDesc[0].amp2);
		f.w_float(el->m_identifier.c_str(), "swing_normal_rot1", el->m_cSwingDesc[0].rot1);
		f.w_float(el->m_identifier.c_str(), "swing_normal_rot2", el->m_cSwingDesc[0].rot2);
		f.w_float(el->m_identifier.c_str(), "swing_normal_speed", el->m_cSwingDesc[0].speed);
		f.w_float(el->m_identifier.c_str(), "swing_fast_amp1", el->m_cSwingDesc[1].amp1);
		f.w_float(el->m_identifier.c_str(), "swing_fast_amp2", el->m_cSwingDesc[1].amp2);
		f.w_float(el->m_identifier.c_str(), "swing_fast_rot1", el->m_cSwingDesc[1].rot1);
		f.w_float(el->m_identifier.c_str(), "swing_fast_rot2", el->m_cSwingDesc[1].rot2);
		f.w_float(el->m_identifier.c_str(), "swing_fast_speed", el->m_cSwingDesc[1].speed);
	}

	string_path fileName;
	FS.update_path(fileName, "$game_weathers$", name.c_str());
	strconcat(sizeof(fileName), fileName, fileName, ".ltx");
	f.save_as(fileName);

	Msg("Saving as File : %s", fileName);
}

void nextTexture(char* tex, int texSize, int offset)
{
	string_path dir, fn;
	_splitpath(tex, nullptr, dir, fn, nullptr);
	strconcat(sizeof(fn), fn, fn, ".dds");
	xr_vector<LPSTR>* files = FS.file_list_open("$game_textures$", dir, FS_ListFiles);

	if (!files)		return;

	size_t index = 0;
	for (size_t i = 0; i != files->size(); i++)
	{
		if (strcmp((*files)[i], fn) == 0)
		{
			index = i;
			break;
		}
	}

	size_t newIndex = index;
	while (true)
	{
		newIndex = (newIndex + offset + files->size()) % files->size();

		if (strstr((*files)[newIndex], "#small") == nullptr && strstr((*files)[newIndex], ".thm") == nullptr)
			break;
	}

	string_path newFn;
	_splitpath((*files)[newIndex], nullptr, nullptr, newFn, nullptr);
	strconcat(texSize, tex, dir, newFn);
	FS.file_list_close(files);
}

// Dance Maniac: Fixed ListBox
bool ImGui_ListBox(const char* label, int* current_item, bool(*items_getter)(void*, int, const char**), void* data,
	int items_count, const ImVec2& size_arg = ImVec2(0, 0))
{
	if (!ImGui::BeginListBox(label, size_arg))
		return false;

	bool value_changed = false;
	ImGuiListClipper clipper;
	clipper.Begin(items_count);

	while (clipper.Step())
	{
		for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
		{
			const bool item_selected = (i == *current_item);
			const char* item_text;
			if (!items_getter(data, i, &item_text))
				item_text = "*Unknown item*";

			ImGui::PushID(i);
			if (ImGui::Selectable(item_text, item_selected))
			{
				*current_item = i;
				value_changed = true;
			}
			ImGui::PopID();
		}
	}

	ImGui::EndListBox();
	return value_changed;
}

////////////////////////////////////////////////////////////////////////////////////////////////////
// from https://www.strchr.com/natural_sorting
////////////////////////////////////////////////////////////////////////////////////////////////////

int count_digits(const char* s)
{
	const char* p = s;

	while (isdigit(*p))
		p++;

	return (int)(p - s);
}

int compare_naturally(const void* a_ptr, const void* b_ptr)
{
	const char* a = (const char*)a_ptr;
	const char* b = (const char*)b_ptr;

	for (;;)
	{
		if (isdigit(*a) && isdigit(*b))
		{
			int a_count = count_digits(a);
			int diff = a_count - count_digits(b);

			if (diff)
				return diff;

			diff = memcmp(a, b, a_count);

			if (diff)
				return diff;

			a += a_count;
			b += a_count;
		}

		if (*a != *b)
			return *a - *b;
		if (*a == '\0')
			return 0;

		a++, b++;
	}
}

////////////////////////////////////////////////////////////////////////////////////////////////////

LPCSTR GetString(shared_str& str)
{
	return str.c_str() != 0 ? str.c_str() : "";
}

bool editTexture(const char* label, shared_str& texName)
{
	char tex[100];
	strncpy(tex, GetString(texName), 100);
	bool changed = false;
	static shared_str prevValue;
	ImGui::PushID(label);

	if (ImGui::InputText("", tex, 100))
	{
		texName = tex;
		changed = true;
	}
	ImGui::SameLine();

	if (ImGui::Button("..."))
	{
		ImGui::OpenPopup("Choose texture");
		prevValue = texName;
	}

	ImGui::SameLine();
	ImGui::Text(label);
	ImGui::SetNextWindowSize(ImVec2(250, 400), ImGuiCond_FirstUseEver);

	if (ImGui::BeginPopupModal("Choose texture", NULL, 0))
	{
		string_path dir, fn;
		_splitpath(tex, nullptr, dir, fn, nullptr);
		strconcat(sizeof(fn), fn, fn, ".dds");
		static xr_map<xr_string, xr_vector<xr_string>> dirs;
		auto filtered = dirs[dir];

		if (filtered.empty())
		{
			xr_vector<LPSTR>* files = FS.file_list_open("$game_textures$", dir, FS_ListFiles);

			if (files)
			{
				filtered.resize(files->size());
				auto e = std::copy_if(files->begin(), files->end(), filtered.begin(),
					[](auto x) { return strstr(x, "#small") == nullptr && strstr(x, ".thm") == nullptr; });
				filtered.resize(e - filtered.begin());
				std::sort(filtered.begin(), filtered.end(),
					[](auto a, auto b) { return compare_naturally(a.c_str(), b.c_str()) < 0; });
				dirs[dir] = filtered;
			}

			FS.file_list_close(files);
		}

		int cur = -1;
		for (size_t i = 0; i != filtered.size(); i++)
		{
			if (filtered[i] == fn)
			{
				cur = i;
				break;
			}
		}

		if (ImGui_ListBox("", &cur,
			[](void* data, int idx, const char** out_text) -> bool {
				xr_vector<xr_string>* textures = (xr_vector<xr_string>*)data;
				*out_text = (*textures)[idx].c_str();
				return true;
			},
			&filtered, filtered.size(), ImVec2(-1.0f, -20.0f))) {
			string_path newFn;
			_splitpath(filtered[cur].c_str(), nullptr, nullptr, newFn, nullptr);
			strconcat(100, tex, dir, newFn);
			texName = tex;
			changed = true;
		}

		if (ImGui::Button("OK", ImVec2(120, 0)))
		{
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();
		if (ImGui::Button("Cancel", ImVec2(120, 0)))
		{
			ImGui::CloseCurrentPopup();
			string_path newFn;
			_splitpath(GetString(prevValue), nullptr, nullptr, newFn, nullptr);
			strconcat(100, tex, dir, newFn);
			texName = tex;
			changed = true;
		}
		ImGui::EndPopup();
	}
	ImGui::PopID();

	return changed;
}

float editor_altitude = 0.f;
float editor_longitude = 0.f;
ENGINE_API extern int CurrentEditing;

extern int MaximalDistanceWeather;

// Dance Maniac: Fixed editor work & code style
void ShowWeatherEditor()
{
	if (!ImGui::BeginChild(modifiedWeathers.empty() ? "Weather###Weather" : "Weather*###Weather")) { ImGui::EndChild(); return; }

	CEnvironment& env	= GamePersistent().Environment();
	CEnvDescriptor* cur = env.Current[0];

	if (!cur)			return;
	if (env.bWFX)		return;

	bool checking = CurrentEditing;
	ImGui::Checkbox(OBFUSCATE_STR(u8"Заблокировать погоду от сервера (Необходимо для настройки пагоды !)"), &checking);
	CurrentEditing = checking;

	u64 time = Level().GetEnvironmentGameTime() / 1000;
	ImGui::Text("Time: %02d:%02d:%02d", int(time / (60 * 60) % 24), int(time / 60 % 60), int(time % 60));
	
	float time_factor = Level().GetGameTimeFactor();

	if (ImGui::SliderFloat(OBFUSCATE_STR("Time factor"), &time_factor, 0.0f, 1000.0f, "%.3f", 2.0f))
	{
		NET_Packet packet;
		Game().u_EventGen(packet, GE_GAME_EVENT, -1);
		packet.w_u16(GAME_EVENT_WEATHER);
		packet.w_u8(0);
		packet.w_float(time_factor);
		Game().u_EventSend(packet);
	}

	xr_vector<shared_str> cycles;
	int selected_iCycle = -1;

	for (const auto& el : env.WeatherCycles)
	{
		cycles.push_back(el.first);

		if (el.first == env.CurrentWeatherName)
			selected_iCycle = cycles.size() - 1;
	}

	ImGui::Text(OBFUSCATE_STR("Main parameters"));

	if (ImGui::Button(OBFUSCATE_STR("Weather Invalidate")))
		env.Invalidate();

	// if (ImGui::Button(OBFUSCATE_STR("Atmosfear 3 Options (Server)")))
	// {
	// 	SafeFunctor<void>	funct;
	// 	ai().script_engine().functor(OBFUSCATE_STR("atmosfear.OnButton_af_options_clicked"), funct);
	// 	funct();
	// }

	bool update_itudes = false;

	if (ImGui::Combo(OBFUSCATE_STR("Weather cycle"), &selected_iCycle, enumCycle, &cycles, env.WeatherCycles.size()))
	{
		Msg("--- Update Weather to : %s", cycles[selected_iCycle].c_str());

		if (OnClient() && CurrentEditing == 0)
		{
			NET_Packet packet;
			Game().u_EventGen(packet, GE_GAME_EVENT, -1);
			packet.w_u16(GAME_EVENT_WEATHER);
			packet.w_u8(1); // CLIENT WEATHER UPDATE	
			packet.w_stringZ(cycles[selected_iCycle].c_str());
			Game().u_EventSend(packet);

			env.SetWeather(cycles[selected_iCycle], true);
		}
		else
			env.SetWeather(cycles[selected_iCycle], true);

		update_itudes = true;
	}

	int selected_weather_time = -1;
	for (int i = 0; i != env.CurrentWeather->size(); i++)
	{
		if (cur->m_identifier == env.CurrentWeather->at(i)->m_identifier)
			selected_weather_time = i;
	}

	if (ImGui::Combo(OBFUSCATE_STR("Current section"), &selected_weather_time, enumWeather, env.CurrentWeather, env.CurrentWeather->size()))
	{
		if (CurrentEditing == 0)
		{
			shared_str envtime = env.CurrentWeather->at(selected_weather_time)->m_identifier;
			NET_Packet packet;
			Game().u_EventGen(packet, GE_GAME_EVENT, -1);
			packet.w_u16(GAME_EVENT_WEATHER);
			packet.w_u8(2); // CLIENT TIME WEATHER
			packet.w_stringZ(envtime);
			packet.w_float(time_factor);
			Game().u_EventSend(packet);
		}
		else
		{
			float tf = Level().GetGameTimeFactor();

			env.SetGameTime(env.CurrentWeather->at(selected_weather_time)->exec_time + 0.5f, tf);
			time = time / (24 * 60 * 60) * 24 * 60 * 60 * 1000;
			time += u64(env.CurrentWeather->at(selected_weather_time)->exec_time * 1000 + 0.5f);
			g_pGameLevel->SetEnvironmentGameTimeFactor(time, tf);
			env.SetWeather(cycles[selected_iCycle], true);
			update_itudes = true;
		}
	}

	static bool b = getScriptWeather();

	if (ImGui::Checkbox(OBFUSCATE_STR("Script weather"), &b))		setScriptWeather(b);

	ImGui::Separator();

	bool changed = false;
	int selected_amb = -1;

	for (int i = 0; i != env.m_ambients_config->sections().size(); i++)
	{
		if (cur->env_ambient->name() == env.m_ambients_config->sections()[i]->Name)
			selected_amb = i;
	}

	ImGui::Text(OBFUSCATE_STR("Ambient light parameters"));

	if (ImGui::Combo(OBFUSCATE_STR("ambient"), &selected_amb, enumIni, env.m_ambients_config, env.m_ambients_config->sections().size()))
	{
		cur->env_ambient = env.AppendEnvAmb(env.m_ambients_config->sections()[selected_amb]->Name);
		changed = true;
	}

	if (ImGui::ColorEdit3(OBFUSCATE_STR("ambient_color"), (float*)&cur->ambient))										changed = true;

	ImGui::Text(OBFUSCATE_STR("Clouds parameters"));

	if (ImGui::ColorEdit4(OBFUSCATE_STR("clouds_color"), (float*)&cur->clouds_color, ImGuiColorEditFlags_AlphaBar))		changed = true;

	char buf[100];
	if (editTexture(OBFUSCATE_STR("clouds_texture"), cur->clouds_texture_name))
	{
		cur->on_device_create();
		changed = true;
	}

	ImGui::Text(OBFUSCATE_STR("Fog parameters"));

	if (ImGui::SliderFloat(OBFUSCATE_STR("far_plane"), &cur->far_plane, 0.01f, 1000.0f))								changed = true;
	if (ImGui::SliderFloat(OBFUSCATE_STR("fog_distance"), &cur->fog_distance, 0.0f, 1000.0f))							changed = true;
	if (ImGui::SliderFloat(OBFUSCATE_STR("fog_density"), &cur->fog_density, 0.0f, 10.0f))								changed = true;
	if (ImGui::ColorEdit3(OBFUSCATE_STR("fog_color"), (float*)&cur->fog_color))											changed = true;

	ImGui::Text(OBFUSCATE_STR("Visibility distance"));

	if (ImGui::SliderInt(OBFUSCATE_STR("environment_distance"), &MaximalDistanceWeather, 30, 1000))						changed = true;
	if (ImGui::SliderFloat(OBFUSCATE_STR("vis_distance"), &psVisDistance, 0.4f, 3.0f))									changed = true;

	ImGui::Text(OBFUSCATE_STR("Hemi parameters"));

	if (ImGui::ColorEdit4(OBFUSCATE_STR("hemisphere_color"), (float*)&cur->hemi_color, ImGuiColorEditFlags_AlphaBar))	changed = true;

	ImGui::Text(OBFUSCATE_STR("Rain parameters"));

	if (ImGui::SliderFloat(OBFUSCATE_STR("rain_density"), &cur->rain_density, 0.0f, 10.0f))								changed = true;
	if (ImGui::ColorEdit3(OBFUSCATE_STR("rain_color"), (float*)&cur->rain_color))										changed = true;

	ImGui::Text(OBFUSCATE_STR("Sky parameters"));

	if (ImGui::ColorEdit3(OBFUSCATE_STR("sky_color"), (float*)&cur->sky_color))											changed = true;
 	if (ImGui::SliderFloat(OBFUSCATE_STR("sky_rotation"), &cur->sky_rotation, 0.0f, 6.28318f))							changed = true;

	if (editTexture(OBFUSCATE_STR("sky_texture"), cur->sky_texture_name))
	{
		strconcat(sizeof(buf), buf, GetString(cur->sky_texture_name), "#small");
		cur->sky_texture_env_name = buf;
		cur->on_device_create();
		changed = true;
	}

	ImGui::Text(OBFUSCATE_STR("Sun parameters"));

	int selected_suns = -1;
	for (int i = 0; i != env.m_suns_config->sections().size(); i++)
	{
		if (cur->lens_flare_id == env.m_suns_config->sections()[i]->Name)
			selected_suns = i;
	}

	if (ImGui::Combo(OBFUSCATE_STR("sun"), &selected_suns, enumIni, env.m_suns_config, env.m_suns_config->sections().size()))
	{
		cur->lens_flare_id
			= env.eff_LensFlare->AppendDef(env, env.m_suns_config, env.m_suns_config->sections()[selected_suns]->Name.c_str());
		env.eff_LensFlare->Invalidate();
		changed = true;
	}

	if (ImGui::ColorEdit3(OBFUSCATE_STR("sun_color"), (float*)&cur->sun_color))									changed = true;

	if (update_itudes)
	{
		update_itudes = false;
		cur->sun_dir.getHP(editor_longitude, editor_altitude);
	}

	if (ImGui::SliderFloat(OBFUSCATE_STR("sun_altitude"), &editor_altitude, -360.0f, 360.0f))
	{
		changed = true;
		cur->sun_dir.setHP(deg2rad(editor_longitude), deg2rad(editor_altitude));
	}

	if (ImGui::SliderFloat(OBFUSCATE_STR("sun_longitude"), &editor_longitude, -360.0f, 360.0f))
	{
		changed = true;
		cur->sun_dir.setHP(deg2rad(editor_longitude), deg2rad(editor_altitude));
	}

	if (ImGui::SliderFloat(OBFUSCATE_STR("sun_shafts_intensity"), &cur->m_fSunShaftsIntensity, 0.0f, 2.0f))		changed = true;

	int sel_thunderbolt = 0;
	for (int i = 0; i != env.m_thunderbolt_collections_config->sections().size(); i++)
	{
		if (cur->tb_id == env.m_thunderbolt_collections_config->sections()[i]->Name)
			sel_thunderbolt = i + 1;
	}

	ImGui::Text(OBFUSCATE_STR("Thunder bolt parameters"));

	if (ImGui::Combo(OBFUSCATE_STR("thunderbolt_collection"), &sel_thunderbolt, enumIniWithEmpty, env.m_thunderbolt_collections_config, env.m_thunderbolt_collections_config->sections().size() + 1))
	{
		cur->tb_id = (sel_thunderbolt == 0)
			? env.eff_Thunderbolt->AppendDef(env, env.m_thunderbolt_collections_config, env.m_thunderbolts_config, "")
			: env.eff_Thunderbolt->AppendDef(env, env.m_thunderbolt_collections_config, env.m_thunderbolts_config,
				env.m_thunderbolt_collections_config->sections()[sel_thunderbolt - 1]->Name.c_str());
		changed = true;
	}

	if (ImGui::SliderFloat(OBFUSCATE_STR("thunderbolt_duration"), &cur->bolt_duration, 0.0f, 2.0f))							changed = true;
	if (ImGui::SliderFloat(OBFUSCATE_STR("thunderbolt_period"), &cur->bolt_period, 0.0f, 10.0f))							changed = true;

	ImGui::Text(OBFUSCATE_STR("Water parameters"));

	if (ImGui::SliderFloat(OBFUSCATE_STR("water_intensity"), &cur->m_fWaterIntensity, 0.0f, 2.0f))							changed = true;

	ImGui::Text(OBFUSCATE_STR("Wind parameters"));

	if (ImGui::SliderFloat(OBFUSCATE_STR("wind_velocity"), &cur->wind_velocity, 0.0f, 100.0f))								changed = true;
	if (ImGui::SliderFloat(OBFUSCATE_STR("wind_direction"), &cur->wind_direction, 0.0f, 360.0f))							changed = true;

	// Dance Maniac: For manual mode only
	if (fis_zero(bWeatherWindInfluenceCoef))
	{
		ImGui::Text(OBFUSCATE_STR("Trees parameters"));

		if (ImGui::SliderFloat(OBFUSCATE_STR("trees_amplitude_intensity"), &cur->trees_amplitude, 0.01f, 0.250f))			changed = true;
		
		ImGui::Text(OBFUSCATE_STR("Grass swing parameters"));

		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_normal_amp1"), &cur->m_cSwingDesc[0].amp1, 0.0f, 10.0f))				changed = true;
		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_normal_amp2"), &cur->m_cSwingDesc[0].amp2, 0.0f, 10.0f))				changed = true;
		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_normal_rot1"), &cur->m_cSwingDesc[0].rot1, 0.0f, 300.0f))				changed = true;
		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_normal_rot2"), &cur->m_cSwingDesc[0].rot2, 0.0f, 300.0f))				changed = true;
		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_normal_speed"), &cur->m_cSwingDesc[0].speed, 0.0f, 10.0f))				changed = true;
		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_fast_amp1"), &cur->m_cSwingDesc[1].amp1, 0.0f, 10.0f))					changed = true;
		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_fast_amp2"), &cur->m_cSwingDesc[1].amp2, 0.0f, 10.0f))					changed = true;
		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_fast_rot1"), &cur->m_cSwingDesc[1].rot1, 0.0f, 300.0f))					changed = true;
		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_fast_rot2"), &cur->m_cSwingDesc[1].rot2, 0.0f, 300.0f))					changed = true;
		if (ImGui::SliderFloat(OBFUSCATE_STR("swing_fast_speed"), &cur->m_cSwingDesc[1].speed, 0.0f, 10.0f))				changed = true;
	}

	ImGui::Text(OBFUSCATE_STR("Other parameters"));

	if (ImGui::SliderFloat(OBFUSCATE_STR("aurora_intensity"), &cur->m_fAuroraIntensity, 0.0f, 1.0f))						changed = true;
	if (ImGui::SliderFloat(OBFUSCATE_STR("aurora_gradient_stretch"), &cur->m_fAuroraGradientStretch, 0.0f, 6.0f))			changed = true;
 	if (ImGui::ColorEdit3(OBFUSCATE_STR("aurora_color"), (float*)&cur->aurora_color))										changed = true;
	if (ImGui::ColorEdit4(OBFUSCATE_STR("aurora_color_1"), (float*)&cur->aurora_color_1))									changed = true;
	if (ImGui::ColorEdit4(OBFUSCATE_STR("aurora_color_2"), (float*)&cur->aurora_color_2))									changed = true;
	if (ImGui::ColorEdit4(OBFUSCATE_STR("aurora_color_3"), (float*)&cur->aurora_color_3))									changed = true;
	if (ImGui::ColorEdit4(OBFUSCATE_STR("aurora_color_4"), (float*)&cur->aurora_color_4))									changed = true;
	if (ImGui::ColorEdit4(OBFUSCATE_STR("aurora_color_5"), (float*)&cur->aurora_color_5))									changed = true;

	if (changed)
		modifiedWeathers.insert(env.CurrentWeatherName);

	if (ImGui::Button(OBFUSCATE_STR("Save")))
	{
		for (auto name : modifiedWeathers)
			saveWeather(name, env.WeatherCycles[name]);

		modifiedWeathers.clear();
	}

	ImGui::EndChild();
}