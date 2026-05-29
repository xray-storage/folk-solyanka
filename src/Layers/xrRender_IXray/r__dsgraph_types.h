#pragma once

#include "../../xrCore/FixedMap.h"
  
#	define render_alloc				xalloc
	using render_allocator = xr_allocator;
 
class dxRender_Visual;

// #define	USE_RESOURCE_DEBUGGER

namespace R_dsgraph
{
	// Elementary types
	struct _NormalItem
	{
		float ssa;
		dxRender_Visual* pVisual;
	};

	struct _MatrixItem
	{
		float ssa;
		IRenderable* pObject;
		dxRender_Visual* pVisual;
		Fmatrix Matrix;				// matrix (copy)
	};

	struct _MatrixItemS	: public _MatrixItem
	{
		ShaderElement* se;
	};

	struct _LodItem
	{
		float ssa;
		dxRender_Visual* pVisual;
	};

	using vs_type = SVS*;
	using gs_type = ID3DGeometryShader*;
	using hs_type = ID3D11HullShader*;
	using ds_type = ID3D11DomainShader*;
	using ps_type = ID3DPixelShader*;

	// Top level
	using mapSorted_T = FixedMAP<float,_MatrixItemS,render_allocator>;
	using mapSorted_Node = mapSorted_T::TNode;

	using mapHUD_T = FixedMAP<float, _MatrixItemS, render_allocator>;
	using mapHUD_Node = mapHUD_T::TNode;

	using mapLOD_T = FixedMAP<float,_LodItem,render_allocator>;
	using mapLOD_Node = mapLOD_T::TNode;

	// NORMAL
	using	mapNormalItems = xr_vector<_NormalItem>;
	using	mapNormalTextures = FixedMAP<STextureList*, mapNormalItems>;
	using	mapNormalStates = FixedMAP<ID3DState*, mapNormalTextures>;
	using	mapNormalCS = FixedMAP<R_constant_table*, mapNormalStates>;

	struct	mapNormalAdvStages
	{
		hs_type		hs;
		ds_type		ds;
		mapNormalCS	mapCS;
	};
	using	mapNormalPS = FixedMAP<ps_type, mapNormalAdvStages>;
	using	mapNormalGS = FixedMAP<gs_type, mapNormalPS>;
	using	mapNormalVS = FixedMAP<vs_type, mapNormalGS>;

	// MATRIX
	using	mapMatrixItems = xr_vector<_MatrixItem>;
	using	mapMatrixTextures = FixedMAP<STextureList*, mapMatrixItems>;
	using	mapMatrixStates = FixedMAP<ID3DState*, mapMatrixTextures>;
	using	mapMatrixCS = FixedMAP<R_constant_table*, mapMatrixStates>;

	struct	mapMatrixAdvStages
	{
		hs_type		hs;
		ds_type		ds;
		mapMatrixCS	mapCS;
	};

	using	mapMatrixPS = FixedMAP<ps_type, mapMatrixAdvStages>;
	using	mapMatrixGS = FixedMAP<gs_type, mapMatrixPS>;
	using	mapMatrixVS = FixedMAP<vs_type, mapMatrixGS>;


	template <typename S>
	void FixedMapDestroy(S& map)
	{
		bool _clear = true;
		for (auto& NVS : map)
		{
			for (auto& NGS : NVS.val)
			{
				for (auto& NPS : NGS.val)
				{
					for (auto& NCS : NPS.val.mapCS)
					{
						for (auto& NState : NCS.val)
						{
							for (auto& NTex : NState.val)
							{
								if (_clear)  NTex.val.clear();
							}
							if (_clear) NState.val.destroy();
						}
						if (_clear) NCS.val.destroy();
					}
					if (_clear) NPS.val.mapCS.destroy();
				}
				if (_clear) NGS.val.destroy();
			}
			if (_clear) NVS.val.destroy();
		}
		if (_clear) map.destroy();
	}

	template <typename S>
	void FixedMapClearing(S& map)
	{
		bool _clear = true;
 		for (auto& NVS : map)
		{
			for (auto& NGS : NVS.val)
			{
				for (auto& NPS : NGS.val)
				{
					for (auto& NCS : NPS.val.mapCS)
					{
						for (auto& NState : NCS.val)
						{
							for (auto& NTex : NState.val)
							{
								if (_clear)  NTex.val.clear();
							}
							if (_clear) NState.val.clear();
						}
						if (_clear) NCS.val.clear();
					}
					if (_clear) NPS.val.mapCS.clear();
				}
				if (_clear) NGS.val.clear();
			}
			if (_clear) NVS.val.clear();
		}
		if (_clear) map.clear();
	}

	template <typename S, typename RFUNC>
	void FixedMapRendering(S& map, RFUNC fun, u32 _priority, bool _clear)
	{
		for (u32 iPass = 0; iPass < SHADER_PASSES_MAX; ++iPass)
		{
			auto& vs = map[_priority][iPass];
			for (auto& NVS : vs)
			{
				RCache.set_VS(NVS.key);
				for (auto& NGS : NVS.val)
				{
					RCache.set_GS(NGS.key);
					for (auto& NPS : NGS.val)
					{
						RCache.set_PS(NPS.key);
						RCache.set_HS(NPS.val.hs);
						RCache.set_DS(NPS.val.ds);
						for (auto& NCS : NPS.val.mapCS)
						{
							RCache.set_Constants(NCS.key);
							for (auto& NState : NCS.val)
							{
								RCache.set_States(NState.key);
								for (auto& NTex : NState.val)
								{
									RCache.set_Textures(NTex.key);
									RImplementation.apply_lmaterial();
									for (auto& RENDER_ITEM : NTex.val) // Rendering
										fun(RENDER_ITEM);
									if (_clear) NTex.val.clear();
								}
								if (_clear) NState.val.clear();
							}
							if (_clear) NCS.val.clear();
						}
						if (_clear) NPS.val.mapCS.clear();
					}
					if (_clear) NGS.val.clear();
				}
				if (_clear) NVS.val.clear();
			}
			if (_clear) map[_priority][iPass].clear();
		}
	};

	template <typename S, typename RFUNC>
	void FixedMapRenderingParticle(S& map, RFUNC fun, u32& rendered_size)
	{
		bool _clear = true;
		for (u32 iPass = 0; iPass < SHADER_PASSES_MAX; ++iPass)
		{
			auto& vs = map[iPass];
			for (auto& NVS : vs)
			{
				RCache.set_VS(NVS.key);
				for (auto& NGS : NVS.val)
				{
					RCache.set_GS(NGS.key);
					for (auto& NPS : NGS.val)
					{
						RCache.set_PS(NPS.key);
						RCache.set_HS(NPS.val.hs);
						RCache.set_DS(NPS.val.ds);
						for (auto& NCS : NPS.val.mapCS)
						{
							RCache.set_Constants(NCS.key);
							for (auto& NState : NCS.val)
							{
								RCache.set_States(NState.key);
								for (auto& NTex : NState.val)
								{
									RCache.set_Textures(NTex.key);
									RImplementation.apply_lmaterial();
									for (auto& RENDER_ITEM : NTex.val) // Rendering
									{
										fun(RENDER_ITEM);
										rendered_size++;
									}

									if (_clear) NTex.val.clear();
								}
								if (_clear) NState.val.clear();
							}
							if (_clear) NCS.val.clear();
						}
						if (_clear) NPS.val.mapCS.clear();
					}
					if (_clear) NGS.val.clear();
				}
				if (_clear) NVS.val.clear();
			}
			if (_clear) map[iPass].clear();
		}
	};

	// Top level
	using mapSorted_T = FixedMAP<float, _MatrixItemS>;
	using mapSorted_Node = mapSorted_T::TNode;
	using mapHUD_T = FixedMAP<float, _MatrixItemS>;
	using mapHUD_Node = mapHUD_T::TNode;
	using mapLOD_T = FixedMAP<float, _LodItem>;
	using mapLOD_Node = mapLOD_T::TNode;

	struct TaskRenderingGraph
	{
		// Collecting static graphs
		bool mask_data[3]; // 0=deffered, 1=forward, 2=wallmarks
		u32  PhaseID = 0;

		R_dsgraph::mapNormalVS         static_graph[2][SHADER_PASSES_MAX];

		R_dsgraph::mapSorted_T		   mapSorted;
		R_dsgraph::mapSorted_T		   mapDistort;
		R_dsgraph::mapSorted_T		   mapWmark;			// sorted
		R_dsgraph::mapSorted_T		   mapEmissive;

		void clear_data()
		{
			for (auto i = 0; i < 2; i++)
			for (auto pass = 0; pass < SHADER_PASSES_MAX; ++pass)
			{
				FixedMapClearing(static_graph[i][pass]);
			}
		}

		~TaskRenderingGraph()
		{
			clear_data();

			for (auto i = 0; i < 2; i++)
			for (auto pass = 0; pass < SHADER_PASSES_MAX; ++pass)
			{
				FixedMapDestroy( static_graph[i][pass] );
			}

			mapSorted.destroy();
			mapDistort.destroy();
			mapWmark.destroy();
			mapEmissive.destroy();
		}
	};

	 
	// Structure For MT 
	struct RenderBuildingParrams
	{ 
		R_dsgraph::mapMatrixVS         dynamic_graph[2][SHADER_PASSES_MAX];
		R_dsgraph::mapMatrixVS         particle_graph[SHADER_PASSES_MAX];
	};


};


extern R_dsgraph::RenderBuildingParrams RenderingTask;
