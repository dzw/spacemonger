
#include "stdafx.h"
#include "SpaceMonger.h"
#include "FolderTree.h"
#include "Lang.h"
#include "PathList.h"
#include "LocationPath.h"
#include "LocationBar.h"
#include "WinDpi.h"

// Base metrics, in 96-DPI pixels; scaled per window at runtime.
#define LOCATIONBAR_BASEH			26
#define LOCATIONBAR_DROPDOWN_BASEH	220
#define LOCATIONBAR_MINCOMBO_BASEW	80

BEGIN_MESSAGE_MAP(CLocationEdit, CEdit)
	ON_WM_KEYDOWN()
END_MESSAGE_MAP()

CLocationEdit::CLocationEdit()
{
	m_bar = NULL;
}

void CLocationEdit::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (m_bar != NULL) {
		if (nChar == VK_RETURN) {
			m_bar->CommitPath();
			return;							// swallow: no beep, no default button
		}
		if (nChar == VK_ESCAPE) {
			m_bar->SyncFromDocument();
			return;
		}
	}
	CEdit::OnKeyDown(nChar, nRepCnt, nFlags);
}

BEGIN_MESSAGE_MAP(CLocationBar, CWnd)
	ON_WM_CREATE()
	ON_WM_DESTROY()
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_SIZE()
	ON_CBN_SELENDOK(IDC_LOCATIONBAR_COMBO, OnComboSelEndOk)
	ON_CBN_DROPDOWN(IDC_LOCATIONBAR_COMBO, OnComboDropdown)
END_MESSAGE_MAP()

CLocationBar::CLocationBar()
{
	m_dpi = 96;
	m_created = FALSE;
	m_committing = FALSE;
}

CLocationBar::~CLocationBar()
{
}

BOOL CLocationBar::Create(CWnd *parent)
{
	return CWnd::Create(NULL, NULL,
		WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
		CRect(0, 0, 1, 1), parent, IDC_LOCATIONBAR);
}

int CLocationBar::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CWnd::OnCreate(lpCreateStruct) == -1) return(-1);

	RecreateFonts();

	if (!m_combo.Create(WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL
		| CBS_DROPDOWN | CBS_AUTOHSCROLL,
		CRect(0, 0, 10, LOCATIONBAR_DROPDOWN_BASEH), this, IDC_LOCATIONBAR_COMBO))
		return(-1);
	m_combo.SendMessage(WM_SETFONT, (WPARAM)m_font.GetSafeHandle(), MAKELPARAM(TRUE, 0));

	// Subclass the combo's edit control so Enter/Escape reach the bar even
	// though the frame's accelerators would otherwise eat Enter (= Open).
	m_edit.SetBar(this);
	if (!m_edit.SubclassWindow(::GetWindow(m_combo.m_hWnd, GW_CHILD)))
		m_edit.SubclassDlgItem(IDC_LOCATIONBAR_COMBO, this);	// fallback: whole combo

	m_created = TRUE;
	LayoutChildren();

	return(0);
}

void CLocationBar::OnDestroy(void)
{
	if (m_font.m_hObject != NULL) m_font.DeleteObject();
	CWnd::OnDestroy();
}

void CLocationBar::RecreateFonts(void)
{
	m_dpi = (int)SM_GetWindowDpi(m_hWnd);

	if (m_font.m_hObject != NULL) m_font.DeleteObject();
	m_font.CreateFont(-MulDiv(8, m_dpi, 72),
		0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE, L"Tahoma");

	if (m_combo.m_hWnd != NULL)
		m_combo.SendMessage(WM_SETFONT, (WPARAM)m_font.GetSafeHandle(), MAKELPARAM(TRUE, 0));

	LayoutChildren();
	Invalidate(FALSE);
}

void CLocationBar::RefreshLanguage(void)
{
	LayoutChildren();
	Invalidate(FALSE);
}

/////////////////////////////////////////////////////////////////////////////
// Metrics and layout

int CLocationBar::GetIdealHeight(void)
{
	int dpi = (m_hWnd == NULL) ? 96 : (int)SM_GetWindowDpi(m_hWnd);
	return MulDiv(LOCATIONBAR_BASEH, dpi, 96);
}

int CLocationBar::GetLabelWidth(CDC *dc)
{
	const wchar_t *label = (CurLang->location != NULL) ? CurLang->location : L"Location";
	CSize extent;
	CFont *oldfont = dc->SelectObject(&m_font);
	extent = dc->GetTextExtent(label, (int)wcslen(label));
	dc->SelectObject(oldfont);

	// Left margin, the label, the ">" separator, then the gap before the box.
	return MulDiv(6, m_dpi, 96) + extent.cx + MulDiv(14, m_dpi, 96);
}

void CLocationBar::LayoutChildren(void)
{
	CRect rect;
	int labelW, comboW;

	if (!m_created || m_hWnd == NULL || m_combo.m_hWnd == NULL) return;
	GetClientRect(&rect);
	if (rect.Width() <= 0 || rect.Height() <= 0) return;

	CDC *dc = GetDC();
	labelW = GetLabelWidth(dc);
	ReleaseDC(dc);

	if (labelW > rect.Width() - MulDiv(LOCATIONBAR_MINCOMBO_BASEW, m_dpi, 96))
		labelW = rect.Width() - MulDiv(LOCATIONBAR_MINCOMBO_BASEW, m_dpi, 96);
	if (labelW < 0) labelW = 0;

	comboW = rect.Width() - labelW - MulDiv(4, m_dpi, 96);
	if (comboW < 20) comboW = 20;

	m_combo.MoveWindow(labelW, MulDiv(2, m_dpi, 96), comboW,
		MulDiv(LOCATIONBAR_DROPDOWN_BASEH, m_dpi, 96));
}

void CLocationBar::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	LayoutChildren();
}

/////////////////////////////////////////////////////////////////////////////
// Painting

BOOL CLocationBar::OnEraseBkgnd(CDC *pDC)
{
	return(TRUE);	// OnPaint fills everything
}

void CLocationBar::OnPaint(void)
{
	CPaintDC dc(this);
	CRect rect;
	CString label;
	CSize extent;
	CFont *oldfont;
	int x, y, ax, ay;

	GetClientRect(&rect);
	if (rect.Width() <= 0 || rect.Height() <= 0) return;

	dc.FillSolidRect(rect, GetSysColor(COLOR_3DFACE));
	dc.FillSolidRect(0, rect.bottom - 1, rect.Width(), 1, GetSysColor(COLOR_3DSHADOW));

	label = (CurLang->location != NULL) ? CurLang->location : L"Location";

	oldfont = dc.SelectObject(&m_font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));

	extent = dc.GetTextExtent(label);
	x = MulDiv(6, m_dpi, 96);
	y = (rect.Height() - extent.cy) / 2;
	dc.TextOut(x, y, label);

	// The original separates the label from the path box with a small ">".
	ax = x + extent.cx + MulDiv(5, m_dpi, 96);
	ay = rect.Height() / 2;
	if (ax + MulDiv(4, m_dpi, 96) < rect.Width() - 2) {
		CPen pen(PS_SOLID, 1, GetSysColor(COLOR_WINDOWTEXT));
		CPen *oldpen = dc.SelectObject(&pen);
		CBrush brush(GetSysColor(COLOR_WINDOWTEXT));
		CBrush *oldbrush = dc.SelectObject(&brush);
		POINT triangle[3] = {
			{ ax, ay - MulDiv(3, m_dpi, 96) },
			{ ax, ay + MulDiv(3, m_dpi, 96) },
			{ ax + MulDiv(4, m_dpi, 96), ay },
		};
		dc.Polygon(triangle, 3);
		dc.SelectObject(oldbrush);
		dc.SelectObject(oldpen);
	}

	dc.SelectObject(oldfont);
}

/////////////////////////////////////////////////////////////////////////////
// Path handling

void CLocationBar::SetComboText(const wchar_t *path)
{
	CString current;

	if (m_combo.m_hWnd == NULL) return;
	if (path == NULL) path = L"";

	m_combo.GetWindowText(current);
	if (current == path) return;
	m_combo.SetWindowText(path);
}

void CLocationBar::SetPath(const wchar_t *path)
{
	// Never yank the text out from under the user while they are typing.
	HWND focus = ::GetFocus();
	if (focus != NULL && (focus == m_combo.m_hWnd || ::IsChild(m_combo.m_hWnd, focus)))
		return;
	SetComboText(path);
}

void CLocationBar::SyncFromDocument(void)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	CFolderTree *ft = (app != NULL) ? (CFolderTree *)app->m_document : NULL;

	SetComboText(ft != NULL ? (const wchar_t *)ft->m_path : L"");
}

void CLocationBar::FillDropdown(void)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	CString current;
	int i, count;

	if (app == NULL) return;

	m_combo.GetWindowText(current);
	m_combo.ResetContent();
	count = SM_PathListCount(app->m_settings.recent);
	for (i = 0; i < count; i++) {
		wchar_t path[SM_PATHLIST_BUFSIZE];
		if (SM_PathListGet(app->m_settings.recent, i, path, SM_PATHLIST_BUFSIZE))
			m_combo.AddString(path);
	}
	m_combo.SetWindowText(current);
}

void CLocationBar::CommitPath(void)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	CFolderTree *ft;
	wchar_t typed[SM_LOCATIONPATH_MAX];
	wchar_t path[SM_LOCATIONPATH_MAX];
	DWORD attrs;

	if (m_committing) return;
	m_committing = TRUE;

	app = (CSpaceMonger *)AfxGetApp();
	ft = (app != NULL) ? (CFolderTree *)app->m_document : NULL;
	if (ft == NULL) {
		m_committing = FALSE;
		return;
	}

	m_combo.GetWindowText(typed, SM_LOCATIONPATH_MAX);
	if (!SM_NormalizeLocationPath(typed, path, SM_LOCATIONPATH_MAX)) {
		// An emptied box means "go back to what is on screen".
		SyncFromDocument();
		m_committing = FALSE;
		return;
	}

	if (ft->m_scanning || ft->m_path.CompareNoCase(path) == 0) {
		SetComboText(ft->m_path);
		m_committing = FALSE;
		return;
	}

	attrs = GetFileAttributesW(path);
	if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
		CString message;
		message.Format(CurLang->scan_path_error_format, path);
		MessageBox(message, L"SpaceMonger", MB_OK | MB_ICONEXCLAMATION);
		SetComboText(ft->m_path);
		m_committing = FALSE;
		return;
	}

	app->ScanPath(path);
	SetComboText(ft->m_path);

	m_committing = FALSE;
}

void CLocationBar::OnComboSelEndOk(void)
{
	int sel = m_combo.GetCurSel();

	if (sel >= 0) {
		CString path;
		m_combo.GetLBText(sel, path);
		SetComboText(path);
	}
	CommitPath();
}

void CLocationBar::OnComboDropdown(void)
{
	FillDropdown();
}
