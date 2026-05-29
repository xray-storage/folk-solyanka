#pragma once

//. #define MOD_COMPRESS
#pragma warning(disable: 4995)
#pragma warning(disable: 4996)

#include "../../xrcore/xrCore.h"
#include <mmsystem.h>

#include <io.h>
#include <direct.h>
#include <fcntl.h>
#include <sys\stat.h>
#include <malloc.h>


#include "zlib/zlib-ng.h"
#pragma comment(lib, "zlibstatic-ng.lib")


#pragma comment	(lib,"xrCore.lib")
#pragma comment	(lib,"winmm")