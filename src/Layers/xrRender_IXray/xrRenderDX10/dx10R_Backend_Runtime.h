#pragma once

#include "StateManager/dx10StateManager.h"
#include "StateManager/dx10ShaderResourceStateCache.h"
#include "R_Backend.h"

#define PROFILE_OPTIX
// #define PROFILE_OPTIX OPTICK_EVENT

IC void CBackend::set_xform( u32 ID, const Fmatrix& M_ )
{
	stat.xforms			++;
	//	TODO: DX10: Implement CBackend::set_xform
}

IC void CBackend::set_RT(ID3DRenderTargetView* RT, u32 ID)
{
	if (RT!=pRT[ID])
	{
 		stat.target_rt	++;
		pRT[ID]			= RT;
		
 		//	Mark RT array dirty
		//	Reset all RT's here to allow RT to be bounded as input
		if (!m_bChangedRTorZB)
			RContext->OMSetRenderTargets(0, 0, 0);

		m_bChangedRTorZB = true;
	}
}

IC void	CBackend::set_ZB(ID3DDepthStencilView* ZB)
{
	if (ZB!=pZB)
	{
 		stat.target_zb	++;
		pZB				= ZB;

		//	Reset all RT's here to allow RT to be bounded as input
		if (!m_bChangedRTorZB)
			RContext->OMSetRenderTargets(0, 0, 0);

		m_bChangedRTorZB = true;
	}
}

ICF void CBackend::set_Format(SDeclaration* _decl)
{
	if (decl!=_decl)
	{
   		decl			= _decl;
	}
}

ICF void CBackend::set_PS(ID3DPixelShader* _ps, LPCSTR _n)
{
	if (ps!=_ps)
	{
		PROFILE_OPTIX("DX11: set_PS");
 		stat.ps			++;
		ps				= _ps;
 		RContext->PSSetShader(ps, 0, 0);
	}
}

ICF void CBackend::set_GS(ID3DGeometryShader* _gs, LPCSTR _n)
{
	if (gs!=_gs)
	{
		PROFILE_OPTIX("DX11: set_GS");

 		//	TODO: DX10: Get statistics for G Shader change
		gs				= _gs;
		RContext->GSSetShader(gs, 0, 0);
	}
}


ICF void CBackend::set_HS(ID3D11HullShader* _hs, LPCSTR _n)
{
	if (hs!=_hs)
	{
		PROFILE_OPTIX("DX11: set_HS");
		//	TODO: DX10: Get statistics for H Shader change
 		hs				= _hs;
		RContext->HSSetShader(hs, 0, 0);
	}
}

ICF void CBackend::set_DS(ID3D11DomainShader* _ds, LPCSTR _n)
{
 	if (ds!=_ds)
	{
		PROFILE_OPTIX("DX11: set_DS");
  		//	TODO: DX10: Get statistics for D Shader change
 		ds				= _ds;
		RContext->DSSetShader(ds, 0, 0);
	}
}

ICF void CBackend::set_CS(ID3D11ComputeShader* _cs, LPCSTR _n)
{

	if (cs!=_cs)
	{
		PROFILE_OPTIX("DX11: set_CS");

 		//	TODO: DX10: Get statistics for D Shader change
 		cs				= _cs;
		RContext->CSSetShader(cs, 0, 0);
	}
}

ICF	bool CBackend::is_TessEnabled()
{
	return true;
}

ICF void CBackend::set_VS(ID3DVertexShader* _vs, LPCSTR _n)
{

	if (vs!=_vs)
	{
		PROFILE_OPTIX("DX11: set_VS");

 		stat.vs			++;
		vs				= _vs;

		RContext->VSSetShader(vs, 0, 0);
	}
}

ICF void CBackend::set_Vertices(ID3DVertexBuffer* _vb, u32 _vb_stride)
{
	if ((vb!=_vb) || (vb_stride!=_vb_stride))
	{
 		vb				= _vb;
		vb_stride		= _vb_stride;

		u32	iOffset = 0;
		RContext->IASetVertexBuffers( 0, 1, &vb, &_vb_stride, &iOffset);
	}
}

ICF void CBackend::set_Indices(ID3DIndexBuffer* _ib)
{
	if (ib!=_ib)
	{
		ib				= _ib;
		RContext->IASetIndexBuffer(ib, DXGI_FORMAT_R16_UINT, 0);
	}
}
 
ICF void CBackend::set_Indices_u32(ID3DIndexBuffer* _ib)
{
	if (ib != _ib)
	{
 		ib = _ib;
		RContext->IASetIndexBuffer(ib, DXGI_FORMAT_R32_UINT, 0);
	}
}
 
IC D3D_PRIMITIVE_TOPOLOGY TranslateTopology(D3DPRIMITIVETYPE T)
{
//	PROFILE_OPTIX("DX9-to-11: Translate Topology");

	static	D3D_PRIMITIVE_TOPOLOGY translateTable[] =
	{
		D3D_PRIMITIVE_TOPOLOGY_UNDEFINED,		//	None
		D3D_PRIMITIVE_TOPOLOGY_POINTLIST,		//	D3DPT_POINTLIST = 1,
		D3D_PRIMITIVE_TOPOLOGY_LINELIST,		//	D3DPT_LINELIST = 2,
		D3D_PRIMITIVE_TOPOLOGY_LINESTRIP,		//	D3DPT_LINESTRIP = 3,
		D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST,	//	D3DPT_TRIANGLELIST = 4,
		D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP,	//	D3DPT_TRIANGLESTRIP = 5,
		D3D_PRIMITIVE_TOPOLOGY_UNDEFINED,		//	D3DPT_TRIANGLEFAN = 6,
	};
 
	D3D_PRIMITIVE_TOPOLOGY	result = translateTable[T];
	return result;
}

IC u32 GetIndexCount(D3DPRIMITIVETYPE T, u32 iPrimitiveCount)
{
	switch (T)
	{
		case D3DPT_POINTLIST:
			return iPrimitiveCount;
		case D3DPT_LINELIST:
			return iPrimitiveCount*2;
		case D3DPT_LINESTRIP:
			return iPrimitiveCount+1;
		case D3DPT_TRIANGLELIST:
			return iPrimitiveCount*3;
		case D3DPT_TRIANGLESTRIP:
			return iPrimitiveCount+2;
		default: NODEFAULT;

	}
}

IC void CBackend::ApplyPrimitieTopology( D3D_PRIMITIVE_TOPOLOGY Topology )
{
	if ( m_PrimitiveTopology != Topology )
	{
		m_PrimitiveTopology = Topology;
		RContext->IASetPrimitiveTopology(m_PrimitiveTopology);
	}
}

IC void CBackend::Compute(UINT ThreadGroupCountX, UINT ThreadGroupCountY, UINT ThreadGroupCountZ)
{
	PROFILE_OPTIX("DX11: Dispatch");
	stat.calls++;

	SRVSManager.Apply();
	StateManager.Apply();
	//	State manager may alter constants
	constants.flush();
	RContext->Dispatch(ThreadGroupCountX,ThreadGroupCountY,ThreadGroupCountZ);
}

IC void CBackend::RenderInstancedIndexed(D3DPRIMITIVETYPE T_, u32 baseV, u32 startV, u32 countV, u32 startI, u32 PC, u32 instanceCount, u32 startInstanceLocation)
{
	PROFILE_OPTIX("DX11: Rendering Instanced Indexed");

	D3D_PRIMITIVE_TOPOLOGY Topology = TranslateTopology(T_);
	u32	iIndexCount = GetIndexCount(T_, PC);

	//!!! HACK !!!
	if (hs != 0 || ds != 0)
	{
		R_ASSERT(Topology == D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		Topology = D3D11_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST;
	}

	stat.calls++;
	stat.verts += countV;
	stat.polys += PC;

	ApplyPrimitieTopology(Topology);

	SRVSManager.Apply();
	ApplyRTandZB();
	ApplyVertexLayout();
	StateManager.Apply();

	//	State manager may alter constants
	constants.flush();

	RContext->DrawIndexedInstanced(iIndexCount, instanceCount, startI, baseV, startInstanceLocation);
}

IC void CBackend::Render(D3DPRIMITIVETYPE T_, u32 baseV, u32 startV, u32 countV, u32 startI, u32 PC)
{
	// PROFILE_OPTIX("DX11: Rendering 1");

	D3D_PRIMITIVE_TOPOLOGY Topology = TranslateTopology(T_);
	u32	iIndexCount = GetIndexCount(T_, PC);

	//!!! HACK !!!
	if (hs != 0 || ds != 0)
	{
		R_ASSERT(Topology == D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		Topology = D3D11_PRIMITIVE_TOPOLOGY_3_CONTROL_POINT_PATCHLIST;
	}

	stat.calls++;
	stat.verts += countV;
	stat.polys += PC;

	ApplyPrimitieTopology(Topology);

	{
		PROFILE_OPTIX("SRVSManager.Apply");
		SRVSManager.Apply();
	}

	{
		PROFILE_OPTIX("ApplyVertex");
		ApplyRTandZB();
		ApplyVertexLayout();
	}

	{
		PROFILE_OPTIX("StateManager.Apply");
		StateManager.Apply();
	}

 	//	State manager may alter constants
 	
	{
		PROFILE_OPTIX("constunts.flush");
		constants.flush();
	}
	 
	PROFILE_OPTIX("DrawIndexed");
  	RContext->DrawIndexed(iIndexCount, startI, baseV); 
}

IC void CBackend::Render(D3DPRIMITIVETYPE T_, u32 startV, u32 PC)
{
	PROFILE_OPTIX("DX11: Rendering 2");
	 
	if (T_ == D3DPT_TRIANGLEFAN) return;

	D3D_PRIMITIVE_TOPOLOGY Topology = TranslateTopology(T_);
	u32	iVertexCount = GetIndexCount(T_, PC);

	stat.calls++;
	stat.verts += 3*PC;
	stat.polys += PC;

	ApplyPrimitieTopology(Topology);
	SRVSManager.Apply();
	ApplyRTandZB();
	ApplyVertexLayout();
	StateManager.Apply();
	//	State manager may alter constants
	constants.flush();

	RContext->Draw(iVertexCount, startV); 
}

IC void CBackend::Render_noIA(u32 iVertexCount)
{
	PROFILE_OPTIX("DX11: Rendering iVertexCount");
  	stat.calls++;
	stat.verts += iVertexCount;

	SRVSManager.Apply();
	ApplyRTandZB();

	//Unbind IA (VB, IB)
	RContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	RContext->IASetInputLayout(nullptr);

	StateManager.Apply();

	//State manager may alter constants
	constants.flush();
	RContext->Draw(iVertexCount, 0);
}

IC void CBackend::set_Geometry(SGeometry* _geom)
{
	PROFILE_OPTIX("DX11: Set Geometry");
	set_Format			(&*_geom->dcl);
	
	set_Vertices		(_geom->vb, _geom->vb_stride);
	set_Indices			(_geom->ib);
}


IC void CBackend::set_Geometry_u32(SGeometry* _geom)
{
	PROFILE_OPTIX("DX11: Set Geometry u32");
	set_Format(&*_geom->dcl);

	set_Vertices(_geom->vb, _geom->vb_stride);
	set_Indices_u32(_geom->ib);
}

IC void	CBackend::set_Scissor(Irect*	R)
{
	if (R)			
	{
 		StateManager.EnableScissoring();
		RECT	*	clip	= (RECT	*)R;
		RContext->RSSetScissorRects(1, clip);
	} 
	else
	{
 		StateManager.EnableScissoring(FALSE);
		RContext->RSSetScissorRects(0, 0);
	}
}

IC void CBackend::set_Stencil(u32 _enable, u32 _func, u32 _ref, u32 _mask, u32 _writemask, u32 _fail, u32 _pass, u32 _zfail)
{
	StateManager.SetStencil(_enable, _func, _ref, _mask, _writemask, _fail, _pass, _zfail);
}

IC  void CBackend::set_Z(u32 _enable)
{
	StateManager.SetDepthEnable(_enable);
}

IC  void CBackend::set_ZFunc(u32 _func)
{
	StateManager.SetDepthFunc(_func);
}

IC  void CBackend::set_AlphaRef(u32 _value)
{
	//	TODO: DX10: Implement rasterizer state update to support alpha ref
	VERIFY(!"Not implemented.");
}

IC void	CBackend::set_ColorWriteEnable(u32 _mask )
{
	StateManager.SetColorWriteEnable(_mask);
}

ICF void CBackend::set_CullMode(u32 _mode)
{
	StateManager.SetCullMode(_mode);
}

IC void CBackend::ApplyVertexLayout()
{
	xr_map<ID3DBlob*, ID3DInputLayout*>::iterator	it;

	it = decl->vs_to_layout.find(m_pInputSignature);

	if (it==decl->vs_to_layout.end())
	{
		ID3DInputLayout* pLayout;

		CHK_DX(RDevice->CreateInputLayout(
			&decl->dx10_dcl_code[0],
			(u32)decl->dx10_dcl_code.size()-1,
			m_pInputSignature->GetBufferPointer(),
			m_pInputSignature->GetBufferSize(),
			&pLayout
			));

		it = decl->vs_to_layout.insert(
			std::pair<ID3DBlob*, ID3DInputLayout*>(m_pInputSignature, pLayout)).first;
	}

	if ( m_pInputLayout != it->second)
	{
		m_pInputLayout = it->second;
		RContext->IASetInputLayout(m_pInputLayout);
	}	
}

ICF void CBackend::set_VS(ref_vs& _vs)
{
 	m_pInputSignature = _vs->signature->signature;
	set_VS(_vs->vs,_vs->cName.c_str());
}

ICF void CBackend::set_VS(SVS* _vs)
{
	m_pInputSignature = _vs->signature->signature;
	set_VS(_vs->vs,_vs->cName.c_str());
}

IC bool CBackend::CBuffersNeedUpdate( ref_cbuffer buf1[MaxCBuffers], ref_cbuffer buf2[MaxCBuffers], u32 &uiMin, u32 &uiMax)
{
	bool	bRes = false;
	int i=0;
	while ( (i<MaxCBuffers) && (buf1[i]==buf2[i]))
		++i;

	uiMin = i;

	for ( ; i<MaxCBuffers; ++i)
	{
		if (buf1[i]!=buf2[i])
		{
			bRes = true;
			uiMax = i;
		}
	}

	return bRes;
}

IC void CBackend::set_Constants			(R_constant_table* C_)
{
	// caching
	PROFILE_OPTIX("DX11: set_Constants");

	if (ctable==C_)	return;
	ctable			= C_;
	xforms.unmap	();
	hemi.unmap		();
	tree.unmap		();
	LOD.unmap		();
	StateManager.UnmapConstants();
	if (0==C_)		return;

	//	Setup constant tables

	// OPTICK_PUSH("Setup Constatnt-Loaders");

	{
		ref_cbuffer	aPixelConstants[MaxCBuffers];
		ref_cbuffer	aVertexConstants[MaxCBuffers];
		ref_cbuffer	aGeometryConstants[MaxCBuffers];
		ref_cbuffer	aHullConstants[MaxCBuffers];
		ref_cbuffer	aDomainConstants[MaxCBuffers];
		ref_cbuffer	aComputeConstants[MaxCBuffers];

		for (int i=0; i<MaxCBuffers; ++i)
		{
			aPixelConstants[i] = m_aPixelConstants[i];
			aVertexConstants[i] = m_aVertexConstants[i];
			aGeometryConstants[i] = m_aGeometryConstants[i];

			aHullConstants[i] = m_aHullConstants[i];
			aDomainConstants[i] = m_aDomainConstants[i];
			aComputeConstants[i] = m_aComputeConstants[i];

			m_aPixelConstants[i] = 0;
			m_aVertexConstants[i] = 0;
			m_aGeometryConstants[i] = 0;

			m_aHullConstants[i] = 0;
			m_aDomainConstants[i] = 0;
			m_aComputeConstants[i] = 0;
		}


		R_constant_table::cb_table::iterator	it	= C_->m_CBTable.begin();
		R_constant_table::cb_table::iterator	end	= C_->m_CBTable.end	();
		for (; it!=end; ++it)
		{
			u32				uiBufferIndex = it->first; 

			if ( (uiBufferIndex&CB_BufferTypeMask) == CB_BufferPixelShader)
			{
				m_aPixelConstants[uiBufferIndex&CB_BufferIndexMask] = it->second;
			}
			else if ( (uiBufferIndex&CB_BufferTypeMask) == CB_BufferVertexShader)
			{
				m_aVertexConstants[uiBufferIndex&CB_BufferIndexMask] = it->second;
			}
			else if ( (uiBufferIndex&CB_BufferTypeMask) == CB_BufferGeometryShader)
			{
				m_aGeometryConstants[uiBufferIndex&CB_BufferIndexMask] = it->second;
			}
			else if ( (uiBufferIndex&CB_BufferTypeMask) == CB_BufferHullShader)
			{
				m_aHullConstants[uiBufferIndex&CB_BufferIndexMask] = it->second;
			}
			else if ( (uiBufferIndex&CB_BufferTypeMask) == CB_BufferDomainShader)
			{
				m_aDomainConstants[uiBufferIndex&CB_BufferIndexMask] = it->second;
			}
			else if ( (uiBufferIndex&CB_BufferTypeMask) == CB_BufferComputeShader)
			{
				m_aComputeConstants[uiBufferIndex&CB_BufferIndexMask] = it->second;
			}
			else
				VERIFY("Invalid enumeration");
		}

		ID3DBuffer*	tempBuffer[MaxCBuffers];

		u32 uiMin;
		u32 uiMax;

		if (CBuffersNeedUpdate(m_aPixelConstants, aPixelConstants, uiMin, uiMax))
		{
			++uiMax;

			for (u32 i=uiMin; i<uiMax; ++i)
			{
				if (m_aPixelConstants[i])
					tempBuffer[i] = m_aPixelConstants[i]->GetBuffer();
				else
					tempBuffer[i] = 0;
			}
 			RContext->PSSetConstantBuffers(uiMin, uiMax-uiMin, &tempBuffer[uiMin]);
		}
		

		if (CBuffersNeedUpdate(m_aVertexConstants, aVertexConstants, uiMin, uiMax))
		{
			++uiMax;

			for (u32 i=uiMin; i<uiMax; ++i)
			{
				if (m_aVertexConstants[i])
					tempBuffer[i] = m_aVertexConstants[i]->GetBuffer();
				else
					tempBuffer[i] = 0;
			}
 			RContext->VSSetConstantBuffers(uiMin, uiMax-uiMin, &tempBuffer[uiMin]);
		}

			
		if (CBuffersNeedUpdate(m_aGeometryConstants, aGeometryConstants, uiMin, uiMax))
		{
			++uiMax;

			for (u32 i=uiMin; i<uiMax; ++i)
			{
				if (m_aGeometryConstants[i])
					tempBuffer[i] = m_aGeometryConstants[i]->GetBuffer();
				else
					tempBuffer[i] = 0;
			}
 			RContext->GSSetConstantBuffers(uiMin, uiMax-uiMin, &tempBuffer[uiMin]);
		}

		if (CBuffersNeedUpdate(m_aHullConstants, aHullConstants, uiMin, uiMax))
		{
			++uiMax;

			for (u32 i=uiMin; i<uiMax; ++i)
			{
				if (m_aHullConstants[i])
					tempBuffer[i] = m_aHullConstants[i]->GetBuffer();
				else
					tempBuffer[i] = 0;
			}
 			RContext->HSSetConstantBuffers(uiMin, uiMax-uiMin, &tempBuffer[uiMin]);
		}

		if (CBuffersNeedUpdate(m_aDomainConstants, aDomainConstants, uiMin, uiMax))
		{
			++uiMax;

			for (u32 i=uiMin; i<uiMax; ++i)
			{
				if (m_aDomainConstants[i])
					tempBuffer[i] = m_aDomainConstants[i]->GetBuffer();
				else
					tempBuffer[i] = 0;
			}
 			RContext->DSSetConstantBuffers(uiMin, uiMax-uiMin, &tempBuffer[uiMin]);
		}

		if (CBuffersNeedUpdate(m_aComputeConstants, aComputeConstants, uiMin, uiMax))
		{
			++uiMax;

			for (u32 i=uiMin; i<uiMax; ++i)
			{
				if (m_aComputeConstants[i])
					tempBuffer[i] = m_aComputeConstants[i]->GetBuffer();
				else
					tempBuffer[i] = 0;
			}

 			RContext->CSSetConstantBuffers(uiMin, uiMax-uiMin, &tempBuffer[uiMin]);
		}
	}
	// OPTICK_POP();

	// process constant-loaders
	// OPTICK_EVENT("Process Constatnt-Loaders");
	R_constant_table::c_table::iterator	it	= C_->table.begin();
	R_constant_table::c_table::iterator	end	= C_->table.end	();
	for (; it!=end; it++)	
	{
		R_constant*		Cs	= &**it;
		VERIFY(Cs);
		if (Cs && Cs->handler)
			Cs->handler->setup(Cs);
	}
}

ICF void CBackend::ApplyRTandZB()
{
	if (m_bChangedRTorZB)
	{
		m_bChangedRTorZB = false;
		RContext->OMSetRenderTargets(sizeof(pRT)/sizeof(pRT[0]), pRT, pZB);
	}
}

IC	void CBackend::get_ConstantDirect(shared_str& n, u32 DataSize, void** pVData, void** pGData, void** pPData)
{
	//PROF_EVENT("CBackend::get_ConstantDirect")
	ref_constant C_ = get_c(n);

	if (C_)
		constants.access_direct(&*C_, DataSize, pVData, pGData, pPData);
	else
	{
		if (pVData)	*pVData = 0;
		if (pGData)	*pGData = 0;
		if (pPData)	*pPData = 0;
	}
}

IC float CBackend::get_width()
{
	return RDEVICE.HalfTargetWidth;
}

IC float CBackend::get_height()
{
	return RDEVICE.HalfTargetHeight;
}

IC float CBackend::get_target_width()
{
	return float(RDEVICE.TargetWidth);
}

IC float CBackend::get_target_height()
{
	return float(RDEVICE.TargetHeight);
}
