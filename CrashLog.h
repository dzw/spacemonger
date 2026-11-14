
#ifndef CRASHLOG_H
#define CRASHLOG_H

#include <windows.h>

// Unhandled-exception logging for SpaceMonger.  The original 2.1 binary
// shipped with an external anticrash.dll that wrote crash.log files beside
// the executable; this is the standalone equivalent, with two corrections
// over the original:
//   - the OS version is read via RtlGetVersion, because GetVersionEx lies
//     about the version on modern Windows (the original's logs recorded
//     "unknown Windows version 6.2.9200" on Windows 8+), and
//   - there is no external DLL dependency.
//
// Everything here uses only Win32 calls with no CRT heap activity, so the
// filter stays as safe as practical inside a crashed process.  The logging
// core (SM_WriteCrashLog) takes an explicit path so a test target can verify
// the file output directly with a fabricated EXCEPTION_POINTERS.

#ifndef SM_VERSION
#define SM_VERSION "1.5.0"
#endif

#define SM_CRASHLOG_NAME		L"crash.log"
#define SM_CRASHLOG_TEMPNAME	L"SpaceMonger-crash.log"

inline BOOL SM_WriteCrashLog(EXCEPTION_POINTERS *info, const wchar_t *logPath);
inline LONG WINAPI SM_CrashFilter(EXCEPTION_POINTERS *info);
inline void SM_InstallCrashLog(void);

inline void SM_AppendHexBytes(char **p, const unsigned char *bytes, int count)
{
	int i;
	for (i = 0; i < count; i++)
		*p += wsprintfA(*p, "%02X ", bytes[i]);
}

inline BOOL SM_WriteCrashLog(EXCEPTION_POINTERS *info, const wchar_t *logPath)
{
	EXCEPTION_RECORD *rec;
	CONTEXT *ctx;
	char buffer[8192];
	char *p = buffer;
	char eipBytes[16];
	int eipCount = 0;
	ULONG_PTR stackWords[16];
	int stackCount = 0;
	SYSTEMTIME st;
	char exePathA[MAX_PATH];
	char moduleA[MAX_PATH];
	wchar_t exePathW[MAX_PATH];
	wchar_t moduleW[MAX_PATH];
	HMODULE modHandle = NULL;
	HANDLE file;
	DWORD written;
	DWORD attrs;

	if (info == NULL || logPath == NULL || logPath[0] == 0) return FALSE;
	rec = info->ExceptionRecord;
	ctx = info->ContextRecord;
	if (rec == NULL || ctx == NULL) return FALSE;

	// Snapshot the faulting instruction bytes and the top of the stack while
	// inside the (presumably) faulting thread, guarding every read.  The
	// CONTEXT layout differs per architecture (x86, x64, ARM64).
	{
#if defined(_M_ARM64) || defined(_M_ARM64EC)
		const unsigned char *eip = (const unsigned char *)ctx->Pc;
		const ULONG_PTR *stack = (const ULONG_PTR *)ctx->Sp;
#elif defined(_M_X64)
		const unsigned char *eip = (const unsigned char *)ctx->Rip;
		const ULONG_PTR *stack = (const ULONG_PTR *)ctx->Rsp;
#else
		const unsigned char *eip = (const unsigned char *)ctx->Eip;
		const ULONG_PTR *stack = (const ULONG_PTR *)ctx->Esp;
#endif
		__try {
			for (eipCount = 0; eipCount < 16; eipCount++) eipBytes[eipCount] = eip[eipCount];
		} __except(EXCEPTION_EXECUTE_HANDLER) { }
		__try {
			for (stackCount = 0; stackCount < 16; stackCount++) stackWords[stackCount] = stack[stackCount];
		} __except(EXCEPTION_EXECUTE_HANDLER) { }
	}

	p += wsprintfA(p, "SpaceMonger v%s\n\n", SM_VERSION);
	p += wsprintfA(p, "SpaceMonger caused an Exception (0x%08lX)\n", rec->ExceptionCode);
	if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
			| GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			(LPCWSTR)rec->ExceptionAddress, &modHandle)
		&& modHandle != NULL
		&& GetModuleFileNameW(modHandle, moduleW, MAX_PATH) > 0) {
		moduleA[0] = 0;
		WideCharToMultiByte(CP_ACP, 0, moduleW, -1, moduleA, MAX_PATH, NULL, NULL);
		p += wsprintfA(p, "in module %s at ", moduleA);
	} else {
		p += wsprintfA(p, "at ");
	}
#ifdef _WIN64
	p += wsprintfA(p, "%08X%08X.\n\n", (DWORD)((ULONG_PTR)rec->ExceptionAddress >> 32),
		(DWORD)((ULONG_PTR)rec->ExceptionAddress & 0xFFFFFFFFu));
#else
	p += wsprintfA(p, "%08lX.\n\n", (DWORD)(ULONG_PTR)rec->ExceptionAddress);
#endif

	GetLocalTime(&st);
	p += wsprintfA(p, "Exception caught in thread %lu.\nError occurred at %d/%d/%d %02d:%02d:%02d.\n",
		GetCurrentThreadId(), st.wMonth, st.wDay, st.wYear,
		st.wHour, st.wMinute, st.wSecond);

	exePathA[0] = 0;
	if (GetModuleFileNameW(NULL, exePathW, MAX_PATH) > 0) {
		WideCharToMultiByte(CP_ACP, 0, exePathW, -1, exePathA, MAX_PATH, NULL, NULL);
		p += wsprintfA(p, "%s, run by ", exePathA);
		{
			// Look GetUserNameW up dynamically so this header pulls in no
			// extra import libraries for the test target.
			typedef BOOL (WINAPI *GetUserNameWFunc)(LPWSTR, LPDWORD);
			HMODULE advapi = GetModuleHandleW(L"advapi32.dll");
			GetUserNameWFunc getUserName = advapi != NULL
				? (GetUserNameWFunc)GetProcAddress(advapi, "GetUserNameW") : NULL;
			if (getUserName != NULL) {
				wchar_t userW[256];
				DWORD userLen = 256;
				if (getUserName(userW, &userLen)) {
					char userA[256];
					userA[0] = 0;
					WideCharToMultiByte(CP_ACP, 0, userW, -1, userA, 256, NULL, NULL);
					p += wsprintfA(p, "%s", userA);
				}
			}
		}
		p += wsprintfA(p, ".\n");
	}

	// RtlGetVersion, loaded dynamically: the accurate replacement for the
	// GetVersionEx call that misreported Windows versions in the original.
	{
		typedef LONG (WINAPI *RtlGetVersionFunc)(PRTL_OSVERSIONINFOW);
		HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
		RtlGetVersionFunc rtlGetVersion = ntdll != NULL
			? (RtlGetVersionFunc)GetProcAddress(ntdll, "RtlGetVersion") : NULL;
		if (rtlGetVersion != NULL) {
			RTL_OSVERSIONINFOW osi;
			ZeroMemory(&osi, sizeof(osi));
			osi.dwOSVersionInfoSize = sizeof(osi);
			if (rtlGetVersion(&osi) == 0)
				p += wsprintfA(p, "Operating system: Windows %lu.%lu build %lu.\n",
					osi.dwMajorVersion, osi.dwMinorVersion, osi.dwBuildNumber);
		}
	}

	{
		SYSTEM_INFO si;
		GetSystemInfo(&si);
		p += wsprintfA(p, "%lu processor(s).\n\n",
			(DWORD)si.dwNumberOfProcessors);
	}

	if (rec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION
		&& rec->NumberParameters >= 2) {
		const char *op = rec->ExceptionInformation[0] == 0 ? "Read from location"
			: rec->ExceptionInformation[0] == 1 ? "Write to location" : NULL;
		if (op != NULL) {
#if defined(_M_ARM64) || defined(_M_ARM64EC) || defined(_M_X64)
			ULONG_PTR addr = (ULONG_PTR)rec->ExceptionInformation[1];
			p += wsprintfA(p, "%s %08X%08X caused an access violation.\n\n",
				op, (DWORD)(addr >> 32), (DWORD)addr);
#else
			p += wsprintfA(p, "%s %08lX caused an access violation.\n\n",
				op, (DWORD)rec->ExceptionInformation[1]);
#endif
		}
	}

	p += wsprintfA(p, "Context:\n");
#if defined(_M_ARM64) || defined(_M_ARM64EC)
	p += wsprintfA(p, "PC:  %08X%08X  CPSR: %08lX\n",
		(DWORD)(ctx->Pc >> 32), (DWORD)ctx->Pc, ctx->Cpsr);
	p += wsprintfA(p, "SP:  %08X%08X\n", (DWORD)(ctx->Sp >> 32), (DWORD)ctx->Sp);
	{
		const ULONG64 *x = &ctx->X[0];
		for (int xr = 0; xr + 1 <= 29; xr += 2)
			p += wsprintfA(p, "X%-2d: %08X%08X  X%-2d: %08X%08X\n",
				xr, (DWORD)(x[xr] >> 32), (DWORD)x[xr],
				xr + 1, (DWORD)(x[xr + 1] >> 32), (DWORD)x[xr + 1]);
	}
#elif defined(_M_X64)
	p += wsprintfA(p, "RIP: %08X%08X  RFLAGS: %08lX\n",
		(DWORD)(ctx->Rip >> 32), (DWORD)ctx->Rip, ctx->EFlags);
	p += wsprintfA(p, "RAX: %08X%08X  RBX: %08X%08X\n",
		(DWORD)(ctx->Rax >> 32), (DWORD)ctx->Rax, (DWORD)(ctx->Rbx >> 32), (DWORD)ctx->Rbx);
	p += wsprintfA(p, "RCX: %08X%08X  RDX: %08X%08X\n",
		(DWORD)(ctx->Rcx >> 32), (DWORD)ctx->Rcx, (DWORD)(ctx->Rdx >> 32), (DWORD)ctx->Rdx);
	p += wsprintfA(p, "RSI: %08X%08X  RDI: %08X%08X\n",
		(DWORD)(ctx->Rsi >> 32), (DWORD)ctx->Rsi, (DWORD)(ctx->Rdi >> 32), (DWORD)ctx->Rdi);
	p += wsprintfA(p, "RBP: %08X%08X  RSP: %08X%08X\n",
		(DWORD)(ctx->Rbp >> 32), (DWORD)ctx->Rbp, (DWORD)(ctx->Rsp >> 32), (DWORD)ctx->Rsp);
	p += wsprintfA(p, "R8:  %08X%08X  R9:  %08X%08X\n",
		(DWORD)(ctx->R8 >> 32), (DWORD)ctx->R8, (DWORD)(ctx->R9 >> 32), (DWORD)ctx->R9);
	p += wsprintfA(p, "R10: %08X%08X  R11: %08X%08X\n",
		(DWORD)(ctx->R10 >> 32), (DWORD)ctx->R10, (DWORD)(ctx->R11 >> 32), (DWORD)ctx->R11);
	p += wsprintfA(p, "R12: %08X%08X  R13: %08X%08X\n",
		(DWORD)(ctx->R12 >> 32), (DWORD)ctx->R12, (DWORD)(ctx->R13 >> 32), (DWORD)ctx->R13);
	p += wsprintfA(p, "R14: %08X%08X  R15: %08X%08X\n",
		(DWORD)(ctx->R14 >> 32), (DWORD)ctx->R14, (DWORD)(ctx->R15 >> 32), (DWORD)ctx->R15);
#else
	p += wsprintfA(p, "EIP:    %08lX  EFLAGS: %08lX\n", ctx->Eip, ctx->EFlags);
	p += wsprintfA(p, "EAX:    %08lX  EBX:    %08lX\n", ctx->Eax, ctx->Ebx);
	p += wsprintfA(p, "ECX:    %08lX  EDX:    %08lX\n", ctx->Ecx, ctx->Edx);
	p += wsprintfA(p, "ESI:    %08lX  EDI:    %08lX\n", ctx->Esi, ctx->Edi);
	p += wsprintfA(p, "EBP:    %08lX  ESP:    %08lX\n", ctx->Ebp, ctx->Esp);
	p += wsprintfA(p, "SegCs:  %08lX  SegSs:  %08lX\n", ctx->SegCs, ctx->SegSs);
#endif

	if (eipCount > 0) {
		p += wsprintfA(p, "\nBytes at ");
#if defined(_M_ARM64) || defined(_M_ARM64EC)
		p += wsprintfA(p, "PC");
#elif defined(_M_X64)
		p += wsprintfA(p, "RIP");
#else
		p += wsprintfA(p, "CS:EIP");
#endif
		p += wsprintfA(p, ":\n");
		SM_AppendHexBytes(&p, (const unsigned char *)eipBytes, eipCount);
		p += wsprintfA(p, "\n");
	}

	if (stackCount > 0) {
		int i;
		p += wsprintfA(p, "\nStack:\n");
#if defined(_M_ARM64) || defined(_M_ARM64EC) || defined(_M_X64)
		for (i = 0; i < stackCount; i++) {
#if defined(_M_ARM64) || defined(_M_ARM64EC)
			if ((i & 1) == 0) p += wsprintfA(p, "SP+%02X: ", i * 8);
#else
			if ((i & 1) == 0) p += wsprintfA(p, "RSP+%02X: ", i * 8);
#endif
			p += wsprintfA(p, "%08X%08X ", (DWORD)(stackWords[i] >> 32), (DWORD)stackWords[i]);
			if ((i & 1) == 1 || i == stackCount - 1) p += wsprintfA(p, "\n");
		}
#else
		for (i = 0; i < stackCount; i++) {
			if ((i & 3) == 0) p += wsprintfA(p, "ESP+%02X: ", i * 4);
			p += wsprintfA(p, "%08lX ", (DWORD)stackWords[i]);
			if ((i & 3) == 3 || i == stackCount - 1) p += wsprintfA(p, "\n");
		}
#endif
	}

	file = CreateFileW(logPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file == INVALID_HANDLE_VALUE) return FALSE;
	if (!WriteFile(file, buffer, (DWORD)(p - buffer), &written, NULL)) {
		CloseHandle(file);
		return FALSE;
	}
	CloseHandle(file);
	attrs = GetFileAttributesW(logPath);
	return attrs != INVALID_FILE_ATTRIBUTES;
}

inline LONG WINAPI SM_CrashFilter(EXCEPTION_POINTERS *info)
{
	wchar_t exePath[MAX_PATH];
	wchar_t logPath[MAX_PATH + 32];
	wchar_t tempPath[MAX_PATH];
	wchar_t *slash;

	if (info == NULL) return EXCEPTION_EXECUTE_HANDLER;

	// Write beside the executable first (matching the original's anticrash
	// behavior); if the directory is read-only, fall back to %TEMP%.
	if (GetModuleFileNameW(NULL, exePath, MAX_PATH) > 0) {
		slash = exePath + lstrlenW(exePath);
		while (slash > exePath && slash[-1] != L'\\' && slash[-1] != L'/') slash--;
		lstrcpynW(logPath, exePath, (int)(slash - exePath) + 1);
		lstrcatW(logPath, L"\\");
		lstrcatW(logPath, SM_CRASHLOG_NAME);
		if (SM_WriteCrashLog(info, logPath)) return EXCEPTION_EXECUTE_HANDLER;
	}

	tempPath[0] = 0;
	if (GetTempPathW(MAX_PATH, tempPath) > 0) {
		lstrcpynW(logPath, tempPath, MAX_PATH);
		lstrcatW(logPath, SM_CRASHLOG_TEMPNAME);
		if (SM_WriteCrashLog(info, logPath)) return EXCEPTION_EXECUTE_HANDLER;
	}

	return EXCEPTION_EXECUTE_HANDLER;
}

inline void SM_InstallCrashLog(void)
{
	SetUnhandledExceptionFilter(SM_CrashFilter);
}

#endif
