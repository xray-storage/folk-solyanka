#include "stdafx.h"
#pragma warning(disable: 4995)
#pragma warning(disable:4996)

#include "SoundRender_Core.h"
#include "SoundRender_Source.h"

#include "optick/optick.h"

bool CSoundRender_Core::source_exist(LPCSTR name)
{
	auto IT = s_sources_exist.find(std::string(name));
	bool isExist = IT != s_sources_exist.end();

	if (isExist)
		return true;
	else
	{
		string256 tmp;
		sprintf_s(tmp, "%s.ogg", name);

		string_path p;
		FS.update_path(p, "$game_sounds$", tmp);

		bool isExistFS = FS.exist(p);
		// Msg("Sound: %s | exist: %u", p, isExistFS);
		return isExistFS;
	}
}
 
void CSoundRender_Core::prefetch_sounds()
{
	if (smdDedicatedServer)		return;

	Msg("Starting Prefetching Sounds (NPC SOUNDS) ");

	auto sounds_pathes = pSettings->r_section("prefetch_sounds_path").Data;

	FS_FileSet setFiles;
	FS.file_list(setFiles, "$game_sounds$", FS_ListFiles);

	xr_vector<shared_str> files;
	for (auto P : setFiles)
	{
		auto it = std::find_if(sounds_pathes.begin(), sounds_pathes.end(), [&](CInifile::Item item) {return strstr(P.name.c_str(), *item.first) != 0; });
		if (it != sounds_pathes.end())
			files.push_back(P.name.c_str());

		string256 id;
		xr_strcpy(id, P.name.c_str());
		_strlwr(id);
		if (strext(id))
			*strext(id) = 0;

		std::string key = id;
		s_sources_exist[key] = true;
	}

 	{
		log_vminfo();

		u32 CountPrefethed = 0;
		CTimer t; t.Start();
		for (auto P : files)
		{
			string256 id;
			xr_strcpy(id, *P);
			_strlwr(id);
			if (strext(id))
				*strext(id) = 0;

			std::string key = id;
			auto it = s_sources_hash.find(key);
			if (it != s_sources_hash.end())
				continue;

			CSoundRender_Source* S = xr_new<CSoundRender_Source>();
			S->load(id);
			s_sources_hash[key] = S;
			CountPrefethed++;
		}

		Msg("Loading Prefetch Sounds: %u size | %u MS", CountPrefethed, t.GetElapsed_ms());

		log_vminfo();
	}
}

void CSoundRender_Core::clear_sources()
{
	// remove sources
	for (auto& s : s_sources_hash)
		s.second = nullptr;
	s_sources_hash.clear();
}

CSoundRender_Source* CSoundRender_Core::i_create_source(LPCSTR name)
{
	// Search
	string256			id;
	xr_strcpy(id, name);
	_strlwr(id);
	if (strext(id))
		*strext(id) = 0;

	std::string key = id;

  	auto it = s_sources_hash.find(key);
	if (it != s_sources_hash.end())
		return it->second;
 
	CSoundRender_Source* S = nullptr;

	// Load a _new one
	S = xr_new<CSoundRender_Source>();
	S->load(id);
	s_sources_hash[key] = S;

	return S;
}

void					CSoundRender_Core::i_destroy_source(CSoundRender_Source* S)
{
	// No actual destroy at all
}

 