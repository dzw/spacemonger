
#include "stdafx.h"
#include "Lang.h"
#include "PathUtil.h"
#include "WinDpi.h"
#include "ScanStatusBar.h"
#include <cmath>

// Base metrics, in 96-DPI pixels; scaled per window at runtime.
#define SCANSTATUS_ROW_BASEH	22
#define SCANSTATUS_BAR_BASEW	190

BEGIN_MESSAGE_MAP(CScanStatusBar, CWnd)
	ON_WM_CREATE()
	ON_WM_DESTROY()
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_LBUTTONDOWN()
	ON_WM_SIZE()
	ON_BN_CLICKED(IDC_SCANSTATUS_CANCEL, OnCancelButton)
END_MESSAGE_MAP()

CScanStatusBar::CScanStatusBar()
{
	cancelled = 0;
	m_dpi = 96;
	m_expanded = FALSE;
	m_created = FALSE;
	m_currentPath[0] = 0;
	m_files = 0;
	m_folders = 0;
}

CScanStatusBar::~CScanStatusBar()
{
}

BOOL CScanStatusBar::Create(CWnd *parent)
{
	if (!CWnd::Create(NULL, NULL, WS_CHILD | WS_CLIPSIBLINGS,
		CRect(0, 0, 1, 1), parent, IDC_SCANSTATUS))
		return(FALSE);
	m_created = TRUE;
	return(TRUE);
}

int CScanStatusBar::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CWnd::OnCreate(lpCreateStruct) == -1) return(-1);

	m_dpi = SM_GetWindowDpi(m_hWnd);

	if (!m_progress.Create(WS_CHILD | WS_VISIBLE | WS_BORDER,
		CRect(0, 0, 1, 1), this, 1)) return(-1);
	if (!m_cancelButton.Create(CurLang->cancel,
			WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
			CRect(0, 0, 1, 1), this, IDC_SCANSTATUS_CANCEL)) return(-1);
	m_cancelButton.ShowWindow(SW_HIDE);

	RecreateGdiObjects();

	HFONT guifont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
	m_progress.SendMessage(WM_SETFONT, (WPARAM)guifont, MAKELPARAM(TRUE, 0));
	m_cancelButton.SendMessage(WM_SETFONT, (WPARAM)guifont, MAKELPARAM(TRUE, 0));

	m_progress.SetRange(0, 4096);
	m_progress.SetPos(0);

	return(0);
}

void CScanStatusBar::OnDestroy(void)
{
	if (m_labelFont.m_hObject != NULL) m_labelFont.DeleteObject();
	if (m_textFont.m_hObject != NULL) m_textFont.DeleteObject();
	CWnd::OnDestroy();
}

void CScanStatusBar::RecreateGdiObjects(void)
{
	m_dpi = SM_GetWindowDpi(m_hWnd);

	if (m_labelFont.m_hObject != NULL) m_labelFont.DeleteObject();
	m_labelFont.CreateFont(-MulDiv(8, m_dpi, 72),
		0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE, L"Tahoma");

	if (m_textFont.m_hObject != NULL) m_textFont.DeleteObject();
	m_textFont.CreateFont(-MulDiv(8, m_dpi, 72),
		0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE, L"Tahoma");
}

/////////////////////////////////////////////////////////////////////////////
// Metrics and layout

int CScanStatusBar::GetRowHeight(void)
{
	if (m_hWnd == NULL) m_dpi = 96;
	else m_dpi = SM_GetWindowDpi(m_hWnd);
	int h = MulDiv(SCANSTATUS_ROW_BASEH, m_dpi, 96);
	if (m_expanded) h *= 2;
	return h;
}

void CScanStatusBar::LayoutChildren(void)
{
	if (!m_created || m_hWnd == NULL) return;
	CRect rect;
	GetClientRect(&rect);
	if (rect.Width() <= 0 || rect.Height() <= 0) return;

	int rowH = MulDiv(SCANSTATUS_ROW_BASEH, m_dpi, 96);
	int barW = MulDiv(SCANSTATUS_BAR_BASEW, m_dpi, 96);

	m_progress.MoveWindow(2, (rowH - 14) / 2, barW, 14);

	CRect cancelRect(rect.right - MulDiv(70, m_dpi, 96) - 4,
		rowH + 3, rect.right - 4, rowH * 2 - 3);
	m_cancelButton.MoveWindow(&cancelRect);
}

void CScanStatusBar::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	LayoutChildren();
}

/////////////////////////////////////////////////////////////////////////////
// Painting

BOOL CScanStatusBar::OnEraseBkgnd(CDC *pDC)
{
	return(TRUE);	// OnPaint fills everything
}

void CScanStatusBar::OnPaint(void)
{
	CPaintDC dc(this);
	CRect rect;
	CDC mem;
	CBitmap bmp, *oldbmp;
	int rowH, barW, chevronH;

	GetClientRect(&rect);
	if (rect.Width() <= 0 || rect.Height() <= 0) return;

	mem.CreateCompatibleDC(&dc);
	bmp.CreateCompatibleBitmap(&dc, rect.Width(), rect.Height());
	oldbmp = mem.SelectObject(&bmp);

	FillBox(mem.m_hDC, ColorFlat, 0, 0, rect.Width(), rect.Height());
	DrawHLine(mem.m_hDC, ColorDark, 0, 0, rect.Width());

	rowH = MulDiv(SCANSTATUS_ROW_BASEH, m_dpi, 96);
	barW = MulDiv(SCANSTATUS_BAR_BASEW, m_dpi, 96);
	chevronH = MulDiv(6, m_dpi, 96);

	// --- Chevron, at the left of the text area ---
	int chevX = barW + MulDiv(10, m_dpi, 96);
	int chevY = rowH / 2;
	{
		POINT pts[3];
		if (m_expanded) {
			// Up-pointing triangle: the details are open.
			pts[0].x = chevX, pts[0].y = chevY + chevronH / 2;
			pts[1].x = chevX + chevronH, pts[1].y = chevY + chevronH / 2;
			pts[2].x = chevX + chevronH / 2, pts[2].y = chevY - chevronH / 2;
		} else {
			// Down-pointing triangle: the details are closed.
			pts[0].x = chevX, pts[0].y = chevY - chevronH / 2;
			pts[1].x = chevX + chevronH, pts[1].y = chevY - chevronH / 2;
			pts[2].x = chevX + chevronH / 2, pts[2].y = chevY + chevronH / 2;
		}
		CBrush brush;
		brush.CreateSolidBrush(GetSysColor(COLOR_WINDOWTEXT));
		CBrush *oldbrush = mem.SelectObject(&brush);
		mem.Polygon(pts, 3);
		mem.SelectObject(oldbrush);
	}

	// --- "Scanning" label and current path ---
	CFont *oldfont = mem.SelectObject(&m_labelFont);
	COLORREF oldtext = mem.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
	mem.SetBkMode(TRANSPARENT);

	int textX = chevX + chevronH + MulDiv(8, m_dpi, 96);
	int baseline = (rowH - mem.GetTextExtent(L"Ag").cy) / 2;
	mem.TextOut(textX, baseline, CurLang->scanning);
	int labelW = mem.GetTextExtent(CurLang->scanning).cx;
	mem.SelectObject(&m_textFont);
	mem.TextOut(textX + labelW + MulDiv(8, m_dpi, 96), baseline, L"\x00B7");
	int dotW = mem.GetTextExtent(L"\x00B7").cx;

	// The path fills the rest of the line, eliding at path separators.
	CRect pathRect(textX + labelW + dotW + MulDiv(8, m_dpi, 96),
		0, rect.Width() - MulDiv(6, m_dpi, 96), rowH);
	wchar_t pathBuffer[MAX_PATH + 40];
	{
		size_t cp = 0;
		for (; cp < MAX_PATH + 39 && m_currentPath[cp]; cp++)
			pathBuffer[cp] = m_currentPath[cp];
		pathBuffer[cp] = 0;
	}
	mem.DrawText(pathBuffer, -1, &pathRect,
		DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_PATH_ELLIPSIS
		| DT_MODIFYSTRING);
	mem.SetTextColor(oldtext);

	// --- Expanded second row: the counts ---
	if (m_expanded) {
		CString counts;
		counts.Format(L"%s %lu      %s %lu",
			CurLang->files_found, (unsigned long)m_files,
			CurLang->folders_found, (unsigned long)m_folders);
		mem.SelectObject(&m_textFont);
		mem.TextOut(barW + MulDiv(10, m_dpi, 96),
			rowH + (rowH - mem.GetTextExtent(counts).cy) / 2, counts);
	}

	mem.SelectObject(oldfont);
	dc.BitBlt(0, 0, rect.Width(), rect.Height(), &mem, 0, 0, SRCCOPY);
	mem.SelectObject(oldbmp);
}

BOOL CScanStatusBar::HitTestChevron(CPoint point)
{
	int rowH = MulDiv(SCANSTATUS_ROW_BASEH, m_dpi, 96);
	int barW = MulDiv(SCANSTATUS_BAR_BASEW, m_dpi, 96);
	int chevX = barW + MulDiv(10, m_dpi, 96);
	if (point.y < 0 || point.y >= rowH) return(FALSE);
	if (point.x < chevX || point.x > chevX + MulDiv(14, m_dpi, 96)) return(FALSE);
	return(TRUE);
}

void CScanStatusBar::OnLButtonDown(UINT nFlags, CPoint point)
{
	if (HitTestChevron(point)) {
		m_expanded = !m_expanded;
		m_cancelButton.ShowWindow(m_expanded ? SW_SHOW : SW_HIDE);
		LayoutChildren();
		NotifyParent();		// row height changes: the frame must re-layout
		Invalidate(FALSE);
	}
	CWnd::OnLButtonDown(nFlags, point);
}

void CScanStatusBar::OnCancelButton(void)
{
	cancelled = 1;
}

BOOL CScanStatusBar::OnWndMsg(UINT message, WPARAM wParam, LPARAM lParam, LRESULT *pResult)
{
	if (message == 0x02E0 /* WM_DPICHANGED */) {
		RecreateGdiObjects();
		LayoutChildren();
		Invalidate(FALSE);
	}
	return CWnd::OnWndMsg(message, wParam, lParam, pResult);
}

/////////////////////////////////////////////////////////////////////////////
// Scan lifecycle

BOOL CScanStatusBar::IsVisible(void)
{
	if (m_hWnd == NULL) return(FALSE);
	return ::IsWindowVisible(m_hWnd) ? TRUE : FALSE;
}

void CScanStatusBar::BeginScan(void)
{
	if (!m_created || m_hWnd == NULL) return;
	cancelled = 0;
	m_expanded = FALSE;
	m_currentPath[0] = 0;
	m_files = 0;
	m_folders = 0;
	m_progress.SetRange(0, 4096);
	m_progress.SetPos(0);
	m_cancelButton.ShowWindow(SW_HIDE);
	ShowWindow(SW_SHOW);
	NotifyParent();
	Invalidate(FALSE);
}

void CScanStatusBar::EndScan(void)
{
	if (!m_created || m_hWnd == NULL) return;
	ShowWindow(SW_HIDE);
	NotifyParent();
}

void CScanStatusBar::UpdateFromProgress(const ScanProgress &progress, ui64 usedspace)
{
	if (!m_created || m_hWnd == NULL) return;

	std::wstring displayPath = PathUtil::RemoveLongPathPrefix(progress.currentPath);
	{
		size_t cp = 0;
		for (; cp < MAX_PATH + 3 && cp < displayPath.size(); cp++)
			m_currentPath[cp] = displayPath[cp];
		m_currentPath[cp] = 0;
	}
	m_files = progress.numFiles;
	m_folders = progress.numFolders;

	int pos = 0;
	if (progress.isComplete) {
		pos = 4096;
	} else if (usedspace > 0 && progress.bytesScanned > 0) {
		double ratio = (double)progress.bytesScanned / (double)usedspace;
		if (ratio > 1.0) ratio = 1.0;
		if (ratio < 0.0) ratio = 0.0;
		// Perceptual power curve (ratio^1.5): large files early on must not
		// fill the bar before directory walking completes.
		double smoothed = pow(ratio, 1.5);
		pos = (int)(smoothed * 4096.0);
		if (pos > 4096) pos = 4096;
	}
	m_progress.SetPos(pos);
	Invalidate(FALSE);
}

void CScanStatusBar::NotifyParent(void)
{
	CWnd *parent = GetParent();
	if (parent != NULL) parent->SendMessage(WM_SCANSTATUS_CHANGED, 0, 0);
}
