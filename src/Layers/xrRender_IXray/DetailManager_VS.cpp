#include "stdafx.h"
#include "DetailManager.h"

#include "../../xrEngine/IGame_Persistent.h"
#include "../../xrEngine/Environment.h"

#include "xrRenderDX10/dx10BufferUtils.h"

const int quant = 16384;

static D3DVERTEXELEMENT9 dwDecl[] =
{
	{ 0, 0,  D3DDECLTYPE_FLOAT3,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_POSITION,	0 },	// pos
	{ 0, 12, D3DDECLTYPE_SHORT4,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_TEXCOORD,	0 },	// uv
	D3DDECL_END()
};

#pragma pack(push,1)
struct	vertHW
{
	float		x, y, z;
	short		u, v, t, mid;
};
#pragma pack(pop)

short QC(float v)
{
	int t = iFloor(v * float(quant)); clamp(t, -32768, 32767);
	return short(t & 0xffff);
}

void CDetailManager::hw_Load()
{
	hw_Load_Geom();
	hw_Load_Shaders();
}

void CDetailManager::hw_Load_Geom()
{
 	hw_BatchSize = 1024;

	// Pre-process objects
	u32			dwVerts = 0;
	u32			dwIndices = 0;
	for (u32 o = 0; o < objects.size(); o++)
	{
		const CDetail& D = objects[o];
		dwVerts += D.number_vertices * hw_BatchSize;
		dwIndices += D.number_indices * hw_BatchSize;
	}

	u32			vSize = sizeof(vertHW);
	Msg("* [DETAILS] %d v(%d), %d p", dwVerts, vSize, dwIndices / 3);
}

void CDetailManager::hw_Unload()
{
}
