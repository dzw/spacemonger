
#ifndef CSIDEBAR_H
#define CSIDEBAR_H

// The left sidebar from the original SpaceMonger 2.1 UI: a vertical tab strip
// (Drives / Folder Tree / Favorites / Recent) with one panel per tab.  The
// sidebar is a single child window of CMainFrame; the tab strip is drawn
// directly on it, and each panel is a child list/tree control positioned to
// the right of the strip by OnSize.

class CFolderTree;
struct CFolder;

#define SIDEBAR_TAB_DRIVES		0
#define SIDEBAR_TAB_FOLDERTREE	1
#define SIDEBAR_TAB_FAVORITES	2
#define SIDEBAR_TAB_RECENT		3
#define SIDEBAR_TAB_COUNT		4

// Child control IDs (0xE9xx keeps clear of the MFC frame ids and the
// resource.h command range).
#define IDC_SIDEBAR				0xE900
#define IDC_SIDEBAR_DRIVES		0xE901
#define IDC_SIDEBAR_TREE		0xE902
#define IDC_SIDEBAR_FAVORITES	0xE903
#define IDC_SIDEBAR_RECENT		0xE904

// Path-list entry limits (see PathList.h for the storage format).
#define SIDEBAR_FAVORITES_MAX	12
#define SIDEBAR_RECENT_MAX		10

class CSidebar : public CWnd {
public:
	CSidebar();
	virtual ~CSidebar();

	BOOL Create(CWnd *parent);

	int GetIdealWidth(void);		// DPI-aware width for CMainFrame::RecalcLayout

	void RefreshAll(void);
	void RefreshDrives(void);
	void RefreshTree(void);
	void RefreshFavorites(void);
	void RefreshRecent(void);

	void ScanPath(const wchar_t *path);
	void FavoriteAddCurrent(void);
	void FavoriteRemoveSelected(void);
	void RecentRemoveSelected(void);

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy(void);
	afx_msg void OnPaint(void);
	afx_msg BOOL OnEraseBkgnd(CDC *pDC);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnContextMenu(CWnd *wnd, CPoint point);
	afx_msg void OnDrivesDblClk(NMHDR *hdr, LRESULT *result);
	afx_msg void OnFavoritesClick(NMHDR *hdr, LRESULT *result);
	afx_msg void OnRecentClick(NMHDR *hdr, LRESULT *result);
	afx_msg void OnTreeSelChanged(NMHDR *hdr, LRESULT *result);
	afx_msg void OnTreeExpanded(NMHDR *hdr, LRESULT *result);
	BOOL OnWndMsg(UINT message, WPARAM wParam, LPARAM lParam, LRESULT *pResult);
	DECLARE_MESSAGE_MAP()

protected:
	void RecreateGdiObjects(void);
	void LayoutPanels(void);
	void ShowActivePanel(void);
	void InsertTreeLevel(HTREEITEM parent, CFolder *folder);
	static BOOL FolderHasFolderChildren(CFolder *folder);
	BOOL HitTestTab(CPoint point, int *tabOut);

	CListCtrl m_drivesList;
	CTreeCtrl m_tree;
	CListCtrl m_favList;
	CListCtrl m_recentList;

	CImageList m_driveIcons;
	CImageList m_treeIcons;
	CImageList m_tabIcons;

	CFont m_tabFont;
	CBrush m_accentBrush;
	HICON m_tabIconHandles[SIDEBAR_TAB_COUNT];
	int m_active;
	int m_dpi;
	int m_updatingTree;
	BOOL m_created;
};

#endif
