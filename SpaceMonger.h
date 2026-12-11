
#ifndef CSPACEMONGER_H
#define CSPACEMONGER_H

#ifndef __AFXWIN_H__
	#error include 'stdafx.h' before including this file for PCH
#endif

#include "resource.h"   // main symbols
#include "Settings.h"   // CCurrentSettings, validation, INI store
#include "MainFrm.h"    // Main window

class CSpaceMonger : public CWinApp {
public:
	CSpaceMonger();
	~CSpaceMonger();

	//{{AFX_VIRTUAL(CSpaceMonger)
	virtual BOOL InitInstance();
	virtual int ExitInstance();
	virtual BOOL PreTranslateMessage(MSG *pMsg);
	//}}AFX_VIRTUAL

	//{{AFX_MSG(CSpaceMonger)
	afx_msg void OnAbout();
	afx_msg void OnAppExit(void);
	afx_msg void OnFileOpen(void);
	afx_msg void OnFileRefresh(void);
	afx_msg void OnFileRun(void);
	afx_msg void OnFileDelete(void);
	afx_msg void OnFileHardDelete(void);
	afx_msg void OnEditDeselect(void);
	afx_msg void OnZoomFull(void);
	afx_msg void OnZoomIn(void);
	afx_msg void OnZoomOut(void);
	afx_msg void OnShowFree(void);
	afx_msg void OnSettings(void);
	afx_msg void OnFileProperties(void);
	afx_msg void OnMapDrive(void);
	afx_msg void OnDisconnectDrive(void);
	afx_msg void OnViewZoomContainer(void);
	afx_msg void OnViewZoomBack(void);
	afx_msg void OnViewZoomForward(void);
	afx_msg void OnFileOpenContainer(void);
	afx_msg void OnFileOpenNotepad(void);
	afx_msg void OnFileHide(void);
	afx_msg void OnFileCopyMove(void);
	afx_msg void OnFileScanFolder(void);
	afx_msg void OnFileCopyNames(void);
	afx_msg void OnViewUnscanned(void);
	afx_msg void OnFileSaveSnapshot(void);
	afx_msg void OnFileOpenSnapshot(void);
	afx_msg void OnSidebarFavAdd(void);
	afx_msg void OnSidebarFavRemove(void);
	afx_msg void OnSidebarRecentRemove(void);
	afx_msg void OnIgnoreUpdate(CCmdUI *ui);
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()

public:
	// Loads settings from the resolved configuration source (roving INI file
	// or registry) and applies the language.  Returns the number of values
	// that were read; *corrections receives SM_ValidateSettings' fix count.
	int LoadSettings(int *corrections);

	// Saves settings to the resolved configuration source, unless we are
	// running in Emergency Mode (which never writes configuration).
	void SaveSettings(void);

	// Deletes (hard: permanently, else to the Recycle Bin) the view's
	// current selection and prunes it from the in-memory tree.
	void DeleteSelection(BOOL hard);

	// Scans the given folder path: the single entry point shared by the
	// Location bar, the sidebar and the rest of the commands.
	void ScanPath(const wchar_t *path);

	CFrameWnd *m_mainframe;
	CFreeDoc *m_document;
	CFreeView *m_view;

	HACCEL m_hAccelTable;	// Keyboard accelerators (no menu bar exists)

	CCurrentSettings m_settings;

	// Resolved configuration: SM_CONFIG_REGISTRY or SM_CONFIG_INI.  When
	// SM_CONFIG_INI, m_configPath names the roving SpaceMonger.ini (either
	// from --config on the command line, or next to the executable).
	int m_configSource;
	CString m_configPath;

	// Emergency Mode (mirrors the original 2.1 behavior): entered when the
	// stored configuration is damaged and the user chose to continue.  The
	// program runs on default settings and never saves configuration.
	int m_emergency;
};

void GeneralIgnoreUpdate(CCmdUI *ui);

extern CSpaceMonger theApp;

#endif
