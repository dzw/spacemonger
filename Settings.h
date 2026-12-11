
#ifndef SETTINGS_H
#define SETTINGS_H

#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include "PathList.h"

// Plain settings storage for SpaceMonger, deliberately free of MFC so it can
// be compiled headless into a test target.  The struct itself, its validation
// pass, and the INI (roving-mode) store live here; the registry store, the
// config-path resolution, and the Emergency Mode UI live in SpaceMonger.cpp.
//
// Roving mode mirrors the original 2.1 behavior (see its install.txt): when a
// SpaceMonger.ini sits next to the executable (or --config names a file),
// settings are stored in that file instead of the registry, so the program can
// run from removable media without touching the host machine.
//
// Fields use int instead of BOOL: StdAfx.h does "#define bool char" for the
// MFC build, and this header must stay usable by a normal C++ test build too.

enum {
	TIP_PATH = 1,			// Display full path in tooltip
	TIP_NAME = 2,			// Display filename in tooltip
	TIP_ICON = 4,			// Display suitable icon in tooltip
	TIP_DATE = 8,			// Display file date in tooltip
	TIP_SIZE = 16,			// Display file size in tooltip
	TIP_ATTRIB = 32,		// Display file attributes in tooltip
};

enum {
	SM_CONFIG_REGISTRY = 0,	// Settings live in HKCU\Software\65\SpaceMonger\1.3
	SM_CONFIG_INI = 1,		// Settings live in a roving SpaceMonger.ini
};

#define SM_INI_SECTION			L"SpaceMonger"
#define SM_INI_FILENAME			L"SpaceMonger.ini"

struct CCurrentSettings {
	int density;			// Density of filenames
	int file_color;			// Displayed color of files
	int folder_color;		// Displayed color of folders
	int auto_rescan;		// Auto-rescan when a file is deleted
	int animated_zoom;		// Use animated zoom in/out
	int disable_delete;		// Disallow the deletion of files
	int rollover_box;		// Show rollover box
	int bias;				// Display bias, from -20 (vert) to +20 (horz)

	int save_pos;			// Save this window's position?
	RECT rect;				// Pluralized window rectangle
	int showcmd;			// Current show-command

	int show_name_tips;		// Show tooltips?
	int nametip_delay;		// Tip delay, in milliseconds

	int show_info_tips;		// Show tooltips?
	int infotip_flags;		// Tooltip flags
	int infotip_delay;		// Tip delay, in milliseconds

	int mapmode;			// Treemap size mode (SIZEMODE_*, 0-4)
	int showunscanned;		// Show the |unscanned space block

	int shell_menu;			// Add "Open in SpaceMongerAI" to Explorer context menus

	char lang[4];			// Language, by two-letter code

	// Sidebar Favorites and Recent lists ('|' delimited, newest first; see
	// PathList.h).  These persist like every other setting, but they are
	// deliberately NOT part of SM_ValidateSettings: a mangled path list is
	// cosmetic damage, not a reason to offer Emergency Mode.
	wchar_t favorites[SM_PATHLIST_BUFSIZE];
	wchar_t recent[SM_PATHLIST_BUFSIZE];

	void Reset(void);		// Reset to default values
};

inline void CCurrentSettings::Reset(void)
{
	density = 0;
	file_color = 0;
	folder_color = 0;
	auto_rescan = 0;
	animated_zoom = 1;
	disable_delete = 0;
	bias = 0;
	show_name_tips = 1;
	nametip_delay = 125;
	show_info_tips = 1;
	rollover_box = 0;
	infotip_flags = TIP_DATE|TIP_SIZE|TIP_ICON;
	infotip_delay = 250;
	mapmode = 0;
	showunscanned = 1;
	shell_menu = 0;
	rect.left = rect.right = rect.top = rect.bottom = CW_USEDEFAULT;
	showcmd = SW_SHOWNORMAL;
	save_pos = 0;
	lang[0] = 'u';
	lang[1] = 's';
	lang[2] = '\0';
	lang[3] = '\0';
	favorites[0] = '\0';
	recent[0] = '\0';
}

// Re-clamps every field into its legal range, in the same way the original
// Load() did, and returns the number of fields that had to be corrected.
// The application uses that count (together with SM_ShouldEnterEmergencyMode)
// to decide whether the stored configuration is damaged enough to warrant
// offering the original's Emergency Mode.
inline int SM_ValidateSettings(CCurrentSettings *s, int scrnwidth, int scrnheight)
{
	int corrections = 0;

	if (s->density < -3) { s->density = -3; corrections++; }
	if (s->density > 3) { s->density = 3; corrections++; }

	if (s->file_color < 0 || s->file_color > 12) { s->file_color = 0; corrections++; }
	if (s->folder_color < 0 || s->folder_color > 12) { s->folder_color = 0; corrections++; }

	s->auto_rescan = !!s->auto_rescan;
	s->animated_zoom = !!s->animated_zoom;
	s->disable_delete = !!s->disable_delete;
	s->save_pos = !!s->save_pos;
	s->rollover_box = !!s->rollover_box;

	s->show_name_tips = !!s->show_name_tips;
	if (s->nametip_delay < 0) { s->nametip_delay = 0; corrections++; }
	if (s->nametip_delay > 99999) { s->nametip_delay = 99999; corrections++; }

	s->show_info_tips = !!s->show_info_tips;
	s->infotip_flags &= TIP_PATH|TIP_NAME|TIP_ICON|TIP_DATE|TIP_SIZE|TIP_ATTRIB;
	if (s->infotip_delay < 0) { s->infotip_delay = 0; corrections++; }
	if (s->infotip_delay > 99999) { s->infotip_delay = 99999; corrections++; }

	if (s->mapmode < 0 || s->mapmode > 4) { s->mapmode = 0; corrections++; }
	s->showunscanned = !!s->showunscanned;
	s->shell_menu = !!s->shell_menu;

	if (s->bias < -20) { s->bias = -20; corrections++; }
	if (s->bias > 20) { s->bias = 20; corrections++; }

	// Ensure that the window's provided rectangle has at least a little of
	// its area visible to the end-user.  Any change to the rectangle counts
	// as one correction.
	RECT oldrect = s->rect;
	if (s->rect.top > s->rect.bottom) {
		int temp = s->rect.top;
		s->rect.top = s->rect.bottom;
		s->rect.bottom = temp;
	}
	if (s->rect.left > s->rect.right) {
		int temp = s->rect.left;
		s->rect.left = s->rect.right;
		s->rect.right = temp;
	}
	if (s->rect.right - s->rect.left > scrnwidth) s->rect.right = s->rect.left + scrnwidth;
	if (s->rect.bottom - s->rect.top > scrnheight) s->rect.bottom = s->rect.top + scrnheight;
	if (s->rect.top > scrnheight-8)
		s->rect.bottom -= (s->rect.top - (scrnheight-8)), s->rect.top = scrnheight-8;
	if (s->rect.left > scrnwidth-8)
		s->rect.right -= (s->rect.left - (scrnwidth-8)), s->rect.left = scrnwidth-8;
	if (s->rect.right < 8)
		s->rect.left += (8-s->rect.right), s->rect.right = 8;
	if (s->rect.bottom < 8)
		s->rect.top += (8-s->rect.bottom), s->rect.bottom = 8;
	if (s->rect.left != oldrect.left || s->rect.top != oldrect.top ||
		s->rect.right != oldrect.right || s->rect.bottom != oldrect.bottom)
		corrections++;

	// Ensure that the window's placement is comprehensible.
	if (s->showcmd != SW_SHOWMINIMIZED && s->showcmd != SW_SHOWMAXIMIZED
		&& s->showcmd != SW_SHOWNORMAL)
		s->showcmd = SW_SHOWNORMAL, corrections++;

	return corrections;
}

// Damaged configurations get the original's Emergency Mode offer: three or
// more independently corrected fields mean this was not one stray value but
// systematic corruption, and only when at least one stored value existed
// (a first launch with no configuration never counts).
inline int SM_ShouldEnterEmergencyMode(int corrections, int valuesRead)
{
	return valuesRead > 0 && corrections >= 3;
}

/////////////////////////////////////////////////////////////////////////////
// INI (roving-mode) store

// Reads one integer key.  When the key is absent, *value is left untouched,
// so the Reset() default that the loader seeded it with survives (the same
// semantics as the registry loader).  Returns 1 when a value was present.
// Accepts void* so both the struct's int fields and RECT's LONG fields work.
inline int SM_IniReadInt(const wchar_t *key, const wchar_t *file, int *valuesRead, void *value)
{
	wchar_t buf[64];
	buf[0] = 0;
	GetPrivateProfileStringW(SM_INI_SECTION, key, L"", buf, 64, file);
	if (buf[0] == 0) return 0;
	*((int *)value) = (int)wcstol(buf, NULL, 10);
	(*valuesRead)++;
	return 1;
}

inline void SM_IniWriteInt(const wchar_t *key, int value, const wchar_t *file)
{
	wchar_t buf[32];
	swprintf(buf, 32, L"%d", value);
	WritePrivateProfileStringW(SM_INI_SECTION, key, buf, file);
}

// Loads settings from a roving INI file.  Returns the number of values that
// were actually present and read (absent keys are skipped, so a fresh or
// empty file reads as zero and never trips Emergency Mode).
inline int SM_LoadSettingsIni(CCurrentSettings *s, const wchar_t *file)
{
	int valuesRead = 0;

	s->Reset();
	SM_IniReadInt(L"density", file, &valuesRead, &s->density);
	SM_IniReadInt(L"file_color", file, &valuesRead, &s->file_color);
	SM_IniReadInt(L"folder_color", file, &valuesRead, &s->folder_color);
	SM_IniReadInt(L"auto_rescan", file, &valuesRead, &s->auto_rescan);
	SM_IniReadInt(L"animated_zoom", file, &valuesRead, &s->animated_zoom);
	SM_IniReadInt(L"disable_delete", file, &valuesRead, &s->disable_delete);
	SM_IniReadInt(L"save_pos", file, &valuesRead, &s->save_pos);
	SM_IniReadInt(L"bias", file, &valuesRead, &s->bias);
	SM_IniReadInt(L"show_name_tips", file, &valuesRead, &s->show_name_tips);
	SM_IniReadInt(L"show_rollover_box", file, &valuesRead, &s->rollover_box);
	SM_IniReadInt(L"show_info_tips", file, &valuesRead, &s->show_info_tips);
	SM_IniReadInt(L"nametip_delay", file, &valuesRead, &s->nametip_delay);
	SM_IniReadInt(L"infotip_flags", file, &valuesRead, &s->infotip_flags);
	SM_IniReadInt(L"infotip_delay", file, &valuesRead, &s->infotip_delay);
	SM_IniReadInt(L"window_rect.left", file, &valuesRead, &s->rect.left);
	SM_IniReadInt(L"window_rect.top", file, &valuesRead, &s->rect.top);
	SM_IniReadInt(L"window_rect.right", file, &valuesRead, &s->rect.right);
	SM_IniReadInt(L"window_rect.bottom", file, &valuesRead, &s->rect.bottom);
	SM_IniReadInt(L"window_showcmd", file, &valuesRead, &s->showcmd);

	wchar_t buf[64];
	buf[0] = 0;
	GetPrivateProfileStringW(SM_INI_SECTION, L"lang", L"", buf, 64, file);
	if (buf[0] != 0) {
		s->lang[0] = (char)buf[0];
		s->lang[1] = (char)buf[1];
		s->lang[2] = '\0';
		s->lang[3] = '\0';
		valuesRead++;
	}

	SM_IniReadInt(L"mapmode", file, &valuesRead, &s->mapmode);
	SM_IniReadInt(L"showunscanned", file, &valuesRead, &s->showunscanned);
	SM_IniReadInt(L"shell_menu", file, &valuesRead, &s->shell_menu);

	GetPrivateProfileStringW(SM_INI_SECTION, L"favorites", L"", s->favorites,
		SM_PATHLIST_BUFSIZE, file);
	if (s->favorites[0] != 0) valuesRead++;
	GetPrivateProfileStringW(SM_INI_SECTION, L"recent", L"", s->recent,
		SM_PATHLIST_BUFSIZE, file);
	if (s->recent[0] != 0) valuesRead++;

	return valuesRead;
}

inline void SM_SaveSettingsIni(const CCurrentSettings *s, const wchar_t *file)
{
	SM_IniWriteInt(L"density", s->density, file);
	SM_IniWriteInt(L"file_color", s->file_color, file);
	SM_IniWriteInt(L"folder_color", s->folder_color, file);
	SM_IniWriteInt(L"auto_rescan", s->auto_rescan, file);
	SM_IniWriteInt(L"animated_zoom", s->animated_zoom, file);
	SM_IniWriteInt(L"disable_delete", s->disable_delete, file);
	SM_IniWriteInt(L"save_pos", s->save_pos, file);
	SM_IniWriteInt(L"bias", s->bias, file);
	SM_IniWriteInt(L"show_name_tips", s->show_name_tips, file);
	SM_IniWriteInt(L"show_rollover_box", s->rollover_box, file);
	SM_IniWriteInt(L"show_info_tips", s->show_info_tips, file);
	SM_IniWriteInt(L"nametip_delay", s->nametip_delay, file);
	SM_IniWriteInt(L"infotip_flags", s->infotip_flags, file);
	SM_IniWriteInt(L"infotip_delay", s->infotip_delay, file);
	SM_IniWriteInt(L"window_rect.left", s->rect.left, file);
	SM_IniWriteInt(L"window_rect.top", s->rect.top, file);
	SM_IniWriteInt(L"window_rect.right", s->rect.right, file);
	SM_IniWriteInt(L"window_rect.bottom", s->rect.bottom, file);
	SM_IniWriteInt(L"window_showcmd", s->showcmd, file);

	wchar_t wlang[4];
	wlang[0] = (wchar_t)(unsigned char)s->lang[0];
	wlang[1] = (wchar_t)(unsigned char)s->lang[1];
	wlang[2] = (wchar_t)(unsigned char)s->lang[2];
	wlang[3] = 0;
	WritePrivateProfileStringW(SM_INI_SECTION, L"lang", wlang, file);

	SM_IniWriteInt(L"mapmode", s->mapmode, file);
	SM_IniWriteInt(L"showunscanned", s->showunscanned, file);
	SM_IniWriteInt(L"shell_menu", s->shell_menu, file);
	WritePrivateProfileStringW(SM_INI_SECTION, L"favorites", s->favorites, file);
	WritePrivateProfileStringW(SM_INI_SECTION, L"recent", s->recent, file);
}

#endif
