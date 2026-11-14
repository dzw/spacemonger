#include <windows.h>
#include "../CrashLog.h"

#include <stdio.h>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			return 0; \
		} \
	} while (0)

// Mirrors the crash from the original binary's crash.log that motivated this
// feature: an access violation reading 0x1FC through a near-NULL pointer.
static int write_log_for_access_violation()
{
	EXCEPTION_RECORD rec;
	CONTEXT ctx;
	EXCEPTION_POINTERS ep;
	ULONG_PTR stackValues[16] = { 0 };
	wchar_t logPath[MAX_PATH + 32];
	char buffer[8192] = { 0 };
	HANDLE file;
	DWORD readBytes = 0;
	int i;

	ZeroMemory(&rec, sizeof(rec));
	rec.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
	rec.ExceptionAddress = (PVOID)SM_InstallCrashLog;	// any address inside this module
	rec.NumberParameters = 2;
	rec.ExceptionInformation[0] = 0;	// read access
	rec.ExceptionInformation[1] = 0x1FC;

	ZeroMemory(&ctx, sizeof(ctx));
#if defined(_M_ARM64) || defined(_M_ARM64EC)
	ctx.Pc = (DWORD64)SM_InstallCrashLog;
	ctx.Sp = (DWORD64)stackValues;
	ctx.Cpsr = 0x10202;
#elif defined(_M_X64)
	ctx.Rip = (DWORD64)SM_InstallCrashLog;
	ctx.Rsp = (DWORD64)stackValues;
	ctx.Rax = 0x00000001;
	ctx.Rbx = 0x0593B240;
	ctx.Rsi = 0x1F8;
	ctx.EFlags = 0x10202;
#else
	ctx.Eip = (DWORD)SM_InstallCrashLog;
	ctx.Esp = (DWORD)stackValues;
	ctx.Eax = 0x00000001;
	ctx.Ebx = 0x0593B240;
	ctx.Esi = 0x1F8;
	ctx.EFlags = 0x10202;
#endif
	for (i = 0; i < 16; i++) stackValues[i] = (ULONG_PTR)0x11111100 + (ULONG_PTR)i;

	ep.ExceptionRecord = &rec;
	ep.ContextRecord = &ctx;

	if (GetTempPathW(MAX_PATH, logPath) == 0) return 0;
	lstrcatW(logPath, L"SM_test_crash.log");

	CHECK(SM_WriteCrashLog(&ep, logPath));

	file = CreateFileW(logPath, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	CHECK(file != INVALID_HANDLE_VALUE);
	CHECK(ReadFile(file, buffer, sizeof(buffer) - 1, &readBytes, NULL));
	CloseHandle(file);
	CHECK(readBytes > 100);
	buffer[readBytes < sizeof(buffer) - 1 ? readBytes : sizeof(buffer) - 1] = '\0';

	CHECK(strstr(buffer, "SpaceMonger v") == buffer);
	CHECK(strstr(buffer, "caused an Exception (0xC0000005)") != NULL);
	CHECK(strstr(buffer, "Read from location") != NULL);
	CHECK(strstr(buffer, "Operating system: Windows") != NULL);
	CHECK(strstr(buffer, "processor(s)") != NULL);
#if defined(_M_ARM64) || defined(_M_ARM64EC)
	CHECK(strstr(buffer, "PC:  ") != NULL);
	CHECK(strstr(buffer, "SP+00: ") != NULL);
#elif defined(_M_X64)
	CHECK(strstr(buffer, "RIP: ") != NULL);
	CHECK(strstr(buffer, "RSP+00: ") != NULL);
#else
	CHECK(strstr(buffer, "EIP:    ") != NULL);
	CHECK(strstr(buffer, "ESP+00: ") != NULL);
#endif

	DeleteFileW(logPath);
	return 1;
}

static int rejects_empty_input()
{
	EXCEPTION_RECORD rec;
	CONTEXT ctx;
	EXCEPTION_POINTERS ep;

	ZeroMemory(&rec, sizeof(rec));
	ZeroMemory(&ctx, sizeof(ctx));
	ep.ExceptionRecord = &rec;
	ep.ContextRecord = &ctx;

	CHECK(!SM_WriteCrashLog(&ep, NULL));
	CHECK(!SM_WriteCrashLog(&ep, L""));

	ep.ExceptionRecord = NULL;
	ep.ContextRecord = NULL;
	CHECK(!SM_WriteCrashLog(&ep, L"SM_test_crash.log"));
	return 1;
}

int main()
{
	if (!write_log_for_access_violation()) return 1;
	if (!rejects_empty_input()) return 1;
	return 0;
}
