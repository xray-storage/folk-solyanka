#pragma once
#define RGBAColor(r,g,b,a) r/(float)255, g/(float)255, b/(float)255, a/(float)255


#ifdef DEDICATED_SERVER
#include "AccountData.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_video.h>
class CAppInfo
{
public:
	SDL_Window* Window = nullptr;
};

extern CAppInfo g_AppInfo;

// Основной рендер UI
void RenderMainUI();


// Randomizer Themes

// new Console
struct AccountUser
{
	string256 user;
	string256 password;
	bool admin;
	bool leader;
};
#endif 

// Get Log
struct ImVec4;
const ImVec4 getLogColor_new(char* text);
void GetChanges(xr_vector<shared_str>& str);
void ClearLogFiles();

// Initialize Console UI
void ImGui_InitializeStyle();
void BlackTheme();
void RedTheme();

// Randomize
void RandomizeImGuiTheme( );
void ApplyRGBTheme(float R, float G, float B);

// Parrams
static u32 m_last_update_ticks = 0;

static bool OnlyAdmin = false;
static bool OnlySpawn = false;
static bool OnlySound = false;
static bool OnlyNet = false;
  
// Parrams xrGame
extern u64  LuaMemoryAfterGC;
extern int  ConsolePeriod;
extern bool  UseUsefull;

// Start Capture
extern bool StartCapture;
extern bool AlifeSwitchOriginal;
extern bool SquadLuaEnabled;
extern bool g_dedicated_enable_60_fps;


// Log
extern xr_string toUtf8(const char* s);