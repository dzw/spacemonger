#ifndef FOLDERVIEW_H
#define FOLDERVIEW_H

#include "FolderTree.h"
#include "TipWnd.h"
#include "TreemapLayout.h"
#include "IconAtlas.h"

#ifdef bool
#pragma push_macro("bool")
#undef bool
#endif
#include <vector>
#include <set>
#include <map>
#include <string>
#ifdef bool
#pragma pop_macro("bool")
#endif

typedef TreemapNode CDisplayFolder;

class AsyncScanEngine;

class CFolderView : public CFreeView {
public:
	CFolderView();
	DECLARE_DYNCREATE(CFolderView)
	virtual ~CFolderView();

	void UpdateLiveScanLayout(AsyncScanEngine& engine, ui64 totalspace, ui64 freespace);
	void ClearLiveScanLayout(void);
	virtual void SetDocument(CFreeDoc *doc = NULL);
	virtual void SetPalette(void);

	void BuildTitleReverse(CFolder *folder, CString &string);
	const TreemapNode *GetDisplayFolderFromPoint(const CPoint &point);
	const TreemapNode *GetContainerDisplayFolderFromPoint(const CPoint &point);
	void HighlightPathAtPoint(const CPoint &point);

	void ZoomIn(const TreemapNode *folder);
	void ZoomOut(void);
	void ZoomFull(void);
	void ZoomToFolder(CFolder *target);
	void ZoomBack(void);
	void ZoomForward(void);
	BOOL HasZoomBack(void);
	BOOL HasZoomForward(void);
	void HideSelection(void);
	void ShowFreeSpace(BOOL show);

	// Left toolbar strip (original 2.1): painted inside this view.
	int GetBarWidth(void);
	void SetMapMode(int mode);
	void SetShowUnscanned(BOOL shown);
	BOOL IsUnscannedShown(void) { return showunscanned; }
	void SetToolMode(int mode);

	inline bool IsAnythingOpen(void)
		{ return rootfolder != NULL; }
	inline bool IsAnythingSelected(void)
		{ return selected != NULL; }
	inline bool IsSelectedAFolder(void)
		{ return selected != NULL && (selected->flags & 1) != 0; }
	inline bool IsZoomFull(void)
		{ return zoomlevel == 0; }

	void UpdateTitleBar(void);
	void RecreateFonts(void);

	void SelectFolder(const TreemapNode *cur);
	void BuildTitleReverseW(CFolder *folder, std::wstring& string);
	std::wstring BuildItemPathW(const TreemapNode *folder);
	std::wstring BuildContainerPathW(const TreemapNode *folder);

	//{{AFX_VIRTUAL(CFolderView)
protected:
	virtual void OnDraw(CDC *pDC);
	//}}AFX_VIRTUAL

protected:
	//{{AFX_MSG(CFolderView)
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnLButtonDown(UINT flags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnCaptureChanged(CWnd *pWndLast);
	afx_msg void OnLButtonDblClk(UINT flags, CPoint point);
	afx_msg void OnRButtonUp(UINT flags, CPoint point);
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy();
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
	afx_msg void OnPaint();
	//}}AFX_MSG
	afx_msg void OnIgnoreUpdate(CCmdUI *ui);
	BOOL OnWndMsg(UINT message, WPARAM wParam, LPARAM lParam, LRESULT *pResult);
	afx_msg void OnActivate(UINT nState, CWnd *pWndOther, BOOL bMinimized);
	DECLARE_MESSAGE_MAP()

public:
	virtual void OnUpdate(CFreeDoc *doc);

protected:
	const TreemapNode *NodeForFolder(CFolder *folder);
	static bool HiddenFilter(const void *context, CFolder *folder, ui32 index);
	void DrawTreemapBar(CDC *pDC);
	BOOL HitTestBarButton(CPoint point, int *btnOut);
	void HandleBarButton(int btn);
	void SetupBarTip(int btn, CPoint point);
	void MinimalRectOn(CDC *dc, const CRect &rect);
	void MinimalRectOff(CDC *dc, const CRect &rect);
	void MinimalDrawDisplayFolder(CDC *pDC, const TreemapNode *cur, BOOL selected);
	void MinimalDrawDisplayFolderText(CDC *pDC, const TreemapNode *cur, BOOL selected);
	void AnimateBox(const CRect &start, const CRect &end);
	void SetupInfoTip(const TreemapNode *cur);
	void SetupNameTip(const TreemapNode *cur);
	void SetNameTipFont(HFONT font);

protected:
	CPalette m_palette;
	CBrush black, white;
	CFont minifont;
	IconAtlas m_icons;
	std::vector<HFONT> m_unicodeFonts;
	HFONT m_nameTipFontChoice;
	CFolder *rootfolder;
	std::vector<TreemapNode> m_layoutNodes;
	// Owns the name strings referenced by live-scan layout nodes, so the
	// nodes outlive the scan engine's arenas (e.g. on a cancelled scan).
	std::vector<std::wstring> m_liveNameStorage;
	// Zoom history for Zoom Back / Zoom Forward (original 2.1 navigation).
	std::vector<CFolder *> m_zoomBack, m_zoomForward;
	BOOL m_zoomNavigating;
	// Entries hidden by the Hide command, keyed by (parent folder, entry
	// name).  A name key survives the in-place re-sort that CFolder::Finalize
	// applies to every folder when a scan completes; an index key would keep
	// pointing at whatever entry took the hidden one's slot.  Cleared when
	// the document is detached (a fresh scan starts a new tree).
	std::map<CFolder *, std::set<std::wstring>> m_hiddenEntries;
	// Recursive file+subfolder counts for the "size / entries" header text,
	// memoised per folder.  Cleared whenever the tree is replaced.
	mutable std::map<CFolder *, ui64> m_entryCounts;
	ui64 CountEntries(CFolder *folder) const;
	// Left toolbar strip state (original 2.1).
	int m_toolmode;			// 0 cursor, 1 zoom-region, 2-4 deferred tools
	BOOL m_dragging;		// zoom-region rubber band in progress
	CPoint m_dragStart, m_dragLast;
	CTipWnd m_bartip;
	BOOL m_barTipShown;
	int mapmode;			// SIZEMODE_* (persisted)
	BOOL showunscanned;		// Show the |unscanned block (persisted)
	CTipWnd m_infotipwnd;
	CTipWnd m_nametipwnd;
	const TreemapNode *lastcur;

public:
	int zoomlevel;
	const TreemapNode *selected;
	BOOL showfreespace;
};

#endif
