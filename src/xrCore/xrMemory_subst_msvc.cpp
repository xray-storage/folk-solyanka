#include "stdafx.h"
#pragma hdrstop

#include "xrMemory_align.h"
#include "xrMemory_POOL.h"

const		u32			mem_pools_count = 64;
const		u32			mem_pools_ebase = 32;
const		u32			mem_generic = mem_pools_count + 1;
const		u32			mem_pools_resize = 4096;

MEMPOOL		mem_pools[mem_pools_count];

// MSVC
ICF	u8* acc_header(void* P)
{
	u8* _P = (u8*)P;
	return	_P - 1;
}

ICF	u32		get_header(void* P)
{
	return	(u32)*acc_header(P);
}

ICF	u32		get_pool(size_t size)
{
	u32		pid = u32(size / mem_pools_ebase);
	if (pid >= mem_pools_count)
		return mem_generic;
	else
		return pid;
}


// 1 == ANOMALY ALIGN
// 2 == PURE ALLOC

#define MEMORY_GSC 1
#define PURE_MEMORY_ALIGNMENT 1 << 4

void* xrMemory::mem_alloc(size_t size)
{
#if MEMORY_GSC == 2
	return malloc(size);
#endif
 
#if  MEMORY_GSC == 1
	void* result = _aligned_malloc(size, PURE_MEMORY_ALIGNMENT);

	if (result)
		memset(result, 0, size);	 // FILL ZERO


	return (result);
#endif 
}

void	xrMemory::mem_free(void* P)
{
#if MEMORY_GSC == 2
	if (P != nullptr)
		::free(P);
#endif

#if  MEMORY_GSC == 1
	if (P != nullptr)
		_aligned_free(P);
#endif 

	stat_calls++;
}
 
void* xrMemory::mem_realloc(void* P, size_t size)
{
#if MEMORY_GSC == 2
	void* result = ::realloc(P, size);
	return (result);
#endif 

#if  MEMORY_GSC == 1
	if (0 == P)
		return mem_alloc(size);

	size_t old_size = P ? _aligned_msize(P, PURE_MEMORY_ALIGNMENT, 0) : 0; // FILL ZERO

	//void* result = realloc(P, size);
	void* result = _aligned_realloc(P, size, PURE_MEMORY_ALIGNMENT);

	if (result && size > old_size)
		memset((u8*)result + old_size, 0, size - old_size);  // FILL ZERO

	return (result);
#endif 
	stat_calls++;
}