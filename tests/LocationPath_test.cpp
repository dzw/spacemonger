// Tests for the Location bar's path normalizer (LocationPath.h): what a user
// types must come out as a path the scanner can be handed.

#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "LocationPath.h"

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			return 0; \
		} \
	} while (0)

static int plain_path_is_kept()
{
	wchar_t out[SM_LOCATIONPATH_MAX];

	CHECK(SM_NormalizeLocationPath(L"D:\\Games", out, SM_LOCATIONPATH_MAX));
	CHECK(wcscmp(out, L"D:\\Games") == 0);
	return 1;
}

static int surrounding_blanks_and_quotes_are_stripped()
{
	wchar_t out[SM_LOCATIONPATH_MAX];

	CHECK(SM_NormalizeLocationPath(L"   C:\\Windows  ", out, SM_LOCATIONPATH_MAX));
	CHECK(wcscmp(out, L"C:\\Windows") == 0);

	// Explorer's "Copy as path" wraps the path in double quotes.
	CHECK(SM_NormalizeLocationPath(L"\"C:\\Program Files\"", out, SM_LOCATIONPATH_MAX));
	CHECK(wcscmp(out, L"C:\\Program Files") == 0);

	CHECK(SM_NormalizeLocationPath(L"'C:\\Temp'", out, SM_LOCATIONPATH_MAX));
	CHECK(wcscmp(out, L"C:\\Temp") == 0);
	return 1;
}

static int forward_slashes_become_backslashes()
{
	wchar_t out[SM_LOCATIONPATH_MAX];

	CHECK(SM_NormalizeLocationPath(L"C:/Users/Public/Documents", out, SM_LOCATIONPATH_MAX));
	CHECK(wcscmp(out, L"C:\\Users\\Public\\Documents") == 0);
	return 1;
}

static int bare_drive_gets_a_root_slash()
{
	wchar_t out[SM_LOCATIONPATH_MAX];

	CHECK(SM_NormalizeLocationPath(L"D:", out, SM_LOCATIONPATH_MAX));
	CHECK(wcscmp(out, L"D:\\") == 0);

	// Already-rooted drives stay untouched.
	CHECK(SM_NormalizeLocationPath(L"D:\\", out, SM_LOCATIONPATH_MAX));
	CHECK(wcscmp(out, L"D:\\") == 0);
	return 1;
}

static int empty_input_is_rejected()
{
	wchar_t out[SM_LOCATIONPATH_MAX];
	int i;

	CHECK(!SM_NormalizeLocationPath(L"", out, SM_LOCATIONPATH_MAX));
	CHECK(!SM_NormalizeLocationPath(L"    ", out, SM_LOCATIONPATH_MAX));
	CHECK(!SM_NormalizeLocationPath(L"\"\"", out, SM_LOCATIONPATH_MAX));
	CHECK(!SM_NormalizeLocationPath(NULL, out, SM_LOCATIONPATH_MAX));
	CHECK(out[0] == 0);

	// A path that cannot fit the caller's buffer is rejected, not truncated.
	for (i = 0; i < 40; i++) out[i] = L'x';
	out[40] = 0;
	{
		// (`small` is a macro in the Windows headers, hence the odd name.)
		wchar_t narrowbuf[16];
		CHECK(!SM_NormalizeLocationPath(out, narrowbuf, 16));
	}
	return 1;
}

static int environment_variables_are_expanded()
{
	wchar_t out[SM_LOCATIONPATH_MAX];
	wchar_t expected[SM_LOCATIONPATH_MAX];
	wchar_t windir[MAX_PATH];

	CHECK(GetWindowsDirectoryW(windir, MAX_PATH) > 0);
	swprintf(expected, SM_LOCATIONPATH_MAX, L"%s\\System32", windir);
	CHECK(SM_NormalizeLocationPath(L"%SystemRoot%/System32", out, SM_LOCATIONPATH_MAX));
	CHECK(_wcsicmp(out, expected) == 0);
	return 1;
}

int main()
{
	if (!plain_path_is_kept()) return 1;
	if (!surrounding_blanks_and_quotes_are_stripped()) return 1;
	if (!forward_slashes_become_backslashes()) return 1;
	if (!bare_drive_gets_a_root_slash()) return 1;
	if (!empty_input_is_rejected()) return 1;
	if (!environment_variables_are_expanded()) return 1;
	return 0;
}
