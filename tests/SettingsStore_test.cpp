#include <windows.h>
#include "../Settings.h"

#include <stdio.h>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			return 0; \
		} \
	} while (0)

// The profile APIs only honor full paths (a bare file name is resolved
// against the Windows directory, not the current directory), so the tests
// build absolute paths for their fixture files.
static wchar_t kTestIniPath[MAX_PATH + 32];
static wchar_t kMissingPath[MAX_PATH + 32];

static int InitPaths(void)
{
	wchar_t cwd[MAX_PATH + 2];
	if (GetCurrentDirectoryW(MAX_PATH + 1, cwd) == 0) return 0;
	if (swprintf(kTestIniPath, MAX_PATH + 32, L"%s\\SM_test_settings.ini", cwd) < 0) return 0;
	if (swprintf(kMissingPath, MAX_PATH + 32, L"%s\\SM_no_such_settings.ini", cwd) < 0) return 0;
	return 1;
}

static void FillSampleSettings(CCurrentSettings *s)
{
	s->density = 2;
	s->file_color = 3;
	s->folder_color = 4;
	s->auto_rescan = 1;
	s->animated_zoom = 0;
	s->disable_delete = 1;
	s->rollover_box = 1;
	s->bias = 7;
	s->save_pos = 1;
	s->rect.left = 11;
	s->rect.top = 22;
	s->rect.right = 333;
	s->rect.bottom = 444;
	s->showcmd = SW_SHOWMAXIMIZED;
	s->show_name_tips = 0;
	s->nametip_delay = 333;
	s->show_info_tips = 1;
	s->infotip_flags = TIP_PATH|TIP_DATE;
	s->infotip_delay = 555;
	s->lang[0] = 'f';
	s->lang[1] = 'r';
	s->lang[2] = '\0';
	s->lang[3] = '\0';
	s->mapmode = 1;
	s->showunscanned = 0;
}

static int ini_round_trip()
{
	CCurrentSettings out, in;
	int valuesRead;

	// Drop any stale fixture left by an earlier failed run: it would add
	// extra keys and break the exact value count.
	DeleteFileW(kTestIniPath);
	FillSampleSettings(&out);
	SM_SaveSettingsIni(&out, kTestIniPath);

	in.Reset();
	valuesRead = SM_LoadSettingsIni(&in, kTestIniPath);
	CHECK(valuesRead >= 20);
	CHECK(in.density == out.density);
	CHECK(in.file_color == out.file_color);
	CHECK(in.folder_color == out.folder_color);
	CHECK(in.auto_rescan == out.auto_rescan);
	CHECK(in.animated_zoom == out.animated_zoom);
	CHECK(in.disable_delete == out.disable_delete);
	CHECK(in.rollover_box == out.rollover_box);
	CHECK(in.bias == out.bias);
	CHECK(in.save_pos == out.save_pos);
	CHECK(in.rect.left == out.rect.left && in.rect.top == out.rect.top);
	CHECK(in.rect.right == out.rect.right && in.rect.bottom == out.rect.bottom);
	CHECK(in.showcmd == out.showcmd);
	CHECK(in.show_name_tips == out.show_name_tips);
	CHECK(in.nametip_delay == out.nametip_delay);
	CHECK(in.show_info_tips == out.show_info_tips);
	CHECK(in.infotip_flags == out.infotip_flags);
	CHECK(in.infotip_delay == out.infotip_delay);
	CHECK(in.lang[0] == 'f' && in.lang[1] == 'r' && in.lang[2] == '\0');

	DeleteFileW(kTestIniPath);
	return 1;
}

static int missing_file_reads_as_empty()
{
	CCurrentSettings s;
	int valuesRead = SM_LoadSettingsIni(&s, kMissingPath);
	CHECK(valuesRead == 0);
	CHECK(s.density == 0);
	CHECK(s.animated_zoom == 1);
	CHECK(s.nametip_delay == 125);
	CHECK(s.infotip_flags == (TIP_DATE|TIP_SIZE|TIP_ICON));
	CHECK(!SM_ShouldEnterEmergencyMode(0, valuesRead));
	CHECK(!SM_ShouldEnterEmergencyMode(3, valuesRead));
	return 1;
}

static int corrupt_config_trips_emergency()
{
	CCurrentSettings s;
	int valuesRead, corrections;

	// Three independently invalid values in an existing file: the Emergency
	// Mode threshold.
	WritePrivateProfileStringW(SM_INI_SECTION, L"density", L"999999", kTestIniPath);
	WritePrivateProfileStringW(SM_INI_SECTION, L"file_color", L"99", kTestIniPath);
	WritePrivateProfileStringW(SM_INI_SECTION, L"folder_color", L"99", kTestIniPath);
	WritePrivateProfileStringW(SM_INI_SECTION, L"bias", L"7", kTestIniPath);

	valuesRead = SM_LoadSettingsIni(&s, kTestIniPath);
	CHECK(valuesRead == 4);
	corrections = SM_ValidateSettings(&s, 1920, 1080);
	CHECK(corrections >= 3);
	CHECK(SM_ShouldEnterEmergencyMode(corrections, valuesRead));

	DeleteFileW(kTestIniPath);
	return 1;
}

static int valid_config_stays_clean()
{
	CCurrentSettings s;
	int valuesRead, corrections;

	FillSampleSettings(&s);
	SM_SaveSettingsIni(&s, kTestIniPath);

	s.Reset();
	valuesRead = SM_LoadSettingsIni(&s, kTestIniPath);
	corrections = SM_ValidateSettings(&s, 1920, 1080);
	CHECK(valuesRead > 0);
	CHECK(corrections == 0);
	CHECK(!SM_ShouldEnterEmergencyMode(corrections, valuesRead));

	DeleteFileW(kTestIniPath);
	return 1;
}

static int validation_fixes_each_field()
{
	CCurrentSettings s;
	int corrections;

	s.Reset();
	s.bias = -25;
	s.showcmd = 42;
	s.rect.left = 500;
	s.rect.right = 100;
	s.nametip_delay = 200000;
	corrections = SM_ValidateSettings(&s, 1920, 1080);
	CHECK(s.bias == -20);
	CHECK(s.showcmd == SW_SHOWNORMAL);
	CHECK(s.rect.left < s.rect.right);
	CHECK(s.nametip_delay == 99999);
	CHECK(corrections == 4);
	// Corrections alone never trigger Emergency Mode; only stored values do.
	CHECK(SM_ShouldEnterEmergencyMode(corrections, 4));
	CHECK(!SM_ShouldEnterEmergencyMode(corrections, 0));
	return 1;
}

static int partial_config_is_not_emergency()
{
	CCurrentSettings s;
	int valuesRead, corrections;

	// Only one value present: a partial file is a fresh start, not damage.
	WritePrivateProfileStringW(SM_INI_SECTION, L"density", L"1", kTestIniPath);
	valuesRead = SM_LoadSettingsIni(&s, kTestIniPath);
	CHECK(valuesRead == 1);
	corrections = SM_ValidateSettings(&s, 1920, 1080);
	CHECK(!SM_ShouldEnterEmergencyMode(corrections, valuesRead));

	DeleteFileW(kTestIniPath);
	return 1;
}

int main()
{
	if (!InitPaths()) return 2;
	if (!ini_round_trip()) return 1;
	if (!missing_file_reads_as_empty()) return 1;
	if (!corrupt_config_trips_emergency()) return 1;
	if (!valid_config_stays_clean()) return 1;
	if (!validation_fixes_each_field()) return 1;
	if (!partial_config_is_not_emergency()) return 1;
	return 0;
}
