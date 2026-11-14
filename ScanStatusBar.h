
#ifndef CSCANSTATUSBAR_H
#define CSCANSTATUSBAR_H

#include "AsyncScanEngine.h"

// The single-line scan status row from the original SpaceMonger 2.1 UI,
// docked along the bottom edge of the main frame while a scan runs:
//
//   [ ████████░░░░░░ progress ] [ v Scanning Disk... . D:\path\to\current ]
//
// The chevron expands the row to a second line with the file/folder counts
// and a Cancel button.  The row lives on CMainFrame; CFolderTree::LoadTree
// drives it through BeginScan / UpdateFromProgress / EndScan.

#define IDC_SCANSTATUS			0xE910
#define IDC_SCANSTATUS_CANCEL	0xE911
#define WM_SCANSTATUS_CHANGED	(WM_APP + 44)

class CScanStatusBar : public CWnd {
public:
	CScanStatusBar();
	virtual ~CScanStatusBar();

	BOOL Create(CWnd *parent);

	BOOL cancelled;				// set by the Cancel button or the Esc key
	BOOL IsVisible(void);

	void BeginScan(void);
	void UpdateFromProgress(const ScanProgress &progress, ui64 usedspace);
	void EndScan(void);

	int GetRowHeight(void);		// DPI-aware, doubled when expanded

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy(void);
	afx_msg void OnPaint(void);
	afx_msg BOOL OnEraseBkgnd(CDC *pDC);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnCancelButton(void);
	BOOL OnWndMsg(UINT message, WPARAM wParam, LPARAM lParam, LRESULT *pResult);
	DECLARE_MESSAGE_MAP()

protected:
	void RecreateGdiObjects(void);
	void LayoutChildren(void);
	void NotifyParent(void);
	BOOL HitTestChevron(CPoint point);

	CProgressCtrl m_progress;
	CButton m_cancelButton;

	CFont m_labelFont;			// bold, for "Scanning"
	CFont m_textFont;			// regular, for the path and counts
	int m_dpi;
	BOOL m_expanded;
	BOOL m_created;

	wchar_t m_currentPath[MAX_PATH + 4];
	ui64 m_files, m_folders;
};

#endif
