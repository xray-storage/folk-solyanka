#include "stdafx.h"
#include	"xrsharedmem.h"
 
// HACK: ForserX: Хак для установки уровня инициализации переменной в глобальном пространстве

#pragma section(".Hook", read)

BOOL		mem_initialized = FALSE;
bool		shared_str_initialized = false;

XRCORE_API u32 g_memory_block_marker = 0xB39F4C2Du;

//fake fix of memory corruptions in multiplayer game :(
XRCORE_API	bool g_allow_heap_min = true;

// Processor specific implementations
void	__stdcall xrMemCopy_x86(LPVOID dest, const void* src, u32 n)
{
	memcpy(dest, src, n);
}
void	__stdcall	xrMemFill_x86(void* dest, int value, u32 count)
{
	memset(dest, int(value), count);
}

void	__stdcall	xrMemFill32_x86(LPVOID dest, u32 value, u32 count)
{
	u32* ptr = (u32*)dest;
	u32* end = ptr + count;
	for (; ptr != end; )
		*ptr++ = value;
}
 
xrMemory::xrMemory()
{
	mem_copy = xrMemCopy_x86;
	mem_fill = xrMemFill_x86;
	mem_fill32 = xrMemFill32_x86;
}

void xrMemory::_initialize(BOOL bDebug)
{
	stat_calls = 0;
	stat_counter = 0;

	mem_copy   = xrMemCopy_x86;
	mem_fill   = xrMemFill_x86;
	mem_fill32 = xrMemFill32_x86;

	//	
 	mem_initialized = TRUE;

	g_pStringContainer = xr_new<str_container>();
	shared_str_initialized = true;
	g_pSharedMemoryContainer = xr_new<smem_container>();
}

void xrMemory::_destroy()
{
	xr_delete(g_pSharedMemoryContainer);
	xr_delete(g_pStringContainer);

	mem_initialized = FALSE;
}

void xrMemory::mem_compact()
{
}

// xr_strdup
char* xr_strdup(const char* string)
{
	VERIFY(string);
	u32		len = u32(xr_strlen(string)) + 1;
	char* memory = (char*)Memory.mem_alloc(len);
	CopyMemory(memory, string, len);
	return	memory;
}
wchar_t* xr_strdup(const wchar_t* string) {
	VERIFY(string);
	size_t len = u32(wcslen(string)) + 1;
	wchar_t* memory = new wchar_t[len];
	CopyMemory(memory, string, len);
	return memory;
}

XRCORE_API		BOOL			is_stack_ptr(void* _ptr)
{
	int			local_value = 0;
	void* ptr_refsound = _ptr;
	void* ptr_local = &local_value;
	ptrdiff_t	difference = (ptrdiff_t) std::abs(s64(ptrdiff_t(ptr_local) - ptrdiff_t(ptr_refsound)));
	return		(difference < (512 * 1024));
}

#pragma init_seg(lib)
__declspec(allocate(".Hook"))
xrMemory Memory;
