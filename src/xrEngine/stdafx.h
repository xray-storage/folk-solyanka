#pragma once


#include "../xrCore/xrCore.h"

#include "optick/optick.h"

#define SETUP_PROFILER

#ifdef SETUP_PROFILER
#	define EVENT_PUSH(a)		OPTICK_PUSH(a)
#	define EVENT_POP			OPTICK_POP()

#	define START_PROFILE(a) {   OPTICK_EVENT(a) 
#	define STOP_PROFILE			OPTICK_POP() }
#	define START_FRAME(a)		OPTICK_FRAME(a)
#else 
#	define EVENT_PUSH(a)		
#	define EVENT_POP			 
#	define START_PROFILE(a) {
#	define STOP_PROFILE		}
#	define START_FRAME(a)	 
#endif


#include "../Include/xrAPI/xrAPI.h"
 
#pragma warning(disable:4995)
#include <d3d9.h>
#pragma warning(default:4995)

// you must define ENGINE_BUILD then building the engine itself
// and not define it if you are about to build DLL
#define DLL_API			
#define ENGINE_API	
#define ECORE_API

// Our headers
#include "EngineExternal.h"
#include "engine.h"
#include "defines.h"
#ifndef NO_XRLOG
#include "../xrcore/log.h"
#endif
#include "device.h"
#include "../xrcore/fs.h"

#include "../xrcdb/xrXRC.h"

#include "../xrSound/sound.h"

extern ENGINE_API CInifile *pGameIni;
 
#if	!defined(DEBUG) || defined(FORCE_NO_EXCEPTIONS)
//#	define LUABIND_NO_ERROR_CHECKING
//#	define LUABIND_NO_EXCEPTIONS
#	define BOOST_NO_EXCEPTIONS
#endif

#define LUABIND_DONT_COPY_STRINGS

#define READ_IF_EXISTS(ltx,method,section,name,default_value)\
	(((ltx)->line_exist(section, name)) ? ((ltx)->method(section, name)) : (default_value))

 