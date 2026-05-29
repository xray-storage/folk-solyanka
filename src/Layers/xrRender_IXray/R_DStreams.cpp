#include "stdafx.h"
#pragma hdrstop

#include "ResourceManager.h"
#include "R_DStreams.h"

#include "dxRenderDeviceRender.h"
//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

int rsDVB_Size = 4096;
int		rsDIB_Size			= 512;

void _VertexStream::Create	()
{
 	DEV->Evict();

	mSize					= rsDVB_Size*1024;

	D3D_BUFFER_DESC bufferDesc;
	bufferDesc.ByteWidth        = mSize;
	bufferDesc.Usage            = D3D_USAGE_DYNAMIC;	
	bufferDesc.BindFlags        = D3D_BIND_VERTEX_BUFFER;
	bufferDesc.CPUAccessFlags   = D3D_CPU_ACCESS_WRITE;
	bufferDesc.MiscFlags        = 0;

	R_CHK					(RDevice->CreateBuffer	( &bufferDesc, 0, &pVB ));
 
	R_ASSERT				(pVB);

	mPosition				= 0;
	mDiscardID				= 0;

	Msg("* DVB created: %dK", mSize/1024);
}

void _VertexStream::Destroy	()
{
	_RELEASE							(pVB);
	_clear								();
}

void* _VertexStream::Lock	( u32 vl_Count, u32 Stride, u32& vOffset )
{
 	D3D11_MAPPED_SUBRESOURCE MappedSubRes;
 
	// Ensure there is enough space in the VB for this data
	u32	bytes_need		= vl_Count*Stride;

	bool Valid = (bytes_need <= mSize) && vl_Count;

	if (!Valid)
	{
		string128 tmp;
		sprintf(tmp, "bytes_need = %d, mSize = %d, vl_Count = %d", bytes_need, mSize, vl_Count, "");
		R_ASSERT2(0, tmp);
	}
 
	// Vertex-local info
	u32 vl_mSize		= mSize/Stride;
	u32 vl_mPosition	= mPosition/Stride + 1;

	// Check if there is need to flush and perform lock
	BYTE* pData			= 0;
	if ((vl_Count+vl_mPosition) >= vl_mSize)
	{
		// FLUSH-LOCK
		mPosition			= 0;
		vOffset				= 0;
		mDiscardID			++;
 
		RContext->Map(pVB, 0, D3D_MAP_WRITE_DISCARD, 0, &MappedSubRes);
		pData=(BYTE*)MappedSubRes.pData;
		pData += vOffset;
 
	}
	else 
	{
		// APPEND-LOCK
		mPosition			= vl_mPosition*Stride;
		vOffset				= vl_mPosition;
  		RContext->Map(pVB, 0, D3D_MAP_WRITE_NO_OVERWRITE, 0, &MappedSubRes);
		pData=(BYTE*)MappedSubRes.pData;
		pData += vOffset*Stride;
 
	}
	VERIFY				( pData );

	return LPVOID		( pData );
}

void	_VertexStream::Unlock		( u32 Count, u32 Stride)
{
	mPosition			+=	Count*Stride;
	VERIFY				(pVB);
	RContext->Unmap(pVB, 0);
}

void	_VertexStream::reset_begin	()
{
	old_pVB				= pVB;
	Destroy				();
}

void	_VertexStream::reset_end	()
{
	Create				();
}

_VertexStream::_VertexStream()
{
	_clear();
};

void _VertexStream::_clear()
{
    pVB			= nullptr;
    mSize		= 0;
    mPosition	= 0;
    mDiscardID	= 0;
}

//////////////////////////////////////////////////////////////////////////
void	_IndexStream::Create	()
{
 	DEV->Evict();

	mSize					= rsDIB_Size*1024;

	D3D_BUFFER_DESC bufferDesc;
	bufferDesc.ByteWidth        = mSize;
	bufferDesc.Usage            = D3D_USAGE_DYNAMIC;	
	bufferDesc.BindFlags        = D3D_BIND_INDEX_BUFFER;
	bufferDesc.CPUAccessFlags   = D3D_CPU_ACCESS_WRITE;
	bufferDesc.MiscFlags        = 0;

	R_CHK					(RDevice->CreateBuffer( &bufferDesc, 0, &pIB ));
	R_ASSERT				(pIB);

	mPosition				= 0;
	mDiscardID				= 0;

	Msg("* DIB created: %dK", mSize/1024);
}

void	_IndexStream::Destroy()
{
	_RELEASE							(pIB);
	_clear								();
}

u16*	_IndexStream::Lock	( u32 Count, u32& vOffset )
{
 	D3D11_MAPPED_SUBRESOURCE MappedSubRes;
 
	PGO						(Msg("PGO:IB_LOCK:%d",Count));
	vOffset					= 0;
	BYTE* pLockedData		= 0;

	// Ensure there is enough space in the VB for this data
	R_ASSERT				((2*Count<=mSize) && Count);

	// If either user forced us to flush,
	// or there is not enough space for the index data,
	// then flush the buffer contents
	u32 dwFlags = LOCKFLAGS_APPEND;
	if ( 2*( Count + mPosition ) >= mSize )
	{
		mPosition	= 0;						// clear position
		dwFlags		= LOCKFLAGS_FLUSH;			// discard it's contens
		mDiscardID	++;
	}
 
	D3D_MAP MapMode = (dwFlags==LOCKFLAGS_APPEND) ?	D3D_MAP_WRITE_NO_OVERWRITE : D3D_MAP_WRITE_DISCARD;
	RContext->Map(pIB, 0, MapMode, 0, &MappedSubRes);
	pLockedData = (BYTE*)MappedSubRes.pData;
	pLockedData += mPosition * 2;

	VERIFY					(pLockedData);

	vOffset					=	mPosition;

	return					LPWORD(pLockedData);
}

void	_IndexStream::Unlock(u32 RealCount)
{
	PGO						(Msg("PGO:IB_UNLOCK:%d",RealCount));
	mPosition				+=	RealCount;
	VERIFY					(pIB);
	RContext->Unmap(pIB, 0);
}

void	_IndexStream::reset_begin	()
{
	old_pIB				= pIB;
	Destroy				();
}

void	_IndexStream::reset_end	()
{
	Create				();
}
