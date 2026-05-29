#include "stdafx.h" 
#include "xrDebug.h"
#include "os_clipboard.h"

 #pragma warning(disable:4995)
#include <malloc.h>

#	include <direct.h>
#	include <dxsdk/dxerr.h>

 

extern bool shared_str_initialized;

#define DEBUG_INVOKE	__debugbreak();
static BOOL bException = FALSE;
#define USE_OWN_ERROR_MESSAGE_WINDOW

#include <new.h>							// for _set_new_mode
#include <signal.h>							// for signals

#include <DbgHelp.h>

XRCORE_API	xrDebug		Debug;

extern bool LogInitialized;
static PVOID g_vectoredHandle = nullptr;
extern void DebugCallstack();


static bool	error_after_dialog = false;
void xrDebug::gather_info(const char* expression, const char* description, const char* argument0, const char* argument1, const char* file, int line, const char* function, LPSTR assertion_info, u32 const assertion_info_size)
{
	LPSTR				buffer_base = assertion_info;
	LPSTR				buffer = assertion_info;
	int assertion_size = (int)assertion_info_size;
	LPCSTR				endline = "\n";
	LPCSTR				prefix = "[error]";
	bool				extended_description = (description && !argument0 && strchr(description, '\n'));
	for (int i = 0; i < 2; ++i) {
		if (!i)
			buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%sFATAL ERROR%s%s", endline, endline, endline);
		buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%sExpression    : %s%s", prefix, expression, endline);
		buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%sFunction      : %s%s", prefix, function, endline);
		buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%sFile          : %s%s", prefix, file, endline);
		buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%sLine          : %d%s", prefix, line, endline);

		if (extended_description) {
			buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%s%s%s", endline, description, endline);
			if (argument0) {
				if (argument1) {
					buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%s%s", argument0, endline);
					buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%s%s", argument1, endline);
				}
				else
					buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%s%s", argument0, endline);
			}
		}
		else {
			buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%sDescription   : %s%s", prefix, description, endline);
			if (argument0) {
				if (argument1) {
					buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%sArgument 0    : %s%s", prefix, argument0, endline);
					buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%sArgument 1    : %s%s", prefix, argument1, endline);
				}
				else
					buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%sArguments     : %s%s", prefix, argument0, endline);
			}
		}

		buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "%s", endline);
		if (!i) {
			if (shared_str_initialized) {
				Msg("%s", assertion_info);
				FlushLog();
			}
			buffer = assertion_info;
			endline = "\r\n";
			prefix = "";
		}
	}

	if (!IsDebuggerPresent() && !strstr(GetCommandLineA(), "-no_call_stack_assert")) {
		if (shared_str_initialized)
			Msg("stack trace:\n");

#ifdef USE_OWN_ERROR_MESSAGE_WINDOW
		buffer += xr_sprintf(buffer, assertion_size - u32(buffer - buffer_base), "stack trace:%s%s", endline, endline);
#endif // USE_OWN_ERROR_MESSAGE_WINDOW

		if (shared_str_initialized)
			FlushLog();

		// os_clipboard::copy_to_clipboard(assertion_info);
	}
}

void xrDebug::do_exit(const std::string& message)
{
	R_ASSERT2(false, message.c_str());

	if (IsDebuggerPresent())
		DebugBreak();

	FlushLog();
  	TerminateProcess(GetCurrentProcess(), 1);
}

void xrDebug::backend(const char* expression, const char* description, const char* argument0, const char* argument1, const char* file, int line, const char* function, bool& ignore_always)
{
	static xrCriticalSection CS;
	CS.lock();

	error_after_dialog = true;

	string4096			assertion_info;
 	gather_info(expression, description, argument0, argument1, file, line, function, assertion_info, sizeof(assertion_info));

#ifdef USE_OWN_ERROR_MESSAGE_WINDOW
	LPCSTR				endline = "\r\n";
	LPSTR				buffer = assertion_info + xr_strlen(assertion_info);
	buffer += xr_sprintf(buffer, sizeof(assertion_info) - u32(buffer - &assertion_info[0]), "%sPress CANCEL to abort execution%s", endline, endline);
	buffer += xr_sprintf(buffer, sizeof(assertion_info) - u32(buffer - &assertion_info[0]), "Press TRY AGAIN to continue execution%s", endline);
	buffer += xr_sprintf(buffer, sizeof(assertion_info) - u32(buffer - &assertion_info[0]), "Press CONTINUE to continue execution and ignore all the errors of this type%s%s", endline, endline);
#endif // USE_OWN_ERROR_MESSAGE_WINDOW

	CS.unlock();

	// if (IsDebuggerPresent())
	// 	DebugBreak();
}

LPCSTR xrDebug::error2string(long code)
{
	static char desc_storage[1024] = {};
 	FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM, nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), desc_storage, 0, nullptr);
 	return desc_storage;
}
 
void xrDebug::error(long hr, const char* expr, const char* file, int line, const char* function, bool& ignore_always)
{
	backend(error2string(hr), expr, 0, 0, file, line, function, ignore_always);
}

void xrDebug::error(long hr, const char* expr, const char* e2, const char* file, int line, const char* function, bool& ignore_always)
{
	backend(error2string(hr), expr, e2, 0, file, line, function, ignore_always);
}

void xrDebug::fail(const char* e1, const char* file, int line, const char* function, bool& ignore_always)
{
	backend("assertion failed", e1, 0, 0, file, line, function, ignore_always);
}

void xrDebug::fail(const char* e1, const std::string& e2, const char* file, int line, const char* function, bool& ignore_always)
{
	backend(e1, e2.c_str(), 0, 0, file, line, function, ignore_always);
}

void xrDebug::fail(const char* e1, const char* e2, const char* file, int line, const char* function, bool& ignore_always)
{
	backend(e1, e2, 0, 0, file, line, function, ignore_always);
}

void xrDebug::fail(const char* e1, const char* e2, const char* e3, const char* file, int line, const char* function, bool& ignore_always)
{
	backend(e1, e2, e3, 0, file, line, function, ignore_always);
}

void xrDebug::fail(const char* e1, const char* e2, const char* e3, const char* e4, const char* file, int line, const char* function, bool& ignore_always)
{
	backend(e1, e2, e3, e4, file, line, function, ignore_always);
}
 
void __cdecl xrDebug::fatal(const char* file, int line, const char* function, const char* F, ...)
{
	string1024	buffer;

	va_list		p;
	va_start(p, F);
	vsprintf(buffer, F, p);
	va_end(p);

	bool		ignore_always = true;

	backend("fatal error", "<no expression>", buffer, 0, file, line, function, ignore_always);
}

typedef void (*full_memory_stats_callback_type) ();
#	include <psapi.h>

int out_of_memory_handler(size_t size)
{
	Memory.mem_compact();

	PROCESS_MEMORY_COUNTERS_EX pmc;
	size_t PrivateUsage = 0;
	if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
	{
		PrivateUsage = pmc.PrivateUsage;
	}

	Msg("* [x-ray]: process Private Usage[%u Mb]", u32 (PrivateUsage / 1024 / 1024) );

	size_t				process_heap = mem_usage_impl(nullptr, nullptr, nullptr);
	int					eco_strings = (int)g_pStringContainer->stat_economy();
	int					eco_smem    = (int)g_pSharedMemoryContainer->stat_economy();
	Msg("* [x-ray]: process heap[%u mb]", u32(process_heap / 1024 / 1024)  );
	Msg("* [x-ray]: economy: strings[%d b], smem[%u b]", eco_strings / 1024, eco_smem);

	Debug.fatal(DEBUG_INFO, "Out of memory. Memory request: %u mb", size / 1024);
	TerminateProcess(GetCurrentProcess(), -1);
 	return					1;
}
 

 
typedef long WINAPI UnhandledExceptionFilterType(struct _EXCEPTION_POINTERS* pExceptionInfo);
typedef long (*PFNCHFILTFN) (EXCEPTION_POINTERS* pExPtrs);
extern "C" BOOL  SetCrashHandlerFilter(PFNCHFILTFN pFn);

static UnhandledExceptionFilterType* previous_filter = 0;
 
typedef BOOL(WINAPI* MINIDUMPWRITEDUMP)(HANDLE hProcess, DWORD dwPid, HANDLE hFile, MINIDUMP_TYPE DumpType,
	CONST PMINIDUMP_EXCEPTION_INFORMATION ExceptionParam,
	CONST PMINIDUMP_USER_STREAM_INFORMATION UserStreamParam,
	CONST PMINIDUMP_CALLBACK_INFORMATION CallbackParam
	);

// TODO: windows specific stuff, Linux would require debugging tools and APIs like `libunwind`, `libbfd`, and `gdb`...
void save_mini_dump(_EXCEPTION_POINTERS* pExceptionInfo)
{
	// firstly see if dbghelp.dll is around and has the function we need
	// look next to the EXE first, as the one in System32 might be old 
	// (e.g. Windows 2000)
	HMODULE hDll = nullptr;
	string_path		szDbgHelpPath;

	if (GetModuleFileNameA(nullptr, szDbgHelpPath, _MAX_PATH))
	{
		char* pSlash = strchr(szDbgHelpPath, '\\');
		if (pSlash)
		{
			xr_strcpy(pSlash + 1, sizeof(szDbgHelpPath) - (pSlash - szDbgHelpPath), "DBGHELP.DLL");
			hDll = ::LoadLibraryA(szDbgHelpPath);
		}
	}

	if (hDll == nullptr)
	{
		// load any version we can
		hDll = ::LoadLibraryA("DBGHELP.DLL");
	}

	const char* szResult = nullptr;

	if (hDll)
	{
		MINIDUMPWRITEDUMP pDump = (MINIDUMPWRITEDUMP)::GetProcAddress(hDll, "MiniDumpWriteDump");
		if (pDump)
		{
			string_path	szDumpPath;
			string_path	szScratch;
			string64	t_stemp;

			timestamp(t_stemp);
			xr_strcpy(szDumpPath, Core.ApplicationName);
			xr_strcat(szDumpPath, "_");
			xr_strcat(szDumpPath, Core.UserName);
			xr_strcat(szDumpPath, "_");
			xr_strcat(szDumpPath, t_stemp);
			xr_strcat(szDumpPath, ".mdmp");

			__try {
				if (FS.path_exist("$logs$"))
					FS.update_path(szDumpPath, "$logs$", szDumpPath);
			}
			__except (EXCEPTION_EXECUTE_HANDLER) {
				string_path	temp;
				xr_strcpy(temp, szDumpPath);
				xr_strcpy(szDumpPath, "logs/");
				xr_strcat(szDumpPath, temp);
			}

			// create the file
			HANDLE hFile = ::CreateFileA(szDumpPath, GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (INVALID_HANDLE_VALUE == hFile)
			{
				// try to place into current directory
				MoveMemory(szDumpPath, szDumpPath + 5, strlen(szDumpPath));
				hFile = ::CreateFileA(szDumpPath, GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			}
			if (hFile != INVALID_HANDLE_VALUE)
			{
				_MINIDUMP_EXCEPTION_INFORMATION ExInfo;

				ExInfo.ThreadId = ::GetCurrentThreadId();
				ExInfo.ExceptionPointers = pExceptionInfo;
				ExInfo.ClientPointers = false;

				// MINIDUMP_TYPE dump_flags =
				// 	(MINIDUMP_TYPE)(
				// 		MiniDumpWithIndirectlyReferencedMemory |
				// 		MiniDumpScanMemory |
				// 		MiniDumpWithThreadInfo |
				// 		MiniDumpWithHandleData
				// 		);

				// MINIDUMP_TYPE	dump_flags = MINIDUMP_TYPE(
				// 	MiniDumpNormal |
				// 	MiniDumpWithDataSegs |
				// 	MiniDumpWithHandleData | 
				// 	MiniDumpFilterMemory |
				// 	MiniDumpScanMemory);

				MINIDUMP_TYPE	dump_flags = MINIDUMP_TYPE(MiniDumpNormal | MiniDumpFilterMemory | MiniDumpScanMemory);


				BOOL bOK = pDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, dump_flags, &ExInfo, nullptr, nullptr);
				if (bOK)
				{
					xr_sprintf(szScratch, "Saved dump file to '%s'", szDumpPath);
					szResult = szScratch;
					//					retval = EXCEPTION_EXECUTE_HANDLER;
				}
				else
				{
					xr_sprintf(szScratch, "Failed to save dump file to '%s' (error %d)", szDumpPath, GetLastError());
					szResult = szScratch;
				}
				::CloseHandle(hFile);
			}
			else
			{
				xr_sprintf(szScratch, "Failed to create dump file '%s' (error %d)", szDumpPath, GetLastError());
				szResult = szScratch;
			}
		}
		else
		{
			szResult = "DBGHELP.DLL too old";
		}
	}
	else
	{
		szResult = "DBGHELP.DLL not found";
	}
}
  
void format_message(LPSTR buffer, const u32& buffer_size)
{
	LPVOID		message;
	DWORD		error_code = GetLastError();

	if (!error_code) {
		*buffer = 0;
		return;
	}

	FormatMessageA(
		FORMAT_MESSAGE_ALLOCATE_BUFFER |
		FORMAT_MESSAGE_FROM_SYSTEM,
		nullptr,
		error_code,
		MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		(LPSTR)&message,
		0,
		nullptr
	);

	xr_sprintf(buffer, buffer_size, "[error][%8d]    : %s", error_code, message);
	LocalFree(message);
}

bool isSkippedCode(DWORD code)
{
	switch (code)
	{
	case 0xE06D7363:		// Scheduler_detach
	case 0x40010006:		// OpenAL
	case 0x406D1388:		// Thread Code Generated
 
	case 0xE24C4A02:		// LuaJit, or Bind
	case 0xE24C4A03:		// LuaJit, or Bind
		return true;
	}

	return false;
}
 
LPCSTR GetErrorCode(DWORD ep)
{
	switch (ep)
	{
	case EXCEPTION_ACCESS_VIOLATION:        return "EXCEPTION_ACCESS_VIOLATION";
	case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:   return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
	case EXCEPTION_BREAKPOINT:              return "EXCEPTION_BREAKPOINT";
	case EXCEPTION_DATATYPE_MISALIGNMENT:   return "EXCEPTION_DATATYPE_MISALIGNMENT";
	case EXCEPTION_FLT_DENORMAL_OPERAND:    return "EXCEPTION_FLT_DENORMAL_OPERAND";
	case EXCEPTION_FLT_DIVIDE_BY_ZERO:      return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
	case EXCEPTION_FLT_INEXACT_RESULT:      return "EXCEPTION_FLT_INEXACT_RESULT";
	case EXCEPTION_FLT_OVERFLOW:            return "EXCEPTION_FLT_OVERFLOW";
	case EXCEPTION_FLT_UNDERFLOW:           return "EXCEPTION_FLT_UNDERFLOW";
	case EXCEPTION_ILLEGAL_INSTRUCTION:     return "EXCEPTION_ILLEGAL_INSTRUCTION";
	case EXCEPTION_IN_PAGE_ERROR:           return "EXCEPTION_IN_PAGE_ERROR";
	case EXCEPTION_INT_DIVIDE_BY_ZERO:      return "EXCEPTION_INT_DIVIDE_BY_ZERO";
	case EXCEPTION_INT_OVERFLOW:            return "EXCEPTION_INT_OVERFLOW";
	case EXCEPTION_INVALID_DISPOSITION:     return "EXCEPTION_INVALID_DISPOSITION";
	case EXCEPTION_NONCONTINUABLE_EXCEPTION:return "EXCEPTION_NONCONTINUABLE_EXCEPTION";
	case EXCEPTION_PRIV_INSTRUCTION:        return "EXCEPTION_PRIV_INSTRUCTION";
	case EXCEPTION_SINGLE_STEP:             return "EXCEPTION_SINGLE_STEP";
	case EXCEPTION_STACK_OVERFLOW:          return "EXCEPTION_STACK_OVERFLOW";
	default:                                return "UNKNOWN_EXCEPTION";
	}
}
 
void LogSEHException(char * prefix_error, EXCEPTION_POINTERS* ex_p, bool log, bool dump)
{
	const EXCEPTION_RECORD* rec = ex_p->ExceptionRecord;
	const CONTEXT* ctx = ex_p->ContextRecord;

	DWORD code = rec->ExceptionCode;
	DWORD threadId = GetCurrentThreadId();

	Msg("===== [%s] =====", prefix_error);
 	Msg("Thread ID: %lu", threadId);
	Msg("Exception Code: 0x%08X (%s)", code, GetErrorCode(code));
	Msg("Exception Address: 0x%p", rec->ExceptionAddress);
	Msg("Exception Flags: 0x%X", rec->ExceptionFlags);

	if (code == EXCEPTION_ACCESS_VIOLATION)
	{
		ULONG_PTR accessType = rec->ExceptionInformation[0];
		ULONG_PTR address    = rec->ExceptionInformation[1];

		const char* typeStr =
			accessType == 0 ? "Read" :
			accessType == 1 ? "Write" :
			accessType == 8 ? "DEP" :
			"Unknown";

		Msg("Access Violation Type: %s", typeStr);
		Msg("Accessed Address: 0x%p", (void*)address);
	}
 	 
#ifdef _WIN64
	Msg("RIP: 0x%llX  RSP: 0x%llX  RBP: 0x%llX",
		ctx->Rip, ctx->Rsp, ctx->Rbp);

	Msg("RAX: 0x%llX  RBX: 0x%llX  RCX: 0x%llX",
		ctx->Rax, ctx->Rbx, ctx->Rcx);

	Msg("RDX: 0x%llX  RSI: 0x%llX  RDI: 0x%llX",
		ctx->Rdx, ctx->Rsi, ctx->Rdi);
#else
	Msg("EIP: 0x%08X  ESP: 0x%08X  EBP: 0x%08X",
		ctx->Eip, ctx->Esp, ctx->Ebp);

	Msg("EAX: 0x%08X  EBX: 0x%08X  ECX: 0x%08X",
		ctx->Eax, ctx->Ebx, ctx->Ecx);

	Msg("EDX: 0x%08X  ESI: 0x%08X  EDI: 0x%08X",
		ctx->Edx, ctx->Esi, ctx->Edi);
#endif
 
	Msg("================================");
 	if (dump)
	{
		Debug.LogStackTrace("StackTrace SEH:");
		save_mini_dump(ex_p);
	}

	// Copy To Clipboard 
	if (log)
	{
		string1024 tmp_buffer;

		if (code == EXCEPTION_ACCESS_VIOLATION)
		{
			ULONG_PTR accessType = rec->ExceptionInformation[0];
			ULONG_PTR address = rec->ExceptionInformation[1];

			const char * typeStr =
				accessType == 0 ? "Read" :
				accessType == 1 ? "Write" :
				accessType == 8 ? "DEP" :
				"Unknown";

			sprintf_s(tmp_buffer,
				"===== [CRITICAL_ERROR] ===== \n"
				"Thread ID: %lu \n"
				"Exception Code: 0x%08X (%s) \n"
				"Exception Address: 0x%p \n"
				"Exception Flags: 0x%X \n"
				"Access Violation Type: %s \n"
				"Accessed Address: 0x%p \n",
 				threadId,
				code, GetErrorCode(code),
				rec->ExceptionAddress,
				rec->ExceptionFlags,
				typeStr,
				address );
		}
		else
		{
			sprintf_s(tmp_buffer,
				"===== [CRITICAL_ERROR] ===== \n"
				"Thread ID: %lu \n"
				"Exception Code: 0x%08X (%s) \n"
				"Exception Address: 0x%p \n"
				"Exception Flags: 0x%X \n",
 				threadId,
				code, GetErrorCode(code),
				rec->ExceptionAddress,
				rec->ExceptionFlags);
		}

		os_clipboard::copy_to_clipboard(tmp_buffer);
	}
}

LONG WINAPI UnhandledFilter(_EXCEPTION_POINTERS* pExceptionInfo)
{
	Msg("! (UnhandledFilter) Crash.");

	if (LogInitialized)
	{
  		LogSEHException("UNHANDLED FILTER", pExceptionInfo, true, true);
	}
	else
	{
		save_mini_dump(pExceptionInfo);
	}

	return EXCEPTION_CONTINUE_SEARCH;
}

static LONG CALLBACK VectoredHandler(EXCEPTION_POINTERS* ep)
{
	DWORD Code = ep->ExceptionRecord->ExceptionCode;
	if (isSkippedCode(Code)) return EXCEPTION_CONTINUE_SEARCH;

	if (IsDebuggerPresent())
		DebugBreak();

	return EXCEPTION_CONTINUE_SEARCH;
}
 
//////////////////////////////////////////////////////////////////////
void _terminate()
{
	if (IsDebuggerPresent())
		DebugBreak();

	Msg("_Terminate");
 	string4096				assertion_info;

	Debug.gather_info(
		//gather_info				(
		"<no expression>",
		"Unexpected application termination",
		0,
		0,
#ifdef ANONYMOUS_BUILD
		"",
		0,
#else
		__FILE__,
		__LINE__,
#endif
#ifndef _EDITOR
		__FUNCTION__,
#else // _EDITOR
		"",
#endif // _EDITOR
		assertion_info
	);

	LPCSTR endline = "\r\n";
	LPSTR buffer = assertion_info + xr_strlen(assertion_info);
	buffer += xr_sprintf(buffer, xr_strlen(assertion_info), "Press OK to abort execution%s", endline);

	Msg("Terminate: \\n %s", buffer);
}
 
IC void handler_base(const char* reason_string)
{
	Msg("* Debug Hundler Invoked: %s", reason_string);
	bool skip;
  	Debug.LogStackTrace("* StackTrace:", true);
}

void invalid_parameter_handler(const wchar_t* expression, const wchar_t* function, const wchar_t* file, unsigned int line, uintptr_t reserved)
{
	string4096	expression_,
		function_,
		file_;

	size_t converted_chars = 0;

	if (expression)
		wcstombs_s(&converted_chars, expression_, sizeof(expression_), expression, (wcslen(expression) + 1) * 2 * sizeof(char));
	else
		xr_strcpy(expression_, "");

	if (function)
		wcstombs_s(&converted_chars, function_, sizeof(function_), function, (wcslen(function) + 1) * 2 * sizeof(char));
	else
		xr_strcpy(function_, __FUNCTION__);

	if (file)
		wcstombs_s(&converted_chars, file_, sizeof(file_), file, (wcslen(file) + 1) * 2 * sizeof(char));
	else
	{
		line = __LINE__;
		xr_strcpy(file_, __FILE__);
	}

	// bool skip;
	// Debug.backend("Error handler is invoked!", expression_, nullptr, nullptr, file_, line, function_, skip);
}
  
void __cdecl debug_on_thread_spawn(void)
{
	// SetUnhandledExceptionFilter(UnhandledFilter);
	// g_vectoredHandle =	AddVectoredExceptionHandler(1, VectoredHandler);
}

void xrDebug::_initialize(const bool& dedicated)
{
	symEngineInitialized = false;
	 
	static bool is_dedicated = dedicated;
	previous_filter = ::SetUnhandledExceptionFilter(UnhandledFilter);	// exception handler to all "unhandled" exceptions
   	
	// Для дебага перехватывает все !
	g_vectoredHandle = AddVectoredExceptionHandler(1, VectoredHandler);
  
	auto abort_handler = [](int signal) { handler_base("Application is aborting"); };
	auto floating_point_handler = [](int signal) { handler_base("Floating point error"); };
	auto pure_call_handler = []() { handler_base("Pure virtual function call"); };
	auto illegal_instruction_handler = [](int signal) { handler_base("Illegal instruction"); };

	signal(SIGABRT, abort_handler);
	signal(SIGFPE, floating_point_handler);
	signal(SIGILL, illegal_instruction_handler);

	_set_invalid_parameter_handler(&invalid_parameter_handler);

	_set_new_mode(1);
	_set_new_handler(&out_of_memory_handler);

	_set_purecall_handler(pure_call_handler);
}
