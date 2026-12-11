#include <windows.h>
#include "../CmdLine.h"

#include <stdio.h>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			return 0; \
		} \
	} while (0)

static int defaults_with_no_arguments()
{
	const wchar_t *argv[] = { L"spacemonger.exe" };
	SM_CommandLine cl;
	SM_ParseCommandLine(1, argv, &cl);
	CHECK(cl.show_help == 0);
	CHECK(cl.showcmd_override == -1);
	CHECK(cl.config_path == NULL);
	CHECK(cl.scan_path == NULL);
	CHECK(cl.bad_option == NULL);
	return 1;
}

static int help_options()
{
	const wchar_t *a[] = { L"p", L"--help" };
	const wchar_t *b[] = { L"p", L"-h" };
	const wchar_t *c[] = { L"p", L"/?" };
	SM_CommandLine cl;
	SM_ParseCommandLine(2, a, &cl);
	CHECK(cl.show_help == 1);
	SM_ParseCommandLine(2, b, &cl);
	CHECK(cl.show_help == 1);
	SM_ParseCommandLine(2, c, &cl);
	CHECK(cl.show_help == 1);
	return 1;
}

static int show_state_options()
{
	SM_CommandLine cl;
	const wchar_t *max[] = { L"p", L"--maximized" };
	const wchar_t *min[] = { L"p", L"--minimized" };
	const wchar_t *hid[] = { L"p", L"--hidden" };
	const wchar_t *multi[] = { L"p", L"--minimized", L"--maximized" };
	const wchar_t *caseT[] = { L"p", L"--MAXIMIZED" };

	SM_ParseCommandLine(2, max, &cl);
	CHECK(cl.showcmd_override == SW_SHOWMAXIMIZED);
	SM_ParseCommandLine(2, min, &cl);
	CHECK(cl.showcmd_override == SW_SHOWMINIMIZED);
	SM_ParseCommandLine(2, hid, &cl);
	CHECK(cl.showcmd_override == SW_HIDE);
	SM_ParseCommandLine(3, multi, &cl);
	CHECK(cl.showcmd_override == SW_SHOWMAXIMIZED);
	SM_ParseCommandLine(2, caseT, &cl);
	CHECK(cl.showcmd_override == SW_SHOWMAXIMIZED);
	return 1;
}

static int config_option()
{
	SM_CommandLine cl;
	const wchar_t *shortForm[] = { L"p", L"-c", L"my.ini" };
	const wchar_t *longForm[] = { L"p", L"--config", L"C:\\cfg\\space.ini" };
	const wchar_t *missing[] = { L"p", L"--config" };
	const wchar_t *empty[] = { L"p", L"--config", L"" };

	SM_ParseCommandLine(3, shortForm, &cl);
	CHECK(cl.config_path != NULL && wcscmp(cl.config_path, L"my.ini") == 0);
	SM_ParseCommandLine(3, longForm, &cl);
	CHECK(cl.config_path != NULL && wcscmp(cl.config_path, L"C:\\cfg\\space.ini") == 0);
	SM_ParseCommandLine(2, missing, &cl);
	CHECK(cl.bad_option != NULL && wcscmp(cl.bad_option, L"--config") == 0);
	SM_ParseCommandLine(3, empty, &cl);
	CHECK(cl.bad_option != NULL);
	return 1;
}

static int positional_path()
{
	SM_CommandLine cl;
	const wchar_t *plain[] = { L"p", L"C:\\" };
	const wchar_t *mixed[] = { L"p", L"--maximized", L"D:\\data", L"-c", L"x.ini" };

	SM_ParseCommandLine(2, plain, &cl);
	CHECK(cl.scan_path != NULL && wcscmp(cl.scan_path, L"C:\\") == 0);
	SM_ParseCommandLine(5, mixed, &cl);
	CHECK(cl.scan_path != NULL && wcscmp(cl.scan_path, L"D:\\data") == 0);
	CHECK(cl.config_path != NULL && wcscmp(cl.config_path, L"x.ini") == 0);
	CHECK(cl.showcmd_override == SW_SHOWMAXIMIZED);
	CHECK(cl.bad_option == NULL);
	return 1;
}

static int errors()
{
	SM_CommandLine cl;
	const wchar_t *unknown[] = { L"p", L"--bogus" };
	const wchar_t *extraPath[] = { L"p", L"C:\\", L"D:\\" };

	SM_ParseCommandLine(2, unknown, &cl);
	CHECK(cl.bad_option != NULL && wcscmp(cl.bad_option, L"--bogus") == 0);
	SM_ParseCommandLine(3, extraPath, &cl);
	CHECK(cl.bad_option != NULL && wcscmp(cl.bad_option, L"D:\\") == 0);
	return 1;
}

static int normalize_scan_path()
{
	wchar_t driveQuote[] = L"C:\"";
	SM_NormalizeScanPath(driveQuote);
	CHECK(wcscmp(driveQuote, L"C:\\") == 0);

	wchar_t drive[] = L"D:";
	SM_NormalizeScanPath(drive);
	CHECK(wcscmp(drive, L"D:\\") == 0);

	wchar_t folder[] = L"F:\\data\\";
	SM_NormalizeScanPath(folder);
	CHECK(wcscmp(folder, L"F:\\data\\") == 0);

	wchar_t folderQuote[] = L"F:\\data\\\"";
	SM_NormalizeScanPath(folderQuote);
	CHECK(wcscmp(folderQuote, L"F:\\data\\") == 0);

	// End to end: the command line Explorer builds from the shell verb.
	wchar_t cmd[] = L"\"sm.exe\" \"C:\\\"";
	int argc = 0;
	wchar_t **argv = CommandLineToArgvW(cmd, &argc);
	CHECK(argv != NULL && argc == 2);
	SM_CommandLine cl;
	SM_ParseCommandLine(argc, (const wchar_t **)argv, &cl);
	CHECK(cl.scan_path != NULL && wcscmp(cl.scan_path, L"C:\"") == 0);
	wchar_t path[16];
	lstrcpynW(path, cl.scan_path, 16);
	SM_NormalizeScanPath(path);
	CHECK(wcscmp(path, L"C:\\") == 0);
	LocalFree((HLOCAL)argv);
	return 1;
}

int main()
{
	if (!defaults_with_no_arguments()) return 1;
	if (!help_options()) return 1;
	if (!show_state_options()) return 1;
	if (!config_option()) return 1;
	if (!positional_path()) return 1;
	if (!errors()) return 1;
	if (!normalize_scan_path()) return 1;
	return 0;
}
