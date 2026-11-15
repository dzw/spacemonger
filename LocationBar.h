#ifndef LOCATIONBAR_H
#define LOCATIONBAR_H

// The original 2.1 "Location" bar: the path box that sits under the toolbar.
// It shows the folder currently scanned in the treemap; typing another path
// and pressing Enter scans that folder, and the dropdown offers the recently
// scanned paths (settings.recent, the same list as the sidebar's Recent tab).

#define IDC_LOCATIONBAR			0xEA00
#define IDC_LOCATIONBAR_COMBO	0xEA01

class CLocationBar;

// The combo's edit control, subclassed so the bar sees Enter/Escape straight
// from the keyboard.  Going through PreTranslateMessage instead would let the
// frame's single-key accelerators (Enter = Open) swallow them first.
class CLocationEdit : public CEdit {
public:
	CLocationEdit();
	void SetBar(CLocationBar *bar) { m_bar = bar; }

protected:
	afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
	DECLARE_MESSAGE_MAP()

	CLocationBar *m_bar;
};

class CLocationBar : public CWnd {
	friend class CLocationEdit;

public:
	CLocationBar();
	virtual ~CLocationBar();

	BOOL Create(CWnd *parent);

	int GetIdealHeight(void);			// DPI-aware row height

	void SyncFromDocument(void);		// show the document's scan root
	void SetPath(const wchar_t *path);	// programmatic update (scan finished)
	void RecreateFonts(void);
	void RefreshLanguage(void);			// after a language switch

protected:
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnDestroy(void);
	afx_msg void OnPaint(void);
	afx_msg BOOL OnEraseBkgnd(CDC *pDC);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnComboSelEndOk(void);
	afx_msg void OnComboDropdown(void);
	DECLARE_MESSAGE_MAP()

protected:
	void LayoutChildren(void);
	void CommitPath(void);
	void FillDropdown(void);
	void SetComboText(const wchar_t *path);
	int GetLabelWidth(CDC *dc);

	CFont m_font;
	CComboBox m_combo;
	CLocationEdit m_edit;
	int m_dpi;
	BOOL m_created;
	BOOL m_committing;		// guards re-entrant commits (Enter + CBN_SELENDOK)
};

#endif
