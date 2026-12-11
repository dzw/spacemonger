
#include "StdAfx.h"
#include "SpaceMonger.h"
#include "Lang.h"
#include "MainFrm.h"
#include "FolderTree.h"
#include "FolderView.h"
#include "FolderSnapshot.h"
#include "DriveDialog.h"
#include "SetupDlg.h"
#include "TipWnd.h"
#include "AboutDialog.h"
#include "CommandPolicy.h"
#include "PathUtil.h"
#include "CmdLine.h"
#include "CrashLog.h"
#include <afxdlgs.h>
#include <shobjidl.h>

/////////////////////////////////////////////////////////////////////////////
// The primary CSpaceMonger object

CSpaceMonger theApp;

void SM_ResolveConfigPath(const wchar_t *cmdlineConfig, CString *outPath, int *outSource);
void SM_ApplyLanguage(CCurrentSettings *s);

/////////////////////////////////////////////////////////////////////////////
// Explorer context menu ("Open in SpaceMongerAI")
//
// The entry is registered per-user (HKCU\Software\Classes), so no elevation
// is needed; the settings dialog decides whether it exists.

#define SM_SHELL_VERB	L"SpaceMongerAI"

static void SM_ShellVerbKeyPath(const wchar_t *classKey, wchar_t *out, int cap)
{
	swprintf(out, cap, L"Software\\Classes\\%s\\shell\\%s", classKey, SM_SHELL_VERB);
}

static void SM_CreateShellVerb(const wchar_t *classKey, const wchar_t *label,
	const wchar_t *exePath)
{
	wchar_t keyPath[128];
	SM_ShellVerbKeyPath(classKey, keyPath, 128);

	HKEY key;
	if (RegCreateKeyExW(HKEY_CURRENT_USER, keyPath, 0, NULL, 0, KEY_WRITE, NULL,
		&key, NULL) != ERROR_SUCCESS)
		return;

	RegSetValueExW(key, NULL, 0, REG_SZ, (const BYTE *)label,
		(DWORD)((wcslen(label) + 1) * sizeof(wchar_t)));

	wchar_t icon[MAX_PATH + 8];
	swprintf(icon, MAX_PATH + 8, L"\"%s\",0", exePath);
	RegSetValueExW(key, L"Icon", 0, REG_SZ, (const BYTE *)icon,
		(DWORD)((wcslen(icon) + 1) * sizeof(wchar_t)));

	HKEY command;
	if (RegCreateKeyExW(key, L"command", 0, NULL, 0, KEY_WRITE, NULL,
		&command, NULL) == ERROR_SUCCESS) {
		wchar_t cmdline[2 * MAX_PATH + 16];
		swprintf(cmdline, 2 * MAX_PATH + 16, L"\"%s\" \"%%1\"", exePath);
		RegSetValueExW(command, NULL, 0, REG_SZ, (const BYTE *)cmdline,
			(DWORD)((wcslen(cmdline) + 1) * sizeof(wchar_t)));
		RegCloseKey(command);
	}

	RegCloseKey(key);
}

static void SM_DeleteShellVerb(const wchar_t *classKey)
{
	wchar_t keyPath[128];
	SM_ShellVerbKeyPath(classKey, keyPath, 128);
	RegDeleteTreeW(HKEY_CURRENT_USER, keyPath);
}

void SM_ApplyShellMenu(int enabled, const wchar_t *label)
{
	wchar_t exePath[MAX_PATH + 2];
	exePath[0] = 0;
	GetModuleFileNameW(NULL, exePath, MAX_PATH + 1);

	if (enabled && exePath[0] != 0) {
		SM_CreateShellVerb(L"Directory", label, exePath);
		SM_CreateShellVerb(L"Drive", label, exePath);
	}
	else {
		SM_DeleteShellVerb(L"Directory");
		SM_DeleteShellVerb(L"Drive");
	}
}

/////////////////////////////////////////////////////////////////////////////
// CApp

BEGIN_MESSAGE_MAP(CSpaceMonger, CWinApp)
	//{{AFX_MSG_MAP(CSpaceMonger)
	ON_COMMAND(ID_APP_ABOUT, OnAbout)
	ON_COMMAND(ID_APP_EXIT, OnAppExit)
	ON_COMMAND(ID_FILE_OPEN, OnFileOpen)
	ON_COMMAND(ID_FILE_REFRESH, OnFileRefresh)
	ON_COMMAND(ID_FILE_RUN, OnFileRun)
	ON_COMMAND(ID_FILE_DELETE, OnFileDelete)
	ON_COMMAND(ID_FILE_HARDDELETE, OnFileHardDelete)
	ON_COMMAND(ID_EDIT_DESELECT, OnEditDeselect)
	ON_COMMAND(ID_FILE_PROPERTIES, OnFileProperties)
	ON_COMMAND(ID_FILE_MAPDRIVE, OnMapDrive)
	ON_COMMAND(ID_FILE_DISCONNECTDRIVE, OnDisconnectDrive)
	ON_COMMAND(ID_VIEW_ZOOMCONTAINER, OnViewZoomContainer)
	ON_COMMAND(ID_VIEW_ZOOM_BACK, OnViewZoomBack)
	ON_COMMAND(ID_VIEW_ZOOM_FORWARD, OnViewZoomForward)
	ON_COMMAND(ID_FILE_OPENCONTAINER, OnFileOpenContainer)
	ON_COMMAND(ID_FILE_OPENNOTEPAD, OnFileOpenNotepad)
	ON_COMMAND(ID_FILE_HIDE, OnFileHide)
	ON_COMMAND(ID_FILE_COPYMOVE, OnFileCopyMove)
	ON_COMMAND(ID_FILE_SCANFOLDER, OnFileScanFolder)
	ON_COMMAND(ID_FILE_COPYNAMES, OnFileCopyNames)
	ON_COMMAND(ID_VIEW_UNSCANNED, OnViewUnscanned)
	ON_COMMAND(ID_FILE_SAVESNAPSHOT, OnFileSaveSnapshot)
	ON_COMMAND(ID_FILE_OPENSNAPSHOT, OnFileOpenSnapshot)
	ON_COMMAND(ID_SIDEBAR_FAV_ADD, OnSidebarFavAdd)
	ON_COMMAND(ID_SIDEBAR_FAV_REMOVE, OnSidebarFavRemove)
	ON_COMMAND(ID_SIDEBAR_RECENT_REMOVE, OnSidebarRecentRemove)
	ON_COMMAND(ID_VIEW_ZOOM_FULL, OnZoomFull)
	ON_COMMAND(ID_VIEW_ZOOM_IN, OnZoomIn)
	ON_COMMAND(ID_VIEW_ZOOM_OUT, OnZoomOut)


	ON_COMMAND(ID_VIEW_FREE, OnShowFree)
	ON_COMMAND(ID_SETTINGS, OnSettings)
	//}}AFX_MSG_MAP
	ON_UPDATE_COMMAND_UI_RANGE(100, 41000, OnIgnoreUpdate)
END_MESSAGE_MAP()

CSpaceMonger::CSpaceMonger()
{
	m_document = NULL;
	m_configSource = SM_CONFIG_REGISTRY;
	m_emergency = 0;
	m_hAccelTable = NULL;
}

CSpaceMonger::~CSpaceMonger()
{
}

BOOL CSpaceMonger::InitInstance()
{
	INITCOMMONCONTROLSEX icex;
	icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
	icex.dwICC = ICC_WIN95_CLASSES | ICC_PROGRESS_CLASS | ICC_LISTVIEW_CLASSES;
	InitCommonControlsEx(&icex);

	// Install the unhandled-exception logger before anything else can go
	// wrong; it writes crash.log beside the executable, like the original's
	// anticrash.dll did.
	SM_InstallCrashLog();

	// Keyboard accelerators (Shift-Z, Shift-F5, /, [, ], Ctrl-O, H, C, Del,
	// Alt-Enter), routed through PreTranslateMessage.
	m_hAccelTable = LoadAccelerators(m_hInstance, MAKEINTRESOURCE(IDR_ACCELERATORS));

	InitTipWnd(AfxGetInstanceHandle());

	// Parse the command line.  The original 2.1 accepted
	// "spacemonger [options] [path]" with a config-file option, window
	// show-state options, and an immediate-scan path; this remake supports
	// the same core set.
	SM_CommandLine cmdline;
	wchar_t cmdlineScanPath[MAX_PATH + 4] = L"";
	wchar_t cmdlineConfigPath[MAX_PATH + 4] = L"";
	wchar_t cmdlineBadOption[512] = L"";
	{
		int argc = 0;
		wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
		if (argv != NULL) {
			SM_ParseCommandLine(argc, (const wchar_t **)argv, &cmdline);
			// The parser stored pointers into argv; copy the strings out
			// before freeing the array, or they dangle.
			if (cmdline.scan_path != NULL) {
				lstrcpynW(cmdlineScanPath, cmdline.scan_path, MAX_PATH + 1);
				SM_NormalizeScanPath(cmdlineScanPath);
			}
			if (cmdline.config_path != NULL)
				lstrcpynW(cmdlineConfigPath, cmdline.config_path, MAX_PATH + 1);
			if (cmdline.bad_option != NULL)
				lstrcpynW(cmdlineBadOption, cmdline.bad_option, 512);
			LocalFree((HLOCAL)argv);
		} else {
			cmdline.show_help = 0;
			cmdline.showcmd_override = -1;
			cmdline.config_path = NULL;
			cmdline.scan_path = NULL;
			cmdline.bad_option = NULL;
		}
	}

	// Resolve where the configuration lives: an explicit --config file, a
	// roving SpaceMonger.ini next to the executable, or (by default) the
	// registry, matching the original's installed vs. roving modes.
	SM_ResolveConfigPath(cmdlineConfigPath, &m_configPath, &m_configSource);

	// Load the settings.  If the stored configuration is damaged, offer the
	// original's Emergency Mode: keep going with default settings (without
	// saving anything), or exit.
	int corrections = 0;
	int valuesRead = LoadSettings(&corrections);
	if (SM_ShouldEnterEmergencyMode(corrections, valuesRead)) {
		if (::MessageBox(NULL, CurLang->emergency_message, CurLang->emergency_title,
			MB_YESNO | MB_ICONWARNING) != IDYES)
			return FALSE;
		m_settings.Reset();
		SM_ApplyLanguage(&m_settings);
		m_emergency = 1;
	}

	if (cmdline.show_help) {
		::MessageBox(NULL, CurLang->usage_text, CurLang->usage_title,
			MB_OK | MB_ICONINFORMATION);
		return FALSE;
	}
	if (cmdline.bad_option != NULL) {
		CString message;
		message.Format(CurLang->cmdline_error_format, cmdlineBadOption);
		::MessageBox(NULL, message, L"SpaceMonger", MB_OK | MB_ICONEXCLAMATION);
		return FALSE;
	}

	// Save the settings back, which sounds odd, but it will end up creating
	// the necessary entries if they don't exist.  Emergency Mode never
	// writes configuration.
	SaveSettings();

	// Keep the Explorer integration in sync with the stored preference (this
	// also refreshes the command path when the executable has moved).
	if (!m_emergency)
		SM_ApplyShellMenu(m_settings.shell_menu, CurLang->open_in_spacemonger_ai);

	int showcmd = m_settings.showcmd;
	RECT rect = m_settings.rect;
	if (!m_settings.save_pos) {
		showcmd = SW_SHOWNORMAL;
		rect.top = rect.left = CW_USEDEFAULT;
		rect.right = rect.bottom = 0;	// This is actually CW_USEDEFAULT because of a bug
										// in CFrameWnd::Create()
	}
	if (cmdline.showcmd_override >= 0)
		showcmd = cmdline.showcmd_override;

	// Create the main window
	m_mainframe = new CMainFrame;
	m_mainframe->CFrameWnd::Create(NULL, L"SpaceMonger", WS_OVERLAPPEDWINDOW, rect);
	m_pMainWnd = m_mainframe;

	// Create the one and only document
	m_document = new CFolderTree;
	m_document->Create();

	// Create the main document view
	m_view = new CFolderView;
	m_view->Create(m_mainframe, 1);
	m_view->SetDocument(m_document);
	m_view->SetFocus();

	m_mainframe->SetWindowText(L"SpaceMonger");
	m_mainframe->ShowWindow(showcmd);
	m_mainframe->UpdateWindow();
	m_mainframe->RecalcLayout();

	// The document now exists, so the sidebar can populate its panels (the
	// drive list was already filled during OnCreate).
	((CMainFrame *)m_mainframe)->m_sidebar.RefreshAll();

	// A path on the command line means: scan it immediately, before the
	// message loop starts (the scan pumps its own messages, so the window
	// stays alive and responsive underneath).
	if (cmdlineScanPath[0] != 0) {
		DWORD attrs = GetFileAttributesW(cmdlineScanPath);
		if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
			CFolderTree *ft = (CFolderTree *)m_document;
			ft->m_path = cmdlineScanPath;
			OnFileRefresh();
		} else {
			// A path that doesn't exist is not worth an error box at
			// startup: fall back to the drive picker, like Open Drive.
			CDriveDialog drvdialog;
			int drive = (int)drvdialog.DoModal();
			if (drive != -1) {
				CFolderTree *ft = (CFolderTree *)m_document;
				ft->m_path.Format(L"%c:\\", (wchar_t)(drive + 'A'));
				OnFileRefresh();
			}
		}
	}

	return(TRUE);
}

int CSpaceMonger::ExitInstance()
{
	SaveSettings();

	// m_pMainWnd is auto-deleted by the framework
	delete m_view;
	delete m_document;

	return(0);
}

BOOL CSpaceMonger::PreTranslateMessage(MSG *pMsg)
{
	// No menu bar exists, so the accelerator table is translated manually.
	// Skip it while an edit box or combo box has focus (e.g. the tip-delay
	// fields in the settings dialog), so typed characters are not stolen
	// by single-key accelerators.
	HWND focus = ::GetFocus();
	if (focus != NULL) {
		wchar_t classname[32];
		if (::GetClassNameW(focus, classname, 32) > 0
			&& (lstrcmpiW(classname, L"Edit") == 0
				|| lstrcmpiW(classname, L"ComboBox") == 0))
			return CWinApp::PreTranslateMessage(pMsg);
	}
	if (m_hAccelTable != NULL && m_pMainWnd != NULL
		&& pMsg->message >= WM_KEYFIRST && pMsg->message <= WM_KEYLAST
		&& ::TranslateAccelerator(m_pMainWnd->m_hWnd, m_hAccelTable, pMsg))
		return TRUE;

	// Plain H/F/G route straight to the frame's command handlers when the
	// accelerator table cannot translate them: ASCII entries require
	// converting the virtual key to a character, which fails while an IME
	// composition is active.  Routing goes through WM_COMMAND, the exact
	// path the right-click menu uses (verified working).  Any in-process
	// focus window qualifies -- the hover TipWnd (WS_POPUP) can hold focus
	// without being a main-frame child -- but modal dialogs (class #32770)
	// are excluded so their own keys keep working.
	if (pMsg->message == WM_KEYDOWN
		&& (pMsg->wParam == 'H' || pMsg->wParam == 'F' || pMsg->wParam == 'G')
		&& (GetKeyState(VK_CONTROL) >= 0) && (GetKeyState(VK_MENU) >= 0)
		&& m_pMainWnd != NULL) {
		HWND fg = ::GetForegroundWindow();
		DWORD pid = 0;
		if (fg != NULL) ::GetWindowThreadProcessId(fg, &pid);
		HWND active = ::GetActiveWindow();
		wchar_t cls[32];
		BOOL dialog = (active != NULL
			&& ::GetClassNameW(active, cls, 32) > 0
			&& lstrcmpW(cls, L"#32770") == 0);
		UINT cmd = 0;
		if (pMsg->wParam == 'H') cmd = ID_FILE_HIDE;
		else if (pMsg->wParam == 'F') cmd = ID_VIEW_FREE;
		else cmd = ID_VIEW_UNSCANNED;
		if (fg != NULL && pid == GetCurrentProcessId() && !dialog) {
			m_pMainWnd->SendMessage(WM_COMMAND, MAKEWPARAM(cmd, 1), 0);
			return TRUE;
		}
	}
	return CWinApp::PreTranslateMessage(pMsg);
}

/////////////////////////////////////////////////////////////////////////////
//  Configuration source resolution (registry vs. roving INI file)

void SM_ResolveConfigPath(const wchar_t *cmdlineConfig, CString *outPath, int *outSource)
{
	*outSource = SM_CONFIG_REGISTRY;
	outPath->Empty();

	if (cmdlineConfig != NULL && cmdlineConfig[0] != 0) {
		// Profile APIs (GetPrivateProfileStringW) only honor full paths, so
		// a relative --config argument is resolved against the current
		// directory here.
		wchar_t fullPath[MAX_PATH + 2];
		if (GetFullPathNameW(cmdlineConfig, MAX_PATH + 1, fullPath, NULL) > 0
			&& fullPath[0] != 0)
			*outPath = fullPath;
		else
			*outPath = cmdlineConfig;
		*outSource = SM_CONFIG_INI;
		return;
	}

	// Roving mode: a SpaceMonger.ini sitting next to the executable (like
	// the original's removable-media mode) takes precedence over the
	// registry.
	wchar_t exePath[MAX_PATH + 2];
	if (GetModuleFileNameW(NULL, exePath, MAX_PATH + 1) > 0) {
		wchar_t *slash = exePath + lstrlenW(exePath);
		while (slash > exePath && slash[-1] != L'\\' && slash[-1] != L'/') slash--;
		*slash = 0;
		wchar_t iniPath[MAX_PATH + 32];
		lstrcpynW(iniPath, exePath, MAX_PATH);
		lstrcatW(iniPath, L"\\");
		lstrcatW(iniPath, SM_INI_FILENAME);
		if (GetFileAttributesW(iniPath) != INVALID_FILE_ATTRIBUTES) {
			*outPath = iniPath;
			*outSource = SM_CONFIG_INI;
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
//  Application Settings
//
//  The validation pass and the INI store live in Settings.h (they are pure
//  and covered by tests); the registry store and the language selection,
//  which need MFC/lang tables, live here.

void SM_ApplyLanguage(CCurrentSettings *s)
{
	// Find the language in the list of languages.  If it's not found,
	// try US English.
	s->lang[0] = tolower(s->lang[0]);
	s->lang[1] = tolower(s->lang[1]);
	s->lang[2] = '\0';
	s->lang[3] = '\0';
	int i;
	CurLang = NULL;
	for (i = 0; Langs[i].name != NULL; i++) {
		if (s->lang[0] == Langs[i].abbrev[0] && s->lang[1] == Langs[i].abbrev[1]) {
			CurLang = Langs[i].text;
			break;
		}
	}
	if (CurLang == NULL) {
		CurLang = Langs[0].text;
		s->lang[0] = Langs[0].abbrev[0];
		s->lang[1] = Langs[0].abbrev[1];
		s->lang[2] = '\0';
		s->lang[3] = '\0';
	}
}

static int SM_RegReadInt(HKEY key, const wchar_t *name, void *value)
{
	DWORD size = sizeof(int), type = 0;
	if (RegQueryValueEx(key, name, NULL, &type, (unsigned char *)value, &size) != ERROR_SUCCESS)
		return 0;
	if (type != REG_DWORD || size != sizeof(int)) return 0;
	return 1;
}

static int SM_RegReadString(HKEY key, const wchar_t *name, wchar_t *out, int outcap)
{
	DWORD size = (DWORD)outcap * sizeof(wchar_t), type = 0;
	int chars;

	if (RegQueryValueExW(key, name, NULL, &type, (unsigned char *)out, &size) != ERROR_SUCCESS
		|| type != REG_SZ) {
		out[0] = 0;
		return 0;
	}
	chars = (int)(size / sizeof(wchar_t));
	if (chars >= outcap) chars = outcap - 1;
	out[chars] = 0;
	return 1;
}

static int SM_LoadSettingsRegistry(CCurrentSettings *s)
{
	HKEY key;
	int valuesRead = 0;

	s->Reset();
	if (RegOpenKey(HKEY_CURRENT_USER, L"Software\\65\\SpaceMonger\\1.3", &key) != ERROR_SUCCESS)
		return 0;

	valuesRead += SM_RegReadInt(key, L"density",				&s->density);
	valuesRead += SM_RegReadInt(key, L"file_color",				&s->file_color);
	valuesRead += SM_RegReadInt(key, L"folder_color",			&s->folder_color);
	valuesRead += SM_RegReadInt(key, L"auto_rescan",			&s->auto_rescan);
	valuesRead += SM_RegReadInt(key, L"animated_zoom",			&s->animated_zoom);
	valuesRead += SM_RegReadInt(key, L"disable_delete",			&s->disable_delete);
	valuesRead += SM_RegReadInt(key, L"save_pos",				&s->save_pos);
	valuesRead += SM_RegReadInt(key, L"bias",					&s->bias);
	valuesRead += SM_RegReadInt(key, L"show_name_tips",			&s->show_name_tips);
	valuesRead += SM_RegReadInt(key, L"show_rollover_box",		&s->rollover_box);
	valuesRead += SM_RegReadInt(key, L"show_info_tips",			&s->show_info_tips);
	valuesRead += SM_RegReadInt(key, L"nametip_delay",			&s->nametip_delay);
	valuesRead += SM_RegReadInt(key, L"infotip_flags",			&s->infotip_flags);
	valuesRead += SM_RegReadInt(key, L"infotip_delay",			&s->infotip_delay);
	valuesRead += SM_RegReadInt(key, L"mapmode",				&s->mapmode);
	valuesRead += SM_RegReadInt(key, L"showunscanned",			&s->showunscanned);
	valuesRead += SM_RegReadInt(key, L"shell_menu",			&s->shell_menu);
	valuesRead += SM_RegReadInt(key, L"window_rect.left",		&s->rect.left);
	valuesRead += SM_RegReadInt(key, L"window_rect.top",		&s->rect.top);
	valuesRead += SM_RegReadInt(key, L"window_rect.right",		&s->rect.right);
	valuesRead += SM_RegReadInt(key, L"window_rect.bottom",		&s->rect.bottom);
	valuesRead += SM_RegReadInt(key, L"window_showcmd",			&s->showcmd);

	// The two-letter language stays an ANSI REG_SZ value, as stored by
	// previous versions.
	{
		DWORD size = sizeof(s->lang), type = 0;
		if (RegQueryValueExA(key, "lang", NULL, &type, (unsigned char *)s->lang, &size) == ERROR_SUCCESS
			&& type == REG_SZ)
			valuesRead++;
		s->lang[2] = '\0';
		s->lang[3] = '\0';
	}

	// Sidebar favorites and recent lists ('|' delimited path lists).  These
	// are optional values and never trip the Emergency Mode counter.
	valuesRead += SM_RegReadString(key, L"favorites", s->favorites, SM_PATHLIST_BUFSIZE);
	valuesRead += SM_RegReadString(key, L"recent", s->recent, SM_PATHLIST_BUFSIZE);

	RegCloseKey(key);
	return valuesRead;
}

static void SM_SaveSettingsRegistry(const CCurrentSettings *s)
{
	HKEY key;
	if (RegCreateKey(HKEY_CURRENT_USER, L"Software\\65\\SpaceMonger\\1.3", &key) != ERROR_SUCCESS)
		return;
	int value;
	DWORD size;
	value = s->density;
	size = sizeof(value);
	RegSetValueEx(key, L"density",			NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->file_color;
	RegSetValueEx(key, L"file_color",		NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->folder_color;
	RegSetValueEx(key, L"folder_color",		NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->auto_rescan;
	RegSetValueEx(key, L"auto_rescan",		NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->animated_zoom;
	RegSetValueEx(key, L"animated_zoom",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->disable_delete;
	RegSetValueEx(key, L"disable_delete",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->save_pos;
	RegSetValueEx(key, L"save_pos",			NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->bias;
	RegSetValueEx(key, L"bias",				NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->show_name_tips;
	RegSetValueEx(key, L"show_name_tips",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->rollover_box;
	RegSetValueEx(key, L"show_rollover_box",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->show_info_tips;
	RegSetValueEx(key, L"show_info_tips",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->nametip_delay;
	RegSetValueEx(key, L"nametip_delay",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->infotip_flags;
	RegSetValueEx(key, L"infotip_flags",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->infotip_delay;
	RegSetValueEx(key, L"infotip_delay",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->mapmode;
	RegSetValueEx(key, L"mapmode",			NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->showunscanned;
	RegSetValueEx(key, L"showunscanned",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->shell_menu;
	RegSetValueEx(key, L"shell_menu",		NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->rect.left;
	RegSetValueEx(key, L"window_rect.left",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->rect.top;
	RegSetValueEx(key, L"window_rect.top",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->rect.right;
	RegSetValueEx(key, L"window_rect.right",	NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->rect.bottom;
	RegSetValueEx(key, L"window_rect.bottom",NULL, REG_DWORD, (unsigned char *)&value, size);
	value = s->showcmd;
	RegSetValueEx(key, L"window_showcmd",	NULL, REG_DWORD, (unsigned char *)&value, size);
	RegSetValueExA(key, "lang",				NULL, REG_SZ, (unsigned char *)s->lang, 3);
	RegSetValueExW(key, L"favorites",		NULL, REG_SZ,
		(const unsigned char *)s->favorites,
		(DWORD)((wcslen(s->favorites) + 1) * sizeof(wchar_t)));
	RegSetValueExW(key, L"recent",			NULL, REG_SZ,
		(const unsigned char *)s->recent,
		(DWORD)((wcslen(s->recent) + 1) * sizeof(wchar_t)));
	RegCloseKey(key);
}

int CSpaceMonger::LoadSettings(int *corrections)
{
	int valuesRead;

	if (corrections != NULL) *corrections = 0;

	if (m_configSource == SM_CONFIG_INI)
		valuesRead = SM_LoadSettingsIni(&m_settings, m_configPath);
	else
		valuesRead = SM_LoadSettingsRegistry(&m_settings);

	int fixes = SM_ValidateSettings(&m_settings,
		GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
	if (corrections != NULL) *corrections = fixes;

	SM_ApplyLanguage(&m_settings);
	return valuesRead;
}

void CSpaceMonger::SaveSettings(void)
{
	// Emergency Mode never writes configuration, so the damaged state the
	// user wanted to escape can't be overwritten.
	if (m_emergency) return;

	if (m_configSource == SM_CONFIG_INI)
		SM_SaveSettingsIni(&m_settings, m_configPath);
	else
		SM_SaveSettingsRegistry(&m_settings);
}

/////////////////////////////////////////////////////////////////////////////
//  Commands

void CSpaceMonger::OnAppExit(void)
{
	CWinApp::OnAppExit();
}

void CSpaceMonger::OnFileOpen(void)
{
	CDriveDialog drvdialog;
	int drive = (int)drvdialog.DoModal();
	if (drive == -1) return;

	CFolderTree *ft = (CFolderTree *)m_document;
	ft->m_path.Format(L"%c:\\", (wchar_t)(drive + 'A'));
	OnFileRefresh();
}

void CSpaceMonger::OnMapDrive(void)
{
	// The original 2.1 imported WNetConnectionDialog/WNetDisconnectDialog
	// from MPR for exactly these two dialogs.
	if (m_mainframe != NULL)
		WNetConnectionDialog(m_mainframe->m_hWnd, RESOURCETYPE_DISK);
}

void CSpaceMonger::OnDisconnectDrive(void)
{
	if (m_mainframe != NULL)
		WNetDisconnectDialog(m_mainframe->m_hWnd, RESOURCETYPE_DISK);
}

/////////////////////////////////////////////////////////////////////////////
//  Treemap right-click commands (original 2.1 menu layout)

static BOOL ScanActive(void)
{
	CFolderTree *ft = (CFolderTree *)theApp.m_document;
	return ft != NULL && ft->m_scanning;
}

// Copies `text` to the clipboard as CF_UNICODETEXT (pattern from
// ScanDetailsDialog::OnCopyPaths).
static void CopyTextToClipboard(HWND owner, const std::wstring &text)
{
	HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, (text.length() + 1) * sizeof(wchar_t));
	if (memory == NULL) return;

	wchar_t *buffer = (wchar_t *)GlobalLock(memory);
	if (buffer == NULL) { GlobalFree(memory); return; }
	for (size_t i = 0; i <= text.length(); i++) buffer[i] = text[i];
	GlobalUnlock(memory);

	if (!::OpenClipboard(owner)) { GlobalFree(memory); return; }
	EmptyClipboard();
	if (SetClipboardData(CF_UNICODETEXT, memory) == NULL) GlobalFree(memory);
	CloseClipboard();
}

// Picks a destination folder with the shell's folder picker.
static BOOL PickDestinationFolder(HWND owner, std::wstring &outPath)
{
	HRESULT initResult = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	char uninitialize = initResult == S_OK || initResult == S_FALSE;
	BOOL picked = FALSE;
	IFileOpenDialog *picker = NULL;

	if (FAILED(initResult) && initResult != RPC_E_CHANGED_MODE)
		return FALSE;

	if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
			IID_PPV_ARGS(&picker)))
		&& picker != NULL) {
		picker->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
		if (SUCCEEDED(picker->Show(owner))) {
			IShellItem *result = NULL;
			if (SUCCEEDED(picker->GetResult(&result)) && result != NULL) {
				LPWSTR name = NULL;
				if (SUCCEEDED(result->GetDisplayName(SIGDN_FILESYSPATH, &name))
					&& name != NULL) {
					outPath = name;
					picked = TRUE;
					CoTaskMemFree(name);
				}
				result->Release();
			}
		}
		picker->Release();
	}

	if (uninitialize) CoUninitialize();
	return picked;
}

// Shell copy/move with Explorer's progress UI (mirrors DeleteShellItem).
static HRESULT ShellCopyOrMoveItem(const std::wstring &path,
	const std::wstring &destFolder, BOOL move, HWND owner)
{
	HRESULT initResult = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	char uninitialize = initResult == S_OK || initResult == S_FALSE;
	IShellItem *item = NULL, *dstItem = NULL;
	IFileOperation *operation = NULL;
	HRESULT result;

	if (FAILED(initResult) && initResult != RPC_E_CHANGED_MODE)
		return initResult;

	result = SHCreateItemFromParsingName(path.c_str(), NULL, IID_PPV_ARGS(&item));
	if (FAILED(result)) {
		std::wstring preparedPath = PathUtil::PrepareLongPath(path);
		if (preparedPath != path)
			result = SHCreateItemFromParsingName(preparedPath.c_str(), NULL, IID_PPV_ARGS(&item));
	}
	if (SUCCEEDED(result))
		result = SHCreateItemFromParsingName(destFolder.c_str(), NULL, IID_PPV_ARGS(&dstItem));
	if (SUCCEEDED(result))
		result = CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_INPROC_SERVER,
			IID_PPV_ARGS(&operation));
	if (SUCCEEDED(result))
		result = operation->SetOwnerWindow(owner);
	if (SUCCEEDED(result)) {
		if (move) result = operation->MoveItem(item, dstItem, NULL, NULL);
		else result = operation->CopyItem(item, dstItem, NULL, NULL);
	}
	if (SUCCEEDED(result))
		result = operation->PerformOperations();
	if (SUCCEEDED(result)) {
		BOOL aborted = FALSE;
		result = operation->GetAnyOperationsAborted(&aborted);
		if (SUCCEEDED(result) && aborted)
			result = E_ABORT;
	}

	if (operation != NULL) operation->Release();
	if (item != NULL) item->Release();
	if (dstItem != NULL) dstItem->Release();
	if (uninitialize) CoUninitialize();
	return result;
}

void CSpaceMonger::OnViewZoomContainer(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL || ScanActive()) return;

	if (fv->selected != NULL && fv->selected->source != NULL)
		fv->ZoomToFolder(fv->selected->source);
	else
		fv->ZoomOut();
}

void CSpaceMonger::OnViewZoomBack(void)
{
	if (ScanActive()) return;
	((CFolderView *)m_view)->ZoomBack();
}

void CSpaceMonger::OnViewZoomForward(void)
{
	if (ScanActive()) return;
	((CFolderView *)m_view)->ZoomForward();
}

void CSpaceMonger::OnFileOpenContainer(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL || ScanActive() || fv->selected == NULL) return;

	std::wstring path = fv->BuildContainerPathW(fv->selected);
	if ((INT_PTR)ShellExecuteW(NULL, L"open", path.c_str(), NULL, NULL, SW_SHOWNORMAL) <= 32)
		AfxMessageBox(L"Windows failed to open the folder.");
}

void CSpaceMonger::OnFileOpenNotepad(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL || ScanActive() || fv->selected == NULL) return;
	if ((fv->selected->flags & 1) != 0) return;	// files only

	std::wstring title = fv->BuildItemPathW(fv->selected);
	std::wstring params = L"\"" + title + L"\"";
	if ((INT_PTR)ShellExecuteW(NULL, L"open", L"notepad.exe", params.c_str(),
			NULL, SW_SHOWNORMAL) <= 32)
		AfxMessageBox(L"Windows failed to start Notepad.");
}

void CSpaceMonger::OnFileHide(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL || fv->selected == NULL) return;
	fv->HideSelection();
}

void CSpaceMonger::OnViewUnscanned(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL) return;
	fv->SetShowUnscanned(!fv->IsUnscannedShown());
}

void CSpaceMonger::OnFileScanFolder(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	CFolderTree *ft = (CFolderTree *)m_document;
	if (fv == NULL || ft == NULL || ScanActive() || fv->selected == NULL) return;
	if ((fv->selected->flags & 1) == 0) return;	// folders only

	ft->m_path = fv->BuildItemPathW(fv->selected).c_str();
	OnFileRefresh();
}

void CSpaceMonger::OnFileCopyNames(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL || fv->selected == NULL) return;

	// Works on live scan nodes too: BuildItemPathW falls back to the node's
	// name when no real tree object backs it.
	std::wstring name = fv->BuildItemPathW(fv->selected);
	if (name.empty() && fv->selected->name != NULL) name = fv->selected->name;
	CopyTextToClipboard(m_mainframe != NULL ? m_mainframe->m_hWnd : NULL, name);
}

void CSpaceMonger::OnFileCopyMove(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	CFolderTree *ft = (CFolderTree *)m_document;
	if (fv == NULL || ft == NULL || ScanActive() || fv->selected == NULL) return;
	if (!SM_CanDeleteSelection(m_settings.disable_delete, 1)) return;

	std::wstring source = fv->BuildItemPathW(fv->selected);
	std::wstring destFolder;
	if (!PickDestinationFolder(m_mainframe->m_hWnd, destFolder)) return;

	// Yes = Copy, No = Move.
	int verb = AfxMessageBox(CurLang->copymove_prompt, MB_YESNOCANCEL | MB_ICONQUESTION);
	if (verb == IDCANCEL) return;
	BOOL move = (verb == IDNO);

	if (FAILED(ShellCopyOrMoveItem(source, destFolder, move, m_mainframe->m_hWnd))) {
		AfxMessageBox(L"Windows failed to copy/move the item.");
		return;
	}

	if (move) {
		// Remove the moved item from the tree, propagating sizes upward
		// (same pattern as OnFileDelete).
		BOOL isfolder = (fv->selected->source->children[fv->selected->index] != NULL);
		ui64 subsize = fv->selected->source->sizes[fv->selected->index];
		if (isfolder) {
			delete fv->selected->source->children[fv->selected->index];
			fv->selected->source->children[fv->selected->index] = NULL;
			fv->selected->source->size_children -= subsize;
		} else {
			fv->selected->source->size_self -= subsize;
		}
		CFolder *folder = fv->selected->source->parent;
		while (folder != NULL) {
			folder->size_children -= subsize;
			folder = folder->parent;
		}
		fv->selected->source->sizes[fv->selected->index] = 0;
	}

	if (m_settings.auto_rescan)
		OnFileRefresh();
	else
		fv->OnUpdate(m_document);
}

void CSpaceMonger::OnSidebarFavAdd(void)
{
	((CMainFrame *)m_mainframe)->m_sidebar.FavoriteAddCurrent();
	SaveSettings();
}

void CSpaceMonger::OnSidebarFavRemove(void)
{
	((CMainFrame *)m_mainframe)->m_sidebar.FavoriteRemoveSelected();
	SaveSettings();
}

void CSpaceMonger::OnSidebarRecentRemove(void)
{
	((CMainFrame *)m_mainframe)->m_sidebar.RecentRemoveSelected();
	SaveSettings();
}

void CSpaceMonger::ScanPath(const wchar_t *path)
{
	CFolderTree *ft = (CFolderTree *)m_document;

	if (ft == NULL || path == NULL || path[0] == 0 || ft->m_scanning) return;
	ft->m_path = path;
	OnFileRefresh();
}

void CSpaceMonger::OnFileRefresh(void)
{
	CFolderTree *ft = (CFolderTree *)m_document;
	CMainFrame *frame = (CMainFrame *)m_mainframe;
	BOOL scanned;

	if (ft == NULL || ft->m_scanning) return;	// no re-entrant scans

	// Like the original 2.1 (which never disables its map window), the view
	// stays enabled during the scan so live nodes can be clicked and
	// selected. The frame itself stays enabled so the bottom scan status
	// row (and its Cancel button) stays clickable.
	frame->m_sidebar.EnableWindow(0);
	// The toolbar window stays ENABLED during the scan: zoom (full/in/out)
	// and Free Space remain usable mid-scan, and the buttons that must not
	// fire (Run/Delete/Refresh) are kept grayed per-button by
	// CMainToolBar::UpdateButtonsForView and no-op via their own m_scanning
	// guards even if clicked.
	frame->m_toolbar.UpdateButtonsForView((CFolderView *)m_view);
	if (::IsWindow(frame->m_locationBar.m_hWnd)) {
		frame->m_locationBar.EnableWindow(0);
		frame->m_locationBar.SetPath(ft->m_path);
	}
	m_view->SetDocument(NULL);
	m_view->UpdateWindow();

	((CFolderView *)m_view)->zoomlevel = 0;
	scanned = ft->LoadTree(ft->m_path, 1);
	m_view->SetDocument(m_document);
	ft->UpdateAllViews();
	frame->m_sidebar.EnableWindow(1);
	if (::IsWindow(frame->m_locationBar.m_hWnd)) {
		frame->m_locationBar.EnableWindow(1);
		frame->m_locationBar.SetPath(ft->m_path);
	}

	// Successful scans land at the top of the sidebar's Recent list.
	if (scanned && ft->m_path.GetLength() > 0 && !m_emergency)
		SM_PathListAdd(m_settings.recent, SM_PATHLIST_BUFSIZE,
			ft->m_path, SIDEBAR_RECENT_MAX);
	((CMainFrame *)m_mainframe)->m_sidebar.RefreshTree();
	((CMainFrame *)m_mainframe)->m_sidebar.RefreshRecent();
}

// Suggests a file name for the snapshot: the scanned folder's leaf name (a
// drive root becomes "C.smsnap"), with characters that file names reject
// replaced.  The dialog still lets the user pick any name and location.
static CString SM_DefaultSnapshotName(const CString &scanPath)
{
	CString name = scanPath;
	while (!name.IsEmpty()
		&& (name[name.GetLength() - 1] == L'\\' || name[name.GetLength() - 1] == L'/'))
		name.Delete(name.GetLength() - 1);

	int slash = name.ReverseFind(L'\\');
	int altslash = name.ReverseFind(L'/');
	if (altslash > slash) slash = altslash;
	if (slash >= 0) name = name.Mid(slash + 1);
	if (name.GetLength() == 2 && name[1] == L':') name = name.Left(1);

	for (int i = 0; i < name.GetLength(); i++) {
		wchar_t ch = name[i];
		if (ch == L':' || ch == L'*' || ch == L'?' || ch == L'"'
			|| ch == L'<' || ch == L'>' || ch == L'|')
			name.SetAt(i, L'_');
	}
	if (name.IsEmpty()) name = L"scan";
	name += L".smsnap";
	return name;
}

void CSpaceMonger::OnFileSaveSnapshot(void)
{
	CFolderTree *ft = (CFolderTree *)m_document;
	if (ft == NULL || ft->m_scanning || ft->GetRoot() == NULL) return;

	CFileDialog dialog(FALSE, L"smsnap", SM_DefaultSnapshotName(ft->m_path),
		OFN_OVERWRITEPROMPT | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR,
		CurLang->snapshot_filter, AfxGetMainWnd());
	dialog.m_ofn.lpstrTitle = CurLang->savesnapshot;
	if (dialog.DoModal() != IDOK) return;

	FolderSnapshotMeta meta;
	meta.rootPath = (const wchar_t *)ft->m_path;
	meta.clusterSize = ft->clustersize;
	meta.freeSpace = ft->freespace;
	meta.usedSpace = ft->usedspace;
	meta.totalSpace = ft->totalspace;
	meta.numFiles = ft->numfiles;
	meta.numFolders = ft->numfolders;
	meta.fileSpace = ft->filespace;

	CString path = dialog.GetPathName();
	int result = SM_SaveFolderSnapshot((const wchar_t *)path, ft->GetRoot(), meta);
	if (result != FOLDER_SNAPSHOT_OK) {
		CString message;
		message.Format(CurLang->snapshot_save_error_format, (const wchar_t *)path, result);
		AfxMessageBox(message, MB_OK | MB_ICONEXCLAMATION);
	}
}

void CSpaceMonger::OnFileOpenSnapshot(void)
{
	CFolderTree *ft = (CFolderTree *)m_document;
	if (ft == NULL || ft->m_scanning) return;

	CFileDialog dialog(TRUE, L"smsnap", NULL,
		OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR,
		CurLang->snapshot_filter, AfxGetMainWnd());
	dialog.m_ofn.lpstrTitle = CurLang->opensnapshot;
	if (dialog.DoModal() != IDOK) return;

	CString path = dialog.GetPathName();

	// Detach the view before the tree object replaces (and frees) its root;
	// the same bracket OnFileRefresh uses around LoadTree.
	m_view->SetDocument(NULL);
	int result = ft->LoadSnapshot((const wchar_t *)path);
	if (result != FOLDER_SNAPSHOT_OK) {
		m_view->SetDocument(m_document);
		ft->UpdateAllViews();
		CString message;
		message.Format(CurLang->snapshot_open_error_format, (const wchar_t *)path, result);
		AfxMessageBox(message, MB_OK | MB_ICONEXCLAMATION);
		return;
	}

	CMainFrame *frame = (CMainFrame *)m_mainframe;
	if (frame != NULL && ::IsWindow(frame->m_hWnd)) frame->ClearScanNotice();

	if (frame != NULL && ::IsWindow(frame->m_locationBar.m_hWnd))
		frame->m_locationBar.SetPath(ft->m_path);

	m_view->SetDocument(m_document);
	ft->UpdateAllViews();
	if (frame != NULL && ::IsWindow(frame->m_hWnd))
		frame->m_sidebar.RefreshTree();
}

void CSpaceMonger::OnFileRun(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	CFolderTree *ft = (CFolderTree *)m_document;

	if (fv == NULL || ft == NULL || fv->selected == NULL) return;

	std::wstring title = fv->BuildItemPathW(fv->selected);
	std::wstring path = fv->BuildContainerPathW(fv->selected);

	if ((INT_PTR)ShellExecuteW(NULL, NULL, title.c_str(), NULL, path.c_str(), SW_SHOWDEFAULT) <= 32)
		AfxMessageBox(L"Windows failed to open file.");
}

static HRESULT DeleteShellItem(const std::wstring& path, HWND owner, BOOL hard)
{
	HRESULT initResult = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	char uninitialize = initResult == S_OK || initResult == S_FALSE;
	IShellItem *item = NULL;
	IFileOperation *operation = NULL;
	HRESULT result;

	if (FAILED(initResult) && initResult != RPC_E_CHANGED_MODE)
		return initResult;

	result = SHCreateItemFromParsingName(path.c_str(), NULL, IID_PPV_ARGS(&item));
	if (FAILED(result)) {
		std::wstring preparedPath = PathUtil::PrepareLongPath(path);
		if (preparedPath != path)
			result = SHCreateItemFromParsingName(preparedPath.c_str(), NULL, IID_PPV_ARGS(&item));
	}
	if (SUCCEEDED(result))
		result = CoCreateInstance(CLSID_FileOperation, NULL, CLSCTX_INPROC_SERVER,
			IID_PPV_ARGS(&operation));
	if (SUCCEEDED(result))
		result = operation->SetOwnerWindow(owner);
	if (SUCCEEDED(result)) {
		if (hard)
			result = operation->SetOperationFlags(FOF_SILENT | FOF_NOCONFIRMATION);
		else
			result = operation->SetOperationFlags(
				FOF_SILENT | FOF_NOCONFIRMATION | FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE);
	}
	if (SUCCEEDED(result))
		result = operation->DeleteItem(item, NULL);
	if (SUCCEEDED(result))
		result = operation->PerformOperations();
	if (SUCCEEDED(result)) {
		BOOL aborted = FALSE;
		result = operation->GetAnyOperationsAborted(&aborted);
		if (SUCCEEDED(result) && aborted)
			result = E_ABORT;
	}

	if (operation != NULL)
		operation->Release();
	if (item != NULL)
		item->Release();
	if (uninitialize)
		CoUninitialize();
	return result;
}

void CSpaceMonger::DeleteSelection(BOOL hard)
{
	CFolderView *fv = (CFolderView *)m_view;
	CFolderTree *ft = (CFolderTree *)m_document;

	if (fv == NULL || ft == NULL || ft->m_scanning ||
		!SM_CanDeleteSelection(m_settings.disable_delete, fv->selected != NULL)) return;

	std::wstring title = fv->BuildItemPathW(fv->selected);
	BOOL isfolder;
	if (fv->selected->source->children[fv->selected->index] != NULL)
		isfolder = 1;
	else isfolder = 0;

	if (FAILED(DeleteShellItem(title, m_mainframe->m_hWnd, hard))) {
		AfxMessageBox(L"Windows failed to delete file.");
		return;
	}

	if (isfolder) {
		delete fv->selected->source->children[fv->selected->index];
		fv->selected->source->children[fv->selected->index] = NULL;
	}
	ui64 subsize = fv->selected->source->sizes[fv->selected->index];
	CFolder *folder = fv->selected->source;
	if (isfolder) folder->size_children -= subsize;
	else folder->size_self -= subsize;
	folder = folder->parent;
	while (folder != NULL) {
		folder->size_children -= subsize;
		folder = folder->parent;
	}
	fv->selected->source->sizes[fv->selected->index] = 0;
	fv->selected = NULL;

	if (m_settings.auto_rescan)
		OnFileRefresh();
	else
		fv->OnUpdate(m_document);
}

void CSpaceMonger::OnFileDelete(void)
{
	DeleteSelection(FALSE);
}

void CSpaceMonger::OnFileHardDelete(void)
{
	DeleteSelection(TRUE);
}

void CSpaceMonger::OnEditDeselect(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL || ScanActive() || fv->selected == NULL) return;
	fv->selected = NULL;
	fv->OnUpdate(m_document);
}

void CSpaceMonger::OnZoomIn(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL) return;
	fv->ZoomIn(fv->selected);
}

void CSpaceMonger::OnZoomOut(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL) return;
	fv->ZoomOut();
}

void CSpaceMonger::OnZoomFull(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	if (fv == NULL) return;
	fv->ZoomFull();
}

void CSpaceMonger::OnShowFree(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	CMainFrame *mf = (CMainFrame *)m_mainframe;
	if (fv == NULL || mf == NULL) return;

	BOOL showfreespace = !fv->showfreespace;
	mf->m_toolbar.EnableState(CMainToolBar::ViewFree, showfreespace);
	fv->ShowFreeSpace(showfreespace);
}

void CSpaceMonger::OnSettings(void)
{
	CSettingsDialog settingsdialog;
	if (settingsdialog.DoModal() == IDOK) {
		SaveSettings();
		SM_ApplyShellMenu(m_settings.shell_menu, CurLang->open_in_spacemonger_ai);
		if (m_view != NULL && m_document != NULL) {
			m_view->OnUpdate(m_document);
			((CFolderView *)m_view)->UpdateTitleBar();
		}
		((CMainFrame *)m_mainframe)->m_toolbar.Reload();
		((CMainFrame *)m_mainframe)->m_locationBar.RefreshLanguage();
	}
}

void CSpaceMonger::OnFileProperties(void)
{
	CFolderView *fv = (CFolderView *)m_view;
	CFolderTree *ft = (CFolderTree *)m_document;

	if (fv == NULL || ft == NULL || fv->selected == NULL) return;

	std::wstring path = fv->BuildItemPathW(fv->selected);

	SHELLEXECUTEINFOW si;
	ZeroMemory(&si, sizeof(si));
	si.cbSize = sizeof(si);
	si.hwnd = fv->GetSafeHwnd();
	si.nShow = SW_SHOW;
	si.fMask  = SEE_MASK_INVOKEIDLIST;
	si.lpVerb = L"properties";
	si.lpFile = path.c_str();
	if (!ShellExecuteExW(&si))
		AfxMessageBox(L"Windows failed to show file properties.");
}

void CSpaceMonger::OnAbout()
{
	CAboutDialog about;
	about.DoModal();
}

void CSpaceMonger::OnIgnoreUpdate(CCmdUI *ui)
{
	GeneralIgnoreUpdate(ui);
}

void GeneralIgnoreUpdate(CCmdUI *ui)
{
	CFolderView *fv = (CFolderView *)theApp.m_view;
	const TreemapNode *cur = fv->selected;
	int zoom = fv->zoomlevel;

	if (ui->m_nID == ID_FILE_DELETE) {
		if (!SM_CanDeleteSelection(theApp.m_settings.disable_delete, cur != NULL))
			ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_RUN) {
		if (cur == NULL) ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_PROPERTIES) {
		if (cur == NULL) ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_REFRESH) {
		CFolderTree *ft = (CFolderTree *)theApp.m_document;
		if (ft == NULL || ft->GetRoot() == NULL) ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_FREE) {
		CFolderTree *ft = (CFolderTree *)theApp.m_document;
		ui->SetCheck(fv->showfreespace);
		// Safe mid-scan: the flag is read by every live frame.  During a scan
		// no tree is attached yet, so GetRoot() is NULL but the toggle works.
		if (ft == NULL || (ft->GetRoot() == NULL && !ft->m_scanning)) ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_ZOOM_IN) {
		if (cur == NULL || (cur->flags & 1) == 0)
			ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_ZOOM_OUT || ui->m_nID == ID_VIEW_ZOOM_FULL) {
		if (zoom == 0) ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_ZOOMCONTAINER) {
		if (cur == NULL || ScanActive()) ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_ZOOM_BACK) {
		if (ScanActive() || !fv->HasZoomBack()) ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_ZOOM_FORWARD) {
		if (ScanActive() || !fv->HasZoomForward()) ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_OPENCONTAINER) {
		if (cur == NULL || ScanActive()) ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_OPENNOTEPAD) {
		if (cur == NULL || (cur->flags & 1) != 0 || ScanActive()) ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_HIDE) {
		// Hide only adds to the view's hidden-entry set, so it is safe mid-scan.
		if (cur == NULL) ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_COPYMOVE) {
		if (cur == NULL || ScanActive()
			|| !SM_CanDeleteSelection(theApp.m_settings.disable_delete, cur != NULL))
			ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_SCANFOLDER) {
		if (cur == NULL || (cur->flags & 1) == 0 || ScanActive()) ui->Enable(0);
	}
	else if (ui->m_nID == ID_FILE_COPYNAMES) {
		if (cur == NULL) ui->Enable(0);
	}
	else if (ui->m_nID == ID_VIEW_UNSCANNED) {
		ui->SetCheck(fv->IsUnscannedShown());
	}
}
