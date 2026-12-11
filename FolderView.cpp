#include "stdafx.h"
#include "spacemonger.h"
#include "FolderView.h"
#include "AsyncScanEngine.h"
#include "MainFrm.h"
#include "CommandPolicy.h"
#include "TipWnd.h"
#include "PathUtil.h"
#include "Lang.h"
#include "UnicodeFontFallback.h"
#include "WinDpi.h"

static void MinimalRect(CDC *dc, const CRect &rect);

IMPLEMENT_DYNCREATE(CFolderView, CFreeView)

static COLORREF BoxColors[] = {
	PALETTERGB(0xFF, 0x7F, 0x7F),
	PALETTERGB(0xFF, 0xBF, 0x7F),
	PALETTERGB(0xFF, 0xFF, 0x00),
	PALETTERGB(0x7F, 0xFF, 0x7F),
	PALETTERGB(0x7F, 0xFF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xBF),
	PALETTERGB(0xFF, 0x7F, 0xFF),

	PALETTERGB(0xFF, 0xBF, 0xBF),
	PALETTERGB(0xFF, 0xDF, 0xBF),
	PALETTERGB(0xFF, 0xFF, 0xBF),
	PALETTERGB(0xBF, 0xFF, 0xBF),
	PALETTERGB(0xDF, 0xFF, 0xFF),
	PALETTERGB(0xDF, 0xDF, 0xFF),
	PALETTERGB(0xDF, 0xDF, 0xDF),
	PALETTERGB(0xFF, 0xBF, 0xFF),

	PALETTERGB(0xBF, 0x7F, 0x7F),
	PALETTERGB(0xBF, 0x9F, 0x5F),
	PALETTERGB(0xBF, 0xBF, 0x3F),
	PALETTERGB(0x7F, 0xBF, 0x7F),
	PALETTERGB(0x7F, 0xBF, 0xBF),
	PALETTERGB(0x9F, 0x9F, 0xFF),
	PALETTERGB(0x9F, 0x9F, 0x9F),
	PALETTERGB(0xBF, 0x7F, 0xBF),

	PALETTERGB(0x00, 0x00, 0x00),
	PALETTERGB(0xFF, 0xFF, 0xFF),
};

// These colors are used for specifically-chosen folder colors.
static COLORREF FixedColors[] = {
	PALETTERGB(0xFF, 0xFF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xBF),
	PALETTERGB(0x7F, 0x7F, 0x7F),

	PALETTERGB(0xFF, 0x7F, 0x7F),
	PALETTERGB(0xFF, 0xBF, 0x7F),
	PALETTERGB(0xFF, 0xFF, 0x00),
	PALETTERGB(0x7F, 0xFF, 0x7F),
	PALETTERGB(0x7F, 0xFF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xFF),
	PALETTERGB(0xFF, 0x7F, 0xFF),

	PALETTERGB(0xFF, 0xFF, 0xFF),
	PALETTERGB(0xFF, 0xFF, 0xFF),
	PALETTERGB(0xBF, 0xBF, 0xBF),

	PALETTERGB(0xFF, 0x9F, 0x9F),
	PALETTERGB(0xFF, 0xDF, 0xBF),
	PALETTERGB(0xFF, 0xFF, 0xBF),
	PALETTERGB(0xBF, 0xFF, 0xBF),
	PALETTERGB(0xDF, 0xFF, 0xFF),
	PALETTERGB(0xDF, 0xDF, 0xFF),
	PALETTERGB(0xFF, 0xBF, 0xFF),

	PALETTERGB(0xBF, 0xBF, 0xBF),
	PALETTERGB(0x7F, 0x7F, 0x7F),
	PALETTERGB(0x3F, 0x3F, 0x3F),

	PALETTERGB(0xBF, 0x7F, 0x7F),
	PALETTERGB(0xBF, 0x9F, 0x9F),
	PALETTERGB(0xBF, 0xBF, 0x3F),
	PALETTERGB(0x7F, 0xBF, 0x7F),
	PALETTERGB(0x7F, 0xBF, 0xBF),
	PALETTERGB(0x9F, 0x9F, 0xFF),
	PALETTERGB(0xBF, 0x7F, 0xBF),
};

// Left toolbar strip buttons (original 2.1 layout).
enum {
	BARB_CURSOR = 0, BARB_ZOOMREGION, BARB_HAND, BARB_ZOOMFULL, BARB_ZOOMIN,
	BARB_ZOOMOUT, BARB_SEARCH, BARB_GRID, BARB_REFRESH, BARB_UP, BARB_DOWN,
	BARB_SEP1, BARB_UNSCANNED, BARB_FREE, BARB_SEP2,
	BARB_MAP_FIRST,		// Physical, Logical, Union, Log, Folder
	BARB_COUNT = BARB_MAP_FIRST + 5,
};
#define BARB_MAP_COUNT 5

// Strip button order for the five map modes -> TreemapSizeMode values.
static const int BarMapModes[BARB_MAP_COUNT] = {
	SIZEMODE_PHYSICAL, SIZEMODE_LOGICAL, SIZEMODE_UNION, SIZEMODE_LOG, SIZEMODE_FOLDER,
};

CFolderView::CFolderView()
{
	rootfolder = NULL;
	selected = NULL;
	zoomlevel = 0;
	showfreespace = 1;
	lastcur = NULL;
	m_nameTipFontChoice = NULL;
	m_zoomNavigating = FALSE;
	m_toolmode = 0;
	m_dragging = FALSE;
	m_barTipShown = FALSE;
	mapmode = theApp.m_settings.mapmode;
	showunscanned = theApp.m_settings.showunscanned;
}

CFolderView::~CFolderView()
{
	m_layoutNodes.clear();
	for (size_t i = 0; i < m_unicodeFonts.size(); ++i)
		if (m_unicodeFonts[i] != NULL) ::DeleteObject(m_unicodeFonts[i]);
}

BEGIN_MESSAGE_MAP(CFolderView, CFreeView)
	//{{AFX_MSG_MAP(CFolderView)
	ON_WM_SIZE()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_CAPTURECHANGED()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_RBUTTONUP()
	ON_WM_CREATE()
	ON_WM_DESTROY()
	ON_WM_MOUSEMOVE()
	ON_WM_ERASEBKGND()
	ON_WM_PAINT()
	//}}AFX_MSG_MAP
	ON_UPDATE_COMMAND_UI_RANGE(100, 41000, OnIgnoreUpdate)
END_MESSAGE_MAP()

static UINT GetWindowDpi(HWND hwnd)
{
	return SM_GetWindowDpi(hwnd);
}

void CFolderView::RecreateFonts(void)
{
	if (minifont.m_hObject != NULL) minifont.DeleteObject();
	for (size_t i = 0; i < m_unicodeFonts.size(); ++i)
		if (m_unicodeFonts[i] != NULL) ::DeleteObject(m_unicodeFonts[i]);
	m_unicodeFonts.clear();

	minifont.CreateFont(-9, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET,
		OUT_RASTER_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
		VARIABLE_PITCH|FF_SWISS, L"Small Fonts");

	// Keep the classic bitmap face as the first choice. Check Unicode-capable
	// system families against each name before using them as a fallback.
	m_unicodeFonts = SM_CreateUnicodeFallbackFonts(-9);

	if (::IsWindow(m_nametipwnd.m_hWnd)) {
		m_nameTipFontChoice = NULL;
		SetNameTipFont((HFONT)minifont.GetSafeHandle());
	}
}

void CFolderView::SetNameTipFont(HFONT font)
{
	if (!::IsWindow(m_nametipwnd.m_hWnd) || font == NULL || font == m_nameTipFontChoice)
		return;
	LOGFONTW logfont;
	if (::GetObjectW(font, sizeof(logfont), &logfont) != sizeof(logfont)) return;
	HFONT ownedFont = ::CreateFontIndirectW(&logfont);
	if (ownedFont == NULL) return;
	::SendMessageW(m_nametipwnd.m_hWnd, WM_SETFONT, (WPARAM)ownedFont, TRUE);
	m_nameTipFontChoice = font;
}

BOOL CFolderView::OnWndMsg(UINT message, WPARAM wParam, LPARAM lParam, LRESULT *pResult)
{
	if (message == 0x02E0 /* WM_DPICHANGED */) {
		RecreateFonts();
		Invalidate();
		if (pResult != NULL) *pResult = 0;
		return TRUE;
	}

	// Plain H hides the selected entry, handled right here -- the same
	// direct-call pattern the left toolbar's Free Space button uses
	// (HandleBarButton -> ShowFreeSpace).  The accelerator-table path
	// (TranslateAccelerator -> ID_FILE_HIDE) only works when the message
	// routing is intact; during a scan the view's own pump may never hand
	// the key to the command handler, so the view consumes the key itself
	// like the original 2.1's view WndProc key table did.  When the
	// accelerator DOES fire it consumes the keydown, so this runs at most
	// once per keypress; HideSelection is idempotent either way.
	if (message == WM_KEYDOWN && wParam == 'H'
		&& (GetKeyState(VK_CONTROL) >= 0) && (GetKeyState(VK_MENU) >= 0)
		&& selected != NULL) {
		HideSelection();
		if (pResult != NULL) *pResult = 0;
		return TRUE;
	}

	if (::IsWindow(m_infotipwnd.m_hWnd)) {
		MSG msg;
		msg.message = message;
		msg.wParam = wParam;
		msg.lParam = lParam;
		msg.hwnd = m_hWnd;
		m_infotipwnd.ReflectMessage(&msg);
	}
	if (::IsWindow(m_nametipwnd.m_hWnd)) {
		MSG msg;
		msg.message = message;
		msg.wParam = wParam;
		msg.lParam = lParam;
		msg.hwnd = m_hWnd;
		m_nametipwnd.ReflectMessage(&msg);
	}
	if (::IsWindow(m_bartip.m_hWnd)) {
		MSG msg;
		msg.message = message;
		msg.wParam = wParam;
		msg.lParam = lParam;
		msg.hwnd = m_hWnd;
		m_bartip.ReflectMessage(&msg);
	}
	return CFreeView::OnWndMsg(message, wParam, lParam, pResult);
}

int CFolderView::OnCreate(LPCREATESTRUCT lpCreateStruct) 
{
	if (CFreeView::OnCreate(lpCreateStruct) == -1)
		return -1;
	if (!m_infotipwnd.CreateEz(this, 64, 64)) return -1;
	if (!m_nametipwnd.CreateEz(this, 64, 64)) return -1;
	if (!m_bartip.CreateEz(this, 64, 64)) return -1;
	
	int i;
	LOGPALETTE *logpalette = (LOGPALETTE *)malloc(sizeof(LOGPALETTE) + 26 * sizeof(PALETTEENTRY));
	logpalette->palVersion = 0x300;
	logpalette->palNumEntries = 26;
	for (i = 0; i < 26; i++) {
		logpalette->palPalEntry[i].peFlags = 0;
		logpalette->palPalEntry[i].peRed = GetRValue(BoxColors[i]);
		logpalette->palPalEntry[i].peGreen = GetGValue(BoxColors[i]);
		logpalette->palPalEntry[i].peBlue = GetBValue(BoxColors[i]);
	}
	m_palette.CreatePalette(logpalette);
	free(logpalette);

	black.CreateSolidBrush(RGB(0x00, 0x00, 0x00));
	white.CreateSolidBrush(RGB(0xFF, 0xFF, 0xFF));

	RecreateFonts();

	m_infotipwnd.SetAutoShow(1);
	m_infotipwnd.SetAutoPos(1);
	m_infotipwnd.SetShowDelay(theApp.m_settings.infotip_delay);
	m_infotipwnd.EnableWindow(0);

	m_nametipwnd.SetAutoShow(1);
	m_nametipwnd.SetShowDelay(theApp.m_settings.nametip_delay);
	m_nametipwnd.SetVPadding(0);
	m_nametipwnd.SetHPadding(1);
	m_nametipwnd.EnableWindow(0);

	// The strip-button tip only appears through the autoshow timer machinery;
	// without SetAutoShow it never shows at all.  It follows the infotip
	// delay, like the original 2.1's toolbar tooltips.
	m_bartip.SetAutoShow(1);
	m_bartip.SetShowDelay(theApp.m_settings.infotip_delay);
	m_bartip.EnableWindow(0);

	return 0;
}

void CFolderView::OnDestroy() 
{
	m_palette.DeleteObject();
	black.DeleteObject();
	white.DeleteObject();
	minifont.DeleteObject();

	m_infotipwnd.DestroyWindow();
	m_nametipwnd.DestroyWindow();

	CFreeView::OnDestroy();
}

// True while CFolderTree::LoadTree is running. Live-scan layout nodes point
// into the engine's internal tree, so interactions that assume the document
// tree must be refused while a scan is in flight.
static BOOL ScanInProgress(void)
{
	CFolderTree *ft = (CFolderTree *)theApp.m_document;
	return ft != NULL && ft->m_scanning;
}

const TreemapNode *CFolderView::GetDisplayFolderFromPoint(const CPoint &point)
{
	return TreemapEngine::HitTestItem(m_layoutNodes, point.x, point.y);
}

const TreemapNode *CFolderView::GetContainerDisplayFolderFromPoint(const CPoint &point)
{
	return TreemapEngine::HitTestContainer(m_layoutNodes, point.x, point.y);
}

void CFolderView::HighlightPathAtPoint(const CPoint &point)
{
	BOOL changed = FALSE;

	for (auto &cur : m_layoutNodes) {
		if (cur.name != NULL && !cur.IsSpecial()) {
			BOOL inside = point.x > cur.x && point.y > cur.y
				&& point.x < cur.x + cur.w && point.y < cur.y + cur.h;
			if (inside && !(cur.flags & TREEMAP_FLAG_HOVER)) {
				cur.flags |= TREEMAP_FLAG_HOVER;
				changed = TRUE;
			}
			else if (!inside && (cur.flags & TREEMAP_FLAG_HOVER)) {
				cur.flags &= ~TREEMAP_FLAG_HOVER;
				changed = TRUE;
			}
		}
	}

	// Nodes can't be redrawn in isolation: a folder's minimal draw clears its
	// interior, erasing every descendant already on screen. Repaint through
	// the double-buffered OnPaint instead. Hover only changes pixels when
	// rollover boxes are enabled, so skip the repaint otherwise.
	if (changed && theApp.m_settings.rollover_box) {
		InvalidateRect(NULL, FALSE);
		UpdateWindow();
	}
}

void CFolderView::OnLButtonDown(UINT flags, CPoint point)
{
	// The toolbar strip consumes clicks in its band.
	if (point.x < GetBarWidth()) {
		int btn;
		if (HitTestBarButton(point, &btn)) HandleBarButton(btn);
		return;
	}

	// Zoom-to-region tool: start a rubber band over a folder.
	if (m_toolmode == 1) {
		SetCapture();
		m_dragging = TRUE;
		m_dragStart = m_dragLast = point;
		return;
	}

	const TreemapNode *cur = GetDisplayFolderFromPoint(point);
	SelectFolder(cur);
}

void CFolderView::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (m_dragging) {
		ReleaseCapture();
		m_dragging = FALSE;

		// Erase the rubber band.
		CDC *dc = GetDC();
		CRect band(m_dragStart, m_dragLast);
		band.NormalizeRect();
		MinimalRectOn(dc, band);
		ReleaseDC(dc);

		CRect selRect(m_dragStart, point);
		selRect.NormalizeRect();
		if (selRect.Width() > 4 && selRect.Height() > 4) {
			CPoint center((selRect.left + selRect.right) / 2,
				(selRect.top + selRect.bottom) / 2);
			const TreemapNode *node = GetDisplayFolderFromPoint(center);
			if (node != NULL && node->IsFolder() && node->source != NULL
				&& node->index != (ui32)-1
				&& node->source->children[node->index] != NULL)
				ZoomToFolder(node->source->children[node->index]);
		}
		return;
	}
	CWnd::OnLButtonUp(nFlags, point);
}

void CFolderView::OnCaptureChanged(CWnd *pWndLast)
{
	m_dragging = FALSE;
	CWnd::OnCaptureChanged(pWndLast);
}

void CFolderView::OnMouseMove(UINT nFlags, CPoint point)
{
	// Zoom-region rubber band (runs while a button is held down).
	if (m_dragging) {
		CDC *dc = GetDC();
		CRect old(m_dragStart, m_dragLast); old.NormalizeRect();
		CRect cur(m_dragStart, point); cur.NormalizeRect();
		MinimalRectOn(dc, old);
		MinimalRectOn(dc, cur);
		ReleaseDC(dc);
		m_dragLast = point;
		return;
	}

	// Toolbar strip hover: show the button's tooltip.
	if (point.x < GetBarWidth()) {
		int btn;
		if (HitTestBarButton(point, &btn))
			SetupBarTip(btn, point);
		return;
	}

	if (m_barTipShown) {
		m_bartip.EnableWindow(0);
		m_barTipShown = FALSE;
	}

	const TreemapNode *cur = GetDisplayFolderFromPoint(point);

	if (cur != lastcur) {
		HighlightPathAtPoint(point);
		if (theApp.m_settings.show_info_tips)
			SetupInfoTip(cur);
		if (theApp.m_settings.show_name_tips)
			SetupNameTip(cur);
		lastcur = cur;
	}
}

void CFolderView::OnLButtonDblClk(UINT flags, CPoint point)
{
	if (point.x < GetBarWidth()) return;

	const TreemapNode *cur = GetDisplayFolderFromPoint(point);
	if (cur != NULL) {
		if (cur->flags & TREEMAP_FLAG_FOLDER)
			ZoomIn(cur);
		else {
			CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
			app->OnFileRun();
		}
	}
}

static void PrintFileSize(CString &string, ui64 size)
{
	CString sizestring;
	ui32 displayfull, displayfractional;
	const wchar_t *displaytype;

	if (size < (ui64)(1024)) {
		displayfull = (ui32)size;
		displayfractional = 0;
		displaytype = CurLang->bytes;
	}
	else if (size < (ui64)(1024*1024)) {
		displayfull = (ui32)(size / (ui64)(1024));
		displayfractional = (ui32)(10 * (size % (ui64)(1024)) / (ui64)(1024));
		displaytype = CurLang->kb;
	}
	else if (size < (ui64)(1024*1024*1024)) {
		displayfull = (ui32)(size / (ui64)(1024*1024));
		displayfractional = (ui32)(10 * (size % (ui64)(1024*1024)) / (ui64)(1024*1024));
		displaytype = CurLang->mb;
	}
	else {
		displayfull = (ui32)(size / (ui64)(1024*1024*1024));
		displayfractional = (ui32)(10 * (size % (ui64)(1024*1024*1024)) / (ui64)(1024*1024*1024));
		displaytype = CurLang->gb;
	}
	sizestring.Format(CurLang->size_format, displayfull, displayfractional, displaytype);
	string += sizestring;
}

// The original 2.1 labels file blocks with the exact byte count ("60,721
// bytes"), unlike its folder headers, which use the Kb/Mb/Gb form above.
static void PrintExactBytes(CString &string, ui64 size)
{
	wchar_t digits[64];
	int n = 0, group = 0;
	do {
		if (++group == 4) {
			digits[n++] = (wchar_t)(unsigned char)CurLang->digitcomma;
			group = 1;
		}
		digits[n++] = (wchar_t)(L'0' + (int)(size % 10));
		size /= 10;
	} while (size != 0 && n < 60);
	wchar_t ordered[64];
	for (int i = 0; i < n; ++i) ordered[i] = digits[n - 1 - i];
	ordered[n] = 0;
	string += ordered;
	string += L" ";
	string += CurLang->bytes;
}

static void PrintDate(CString &string, ui64 time)
{
	if (time == 0) return;

	FILETIME ft;
	ft.dwLowDateTime = (DWORD)time;
	ft.dwHighDateTime = (DWORD)(time >> 32);

	FILETIME lft;
	FileTimeToLocalFileTime(&ft, &lft);

	SYSTEMTIME st;
	FileTimeToSystemTime(&lft, &st);

	wchar_t date[64], timebuf[64];
	GetDateFormatW(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, date, _countof(date));
	GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &st, NULL, timebuf, _countof(timebuf));

	string += date;
	string += L" ";
	string += timebuf;
}

void CFolderView::SetupInfoTip(const TreemapNode *cur)
{
	m_infotipwnd.EnableWindow(0);

	if (cur == NULL || cur->name == NULL || cur->IsSpecial())
		return;

	std::wstring widePath = BuildItemPathW(cur);
	std::wstring path = BuildContainerPathW(cur);
	CString string;

	WIN32_FILE_ATTRIBUTE_DATA info;
	memset(&info, 0, sizeof(info));
	GetFileAttributesExW(widePath.c_str(), GetFileExInfoStandard, &info);

	if (theApp.m_settings.infotip_flags & TIP_PATH)
		string += path.c_str();
	if (theApp.m_settings.infotip_flags & TIP_NAME)
		string += cur->source->names[cur->index];
	if (theApp.m_settings.infotip_flags & (TIP_NAME|TIP_PATH))
		string += '\n';
	if (theApp.m_settings.infotip_flags & TIP_SIZE)
		PrintFileSize(string, cur->source->sizes[cur->index]);
	if (theApp.m_settings.infotip_flags & TIP_ATTRIB) {
		if ((theApp.m_settings.infotip_flags & TIP_SIZE)
			&& info.dwFileAttributes != 0) string += L"  /  ";
		if (info.dwFileAttributes & FILE_ATTRIBUTE_ARCHIVE)			string += L" ", string += CurLang->attribnames[0];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_COMPRESSED)		string += L" ", string += CurLang->attribnames[1];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)		string += L" ", string += CurLang->attribnames[2];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_ENCRYPTED)		string += L" ", string += CurLang->attribnames[3];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)			string += L" ", string += CurLang->attribnames[4];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_OFFLINE)			string += L" ", string += CurLang->attribnames[5];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_READONLY)		string += L" ", string += CurLang->attribnames[6];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)	string += L" ", string += CurLang->attribnames[7];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_SPARSE_FILE)		string += L" ", string += CurLang->attribnames[8];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)			string += L" ", string += CurLang->attribnames[9];
		if (info.dwFileAttributes & FILE_ATTRIBUTE_TEMPORARY)		string += L" ", string += CurLang->attribnames[10];
	}
	if (theApp.m_settings.infotip_flags & (TIP_ATTRIB|TIP_SIZE))
		string += '\n';
	if (theApp.m_settings.infotip_flags & TIP_DATE) {
		PrintDate(string, cur->source->times[cur->index]);
		string += '\n';
	}
	if (theApp.m_settings.infotip_flags & TIP_ICON) {
		SHFILEINFOW fileinfo;
		memset(&fileinfo, 0, sizeof(SHFILEINFOW));
		SHGetFileInfoW(widePath.c_str(), 0,
			&fileinfo, sizeof(SHFILEINFOW), SHGFI_DISPLAYNAME|SHGFI_ICON);
		m_infotipwnd.SetIcon(fileinfo.hIcon, 1);
		m_infotipwnd.SetIconPos(TW_LEFT);
	}

	m_infotipwnd.SetWindowText(string);
	m_infotipwnd.AutoSize();
	m_infotipwnd.EnableWindow(1);
	m_infotipwnd.RedrawWindow();
}

void CFolderView::SetupNameTip(const TreemapNode *cur)
{
	m_nametipwnd.EnableWindow(0);

	if (cur == NULL || cur->name == NULL || cur->IsSpecial()) return;

	CDC *pDC = GetDC();
	int len = (int)wcslen(cur->name);
	HFONT nameFont = SM_SelectFontForText(pDC->GetSafeHdc(),
		(HFONT)minifont.GetSafeHandle(), m_unicodeFonts, cur->name, len);
	pDC->SelectObject(nameFont);
	SetNameTipFont(nameFont);
	pDC->SetBkMode(TRANSPARENT);
	pDC->SetTextAlign(TA_LEFT | TA_TOP | TA_NOUPDATECP);
	pDC->SelectPalette(&m_palette, 0);

	int tx, ty, failed = 0;
	CSize size;
	::GetTextExtentPoint32W(pDC->GetSafeHdc(), cur->name, len, &size);
	int x = cur->x, y = cur->y, w = cur->w + 1, h = cur->h + 1;
	if (size.cx > w - 2) tx = x + 2;
	else if (cur->flags & 1) tx = x + 2, failed++;
	else tx = x + (w - size.cx) / 2, failed++;
	if (size.cy > h - 2) ty = y + 1;
	else if (cur->flags & 1) ty = y + 1, failed++;
	else ty = y + (h - size.cy) / 2, failed++;
	if (failed == 2) {
		ReleaseDC(pDC);
		return;
	}

	if (!(cur->flags & 1) && h >= 36 && w >= 48)
		ty -= 12;

	if (selected == cur) {
		m_nametipwnd.SetBgColor(RGB(0,0,0));
		m_nametipwnd.SetTextColor(RGB(255,255,255));
	}
	else if (cur->flags & 4) {
		m_nametipwnd.SetBgColor(BoxColors[(cur->depth & 7) + 8]);
		m_nametipwnd.SetTextColor(RGB(0,0,0));
	}
	else {
		m_nametipwnd.SetBgColor(BoxColors[cur->depth & 7]);
		m_nametipwnd.SetTextColor(RGB(0,0,0));
	}
	::SetWindowTextW(m_nametipwnd.m_hWnd, cur->name);
	m_nametipwnd.AutoSize();
	m_nametipwnd.MoveWindow(this, tx-2, ty-1);
	m_nametipwnd.PushOnScreen();

	ReleaseDC(pDC);
	m_nametipwnd.EnableWindow(1);
	m_nametipwnd.RedrawWindow();
}

static void AddMenuEntry(HMENU menu, UINT cmd = 0, const wchar_t *string = NULL,
	BOOL checked = 0, BOOL disabled = 0, BOOL bold = 0)
{
	MENUITEMINFO mii;
	mii.cbSize = sizeof(MENUITEMINFO);
	mii.fMask = MIIM_CHECKMARKS|MIIM_ID|MIIM_STATE|MIIM_TYPE;
	mii.fType = ((string != NULL) ? MFT_STRING : MFT_SEPARATOR);
	mii.fState = 0;
	if (bold) mii.fState |= MFS_DEFAULT;
	if (checked) mii.fState |= MFS_CHECKED;
	if (disabled) mii.fState |= MFS_GRAYED|MFS_DISABLED;
	mii.wID = cmd;
	mii.hSubMenu = NULL;
	mii.hbmpChecked = NULL;
	mii.hbmpUnchecked = NULL;
	mii.dwTypeData = (wchar_t *)string;
	if (string != NULL) mii.cch = (UINT)wcslen(string);
	else mii.cch = 0;

	::InsertMenuItem(menu, GetMenuItemCount(menu), TRUE, &mii);
}

void CFolderView::OnRButtonUp(UINT flags, CPoint point)
{
	if (point.x < GetBarWidth()) return;

	const TreemapNode *cur = GetDisplayFolderFromPoint(point);
	SelectFolder(cur);
	ClientToScreen(&point);

	bool showinfo = m_infotipwnd.IsWindowEnabled();
	bool showname = m_nametipwnd.IsWindowEnabled();
	m_infotipwnd.EnableWindow(0);
	m_nametipwnd.EnableWindow(0);

	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	CFolderTree *ft = (CFolderTree *)theApp.m_document;
	BOOL scanActive = (ft == NULL || ft->GetRoot() == NULL);
	BOOL liveNode = (cur != NULL && cur->source == NULL);
	BOOL special = (cur != NULL && cur->IsSpecial());
	BOOL noTarget = (cur == NULL || liveNode || special);
	BOOL isFolder = (cur != NULL && (cur->flags & 1) != 0);
	BOOL isFile = (cur != NULL && (cur->flags & 1) == 0 && !special);

	// The menu mirrors the original 2.1 layout; our drive commands stay at
	// the bottom.  During a scan most tree operations are grayed (workers
	// keep mutating the tree), but the menu itself stays usable.
	HMENU menu = ::CreatePopupMenu();
	::AddMenuEntry(menu, ID_VIEW_ZOOM_FULL, CurLang->zoomfull, 0,
		scanActive || noTarget, 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_REFRESH, CurLang->rescandrive, 0,
		scanActive, 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_VIEW_ZOOMCONTAINER, CurLang->zoomcontainer, 0,
		noTarget || scanActive, 0);
	::AddMenuEntry(menu, ID_VIEW_ZOOM_BACK, CurLang->zoomback, 0,
		!HasZoomBack(), 0);
	::AddMenuEntry(menu, ID_VIEW_ZOOM_FORWARD, CurLang->zoomforward, 0,
		!HasZoomForward(), 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_RUN, CurLang->run, 0,
		noTarget || isFolder, (cur != NULL) && isFile);
	::AddMenuEntry(menu, ID_FILE_OPENCONTAINER, CurLang->opencontainer, 0,
		noTarget || scanActive, 0);
	::AddMenuEntry(menu, ID_FILE_OPENNOTEPAD, CurLang->opennotepad, 0,
		noTarget || scanActive || isFolder, 0);
	::AddMenuEntry(menu, ID_FILE_HIDE, CurLang->hide, 0,
		noTarget, 0);
	::AddMenuEntry(menu, ID_FILE_COPYMOVE, CurLang->copymove, 0,
		noTarget || scanActive
		|| !SM_CanDeleteSelection(app->m_settings.disable_delete, cur != NULL), 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_DELETE, CurLang->del, 0,
		scanActive
		|| !SM_CanDeleteSelection(app->m_settings.disable_delete, cur != NULL), 0);
	::AddMenuEntry(menu, ID_FILE_HARDDELETE, CurLang->deleteperm, 0,
		scanActive
		|| !SM_CanDeleteSelection(app->m_settings.disable_delete, cur != NULL), 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_SCANFOLDER, CurLang->scanfolder, 0,
		noTarget || scanActive || !isFolder, 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_COPYNAMES, CurLang->copynames, 0,
		cur == NULL, 0);
	::AddMenuEntry(menu, ID_FILE_PROPERTIES, CurLang->properties, 0,
		noTarget || scanActive, 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_OPEN, CurLang->opendrive, 0, 0, 0);
	::AddMenuEntry(menu, ID_FILE_MAPDRIVE, CurLang->mapdrive, 0, 0, 0);
	::AddMenuEntry(menu, ID_FILE_DISCONNECTDRIVE, CurLang->disconnectdrive, 0, 0, 0);
	::AddMenuEntry(menu, ID_VIEW_FREE, CurLang->showfreespace, showfreespace, 0, 0);
	::AddMenuEntry(menu);
	::AddMenuEntry(menu, ID_FILE_SAVESNAPSHOT, CurLang->savesnapshot, 0,
		scanActive || (ft != NULL && ft->m_scanning), 0);
	::AddMenuEntry(menu, ID_FILE_OPENSNAPSHOT, CurLang->opensnapshot, 0,
		ft != NULL && ft->m_scanning, 0);
	::TrackPopupMenuEx(menu, TPM_LEFTALIGN|TPM_LEFTBUTTON|TPM_RIGHTBUTTON,
		point.x, point.y, theApp.m_mainframe->m_hWnd, NULL);
	::DestroyMenu(menu);

	if (showname) m_nametipwnd.EnableWindow(1);
	if (showinfo) m_infotipwnd.EnableWindow(1);
}

void CFolderView::SelectFolder(const TreemapNode *cur)
{
	if (cur == selected) return;

	selected = cur;

	// See HighlightPathAtPoint: nodes can't be redrawn in isolation.
	InvalidateRect(NULL, FALSE);
	UpdateWindow();
	UpdateTitleBar();
}

static CString GetSizeString(ui64 size, ui64 totalspace, BOOL percent)
{
	CString result;

	if (totalspace == 0) totalspace = (ui64)(-1);

	if (percent) {
		size = (size * (ui64)1000) / totalspace;
		result.Format(CurLang->percent_format, (ui32)size / 10, (ui32)size % 10);
	}
	else {
		ui32 displayfull, displayfractional;
		const wchar_t *displaytype;

		if (size < (ui64)(1024)) {
			displayfull = (ui32)size;
			displayfractional = 0;
			displaytype = CurLang->bytes;
		}
		else if (size < (ui64)(1024*1024)) {
			displayfull = (ui32)(size / (ui64)(1024));
			displayfractional = (ui32)(10 * (size % (ui64)(1024)) / (ui64)(1024));
			displaytype = CurLang->kb;
		}
		else if (size < (ui64)(1024*1024*1024)) {
			displayfull = (ui32)(size / (ui64)(1024*1024));
			displayfractional = (ui32)(10 * (size % (ui64)(1024*1024)) / (ui64)(1024*1024));
			displaytype = CurLang->mb;
		}
		else {
			displayfull = (ui32)(size / (ui64)(1024*1024*1024));
			displayfractional = (ui32)(10 * (size % (ui64)(1024*1024*1024)) / (ui64)(1024*1024*1024));
			displaytype = CurLang->gb;
		}
		result.Format(CurLang->size_format, displayfull, displayfractional, displaytype);
	}

	return result;
}

void CFolderView::UpdateTitleBar(void)
{
	CMainFrame *mainfrm = (CMainFrame *)GetTopLevelFrame();
	if (mainfrm == NULL) return;

	mainfrm->m_toolbar.UpdateButtonsForView(this);

	// During a scan the document is detached from this view, but the app's
	// document still carries the scan root path and volume sizes.
	CFolderTree *ft = (CFolderTree *)GetDocument();
	if (ft == NULL) ft = (CFolderTree *)theApp.m_document;
	if (ft == NULL || (rootfolder == NULL && selected == NULL)) {
		mainfrm->SetWindowText(L"SpaceMonger");
		return;
	}

	CString title = L"";
	ui64 size = 0;

	if (selected != NULL && selected->source != NULL && selected->name != NULL) {
		title += ft->m_path;
		BuildTitleReverse(selected->source, title);
		title += selected->source->names[selected->index];
		size = selected->source->sizes[selected->index];
		title += L"  -  " + GetSizeString(size, ft->totalspace, 1)
			+ L"  -  " + GetSizeString(size, ft->totalspace, 0) + L"  -  ";
	}
	else if (rootfolder != NULL) {
		title += ft->m_path;
		BuildTitleReverse(rootfolder, title);
		if (rootfolder->parent == NULL) size = ft->totalspace; // Kludge
		else size = rootfolder->SizeTotal();
		title += L"  -  " + GetSizeString(size, ft->totalspace, 0)
			+ L" " + CurLang->total + L"  -  " + GetSizeString(ft->freespace, ft->freespace, 0)
			+ L" " + CurLang->free + L"  -  ";
	}

	title += L"SpaceMonger";
	if (theApp.m_emergency) title += CurLang->emergency_title_suffix;

	mainfrm->SetWindowText(title);
}	

void CFolderView::BuildTitleReverse(CFolder *folder, CString &string)
{
	if (folder == NULL) return;
	if (folder->parent != NULL)
		BuildTitleReverse(folder->parent, string);
	if (folder->parent == NULL) return;

	string += folder->parent->names[folder->parentindex];
	string += L"\\";
}

void CFolderView::BuildTitleReverseW(CFolder *folder, std::wstring& string)
{
	if (folder == NULL) return;
	if (folder->parent != NULL)
		BuildTitleReverseW(folder->parent, string);
	if (folder->parent == NULL) return;

	PathUtil::AppendComponent(string, folder->parent->names[folder->parentindex]);
	if (!string.empty() && string.back() != L'\\')
		string += L'\\';
}

std::wstring CFolderView::BuildContainerPathW(const TreemapNode *folder)
{
	// During a scan the view's document is detached; the app's document
	// still knows the scan root path.
	CFolderTree *tree = (CFolderTree *)GetDocument();
	if (tree == NULL) tree = (CFolderTree *)theApp.m_document;
	std::wstring relativePath;

	if (folder != NULL)
		BuildTitleReverseW(folder->source, relativePath);

	return PathUtil::BuildWidePath(tree == NULL ? L"" : tree->m_path, relativePath, NULL);
}

std::wstring CFolderView::BuildItemPathW(const TreemapNode *folder)
{
	// During a scan the view's document is detached; the app's document
	// still knows the scan root path.
	CFolderTree *tree = (CFolderTree *)GetDocument();
	if (tree == NULL) tree = (CFolderTree *)theApp.m_document;
	std::wstring relativePath;
	const wchar_t *leafName = NULL;

	if (folder != NULL) {
		BuildTitleReverseW(folder->source, relativePath);
		if (folder->source != NULL && folder->index != (ui32)-1)
			leafName = folder->source->names[folder->index];
	}

	return PathUtil::BuildWidePath(tree == NULL ? L"" : tree->m_path, relativePath, leafName);
}

/////////////////////////////////////////////////////////////////////////////
//  Left toolbar strip (original 2.1): painted inside the view, laid out by
//  config.offsetX.  Buttons are hit-tested by the mouse handlers below.

int CFolderView::GetBarWidth(void)
{
	return MulDiv(26, SM_GetWindowDpi(m_hWnd), 96);
}

// Returns the button rect for one strip button (separators skip space).
static CRect BarButtonRect(int btn, int barW, int dpi, int viewHeight)
{
	int btnH = barW - 2;
	int sepH = MulDiv(10, dpi, 96);
	int y = 2;

	for (int b = 0; b < BARB_COUNT; b++) {
		if (b == BARB_SEP1 || b == BARB_SEP2) { y += sepH; continue; }
		if (b == btn) return CRect(1, y + 1, barW - 2, y + 1 + btnH - 2);
		y += btnH;
	}
	return CRect(0, 0, 0, 0);
}

// Strip buttons whose artwork exists in the top toolbar bitmap reuse that
// artwork instead of a hand-drawn glyph.  The TOOLBAR resource declares
// 44x15 buttons (icon + label per cell); the icon occupies the left part of
// each cell, so only that slice is blitted into the square strip button.
static const int ToolbarCellW = 44;
static const int ToolbarCellH = 15;

struct ToolbarIconSlice {
	int cell;		// toolbar image index (separators consume no image)
	int left;		// icon offset inside the cell
	int width;		// icon width
};

// Toolbar cells: 0 Open, 1 Reload, 2 Zoom Full, 3 Zoom In, 4 Zoom Out,
// 5 Free Space, 6 Run or Open, 7 Delete, 8 Setup, 9 About.
static BOOL GetToolbarIconSlice(int btn, ToolbarIconSlice *slice)
{
	switch (btn) {
	case BARB_REFRESH:	*slice = { 1, 0, 11 }; return TRUE;
	case BARB_ZOOMFULL:	*slice = { 2, 2, 11 }; return TRUE;
	case BARB_ZOOMIN:	*slice = { 3, 2, 11 }; return TRUE;
	case BARB_ZOOMOUT:	*slice = { 4, 2, 11 }; return TRUE;
	case BARB_FREE:		*slice = { 5, 1, 13 }; return TRUE;
	default: return FALSE;
	}
}

// Cached copy of the current language's toolbar bitmap, reloaded when the
// language switches the resource.
static HBITMAP GetToolbarBitmap(void)
{
	static HBITMAP bitmap = NULL;
	static int loadedId = 0;

	if (bitmap != NULL && loadedId == CurLang->toolbar_bitmap_id) return bitmap;
	if (bitmap != NULL) {
		::DeleteObject(bitmap);
		bitmap = NULL;
	}
	bitmap = (HBITMAP)::LoadImage(AfxGetInstanceHandle(),
		MAKEINTRESOURCE(CurLang->toolbar_bitmap_id), IMAGE_BITMAP, 0, 0,
		LR_CREATEDIBSECTION);
	loadedId = (bitmap != NULL) ? CurLang->toolbar_bitmap_id : 0;
	return bitmap;
}

// Draws the toolbar icon for a strip button, scaled with the button's DPI.
// Returns FALSE when the button has no toolbar counterpart.
static BOOL DrawToolbarIcon(HDC dc, int btn, const CRect &rc, int dpi)
{
	ToolbarIconSlice slice;
	if (!GetToolbarIconSlice(btn, &slice)) return FALSE;
	HBITMAP bitmap = GetToolbarBitmap();
	if (bitmap == NULL) return FALSE;

	int dstW = MulDiv(slice.width, dpi, 96);
	int dstH = MulDiv(ToolbarCellH, dpi, 96);
	if (dstW <= 0 || dstH <= 0) return FALSE;

	HDC mem = ::CreateCompatibleDC(dc);
	HGDIOBJ old = ::SelectObject(mem, bitmap);
	::SetStretchBltMode(dc, COLORONCOLOR);
	::StretchBlt(dc, rc.left + (rc.Width() - dstW) / 2,
		rc.top + (rc.Height() - dstH) / 2, dstW, dstH,
		mem, slice.cell * ToolbarCellW + slice.left, 0, slice.width, ToolbarCellH,
		SRCCOPY);
	::SelectObject(mem, old);
	::DeleteDC(mem);
	return TRUE;
}

// Draws one strip button glyph with GDI primitives.
static void DrawBarGlyph(HDC dc, int btn, const CRect &rc, BOOL grayed)
{
	COLORREF color = grayed ? GetSysColor(COLOR_GRAYTEXT) : GetSysColor(COLOR_WINDOWTEXT);
	CBrush brush; brush.CreateSolidBrush(color);
	CPen pen; pen.CreatePen(PS_SOLID, 1, color);
	HBRUSH ob = (HBRUSH)::SelectObject(dc, (HBRUSH)brush);
	HPEN op = (HPEN)::SelectObject(dc, (HPEN)pen);

	int cx = (rc.left + rc.right) / 2, cy = (rc.top + rc.bottom) / 2;
	int r = (rc.Width() < rc.Height() ? rc.Width() : rc.Height()) / 4;
	if (r < 2) r = 2;

	switch (btn) {
	case BARB_CURSOR: {
		POINT pts[7] = {
			{ cx - r / 2, cy - r }, { cx - r / 2, cy + r / 2 },
			{ cx - r / 6, cy + r / 3 }, { cx, cy + r },
			{ cx + r / 5, cy + r * 9 / 10 }, { cx - r / 10, cy + r / 3 },
			{ cx + r / 2, cy + r / 4 },
		};
		::Polygon(dc, pts, 7);
		break;
	}
	case BARB_ZOOMREGION: case BARB_ZOOMIN: case BARB_ZOOMOUT: {
		::Ellipse(dc, cx - r, cy - r, cx + r / 2, cy + r / 2);
		::MoveToEx(dc, cx + r / 3, cy + r / 3, NULL);
		::LineTo(dc, cx + r, cy + r);
		if (btn == BARB_ZOOMREGION) {
			// Small rectangle inside: zoom into a dragged region.
			::Rectangle(dc, cx - r / 2, cy - r / 2, cx - r / 6, cy - r / 6);
		} else if (btn == BARB_ZOOMIN) {
			::MoveToEx(dc, cx - r / 2, cy - r / 4, NULL);
			::LineTo(dc, cx, cy - r / 4);
			::MoveToEx(dc, cx - r / 4, cy - r / 2, NULL);
			::LineTo(dc, cx - r / 4, cy);
		} else {
			::MoveToEx(dc, cx - r / 2, cy - r / 4, NULL);
			::LineTo(dc, cx, cy - r / 4);
		}
		break;
	}
	case BARB_ZOOMFULL: {
		// Magnifier with a full frame inside.
		::Ellipse(dc, cx - r, cy - r, cx + r / 2, cy + r / 2);
		::MoveToEx(dc, cx + r / 3, cy + r / 3, NULL);
		::LineTo(dc, cx + r, cy + r);
		::Rectangle(dc, cx - r / 2, cy - r / 2, cx, cy);
		break;
	}
	case BARB_HAND:
		::Ellipse(dc, cx - r, cy - r / 2, cx + r, cy + r);
		break;
	case BARB_SEARCH:
		::Ellipse(dc, cx - r, cy - r / 2, cx - r / 6, cy + r / 2);
		::Ellipse(dc, cx + r / 6, cy - r / 2, cx + r, cy + r / 2);
		::MoveToEx(dc, cx - r / 6, cy, NULL);
		::LineTo(dc, cx + r / 6, cy);
		break;
	case BARB_GRID: {
		int s = (rc.Width() - 4) / 3;
		for (int gy = 0; gy < 3; gy++)
			for (int gx = 0; gx < 3; gx++)
				::Rectangle(dc, rc.left + 2 + gx * s, rc.top + 2 + gy * s,
					rc.left + 2 + (gx + 1) * s, rc.top + 2 + (gy + 1) * s);
		break;
	}
	case BARB_REFRESH: {
		::Arc(dc, cx - r, cy - r, cx + r, cy + r, cx + r, cy - r / 2, cx - r / 2, cy - r);
		::Arc(dc, cx - r, cy - r, cx + r, cy + r, cx - r / 2, cy + r, cx + r, cy + r / 2);
		break;
	}
	case BARB_UP: case BARB_DOWN: {
		int dir = (btn == BARB_UP) ? -1 : 1;
		POINT pts[3] = {
			{ cx - r, cy + dir * r / 2 }, { cx + r, cy + dir * r / 2 },
			{ cx, cy - dir * r / 2 },
		};
		::Polygon(dc, pts, 3);
		break;
	}
	case BARB_UNSCANNED:
		::MoveToEx(dc, cx - r / 2, cy - r, NULL);
		::LineTo(dc, cx - r / 2, cy + r);
		POINT flag[3] = {
			{ cx - r / 2, cy - r }, { cx + r, cy - r / 2 }, { cx - r / 2, cy },
		};
		::Polygon(dc, flag, 3);
		break;
	}

	::SelectObject(dc, ob);
	::SelectObject(dc, op);
}

// Draws the five map-mode thumbnails: distinct mini-treemap arrangements.
static void DrawMapGlyph(HDC dc, int mapIndex, const CRect &rc, BOOL pressed)
{
	struct RECTRGB { int l, t, r, b; COLORREF color; };
	static const RECTRGB layouts[5][4] = {
		// Physical: two tall columns, dense
		{ { 0, 0, 60, 100, RGB(153,153,255) }, { 60, 0, 100, 60, RGB(128,255,128) },
		  { 60, 60, 100, 100, RGB(255,166,0) }, { -1, 0, 0, 0, 0 } },
		// Logical: stacked rows
		{ { 0, 0, 100, 55, RGB(128,255,128) }, { 0, 55, 100, 78, RGB(255,166,0) },
		  { 0, 78, 100, 100, RGB(153,153,255) }, { -1, 0, 0, 0, 0 } },
		// Union: equal quadrants
		{ { 0, 0, 50, 50, RGB(128,255,128) }, { 50, 0, 100, 50, RGB(153,153,255) },
		  { 0, 50, 50, 100, RGB(255,166,0) }, { 50, 50, 100, 100, RGB(128,255,128) } },
		// Log: one large + small strip
		{ { 0, 0, 85, 100, RGB(153,153,255) }, { 85, 0, 100, 34, RGB(128,255,128) },
		  { 85, 34, 100, 67, RGB(255,166,0) }, { 85, 67, 100, 100, RGB(192,192,192) } },
		// Folder: large folder + tiny files strip
		{ { 0, 0, 70, 100, RGB(128,255,128) }, { 70, 0, 100, 25, RGB(255,166,0) },
		  { 70, 25, 100, 50, RGB(153,153,255) }, { 70, 50, 100, 100, RGB(192,192,192) } },
	};

	for (int i = 0; i < 4; i++) {
		const RECTRGB &seg = layouts[mapIndex][i];
		if (seg.l < 0) break;
		CRect segRect(rc.left + seg.l * rc.Width() / 100,
			rc.top + seg.t * rc.Height() / 100,
			rc.left + seg.r * rc.Width() / 100,
			rc.top + seg.b * rc.Height() / 100);
		CBrush brush; brush.CreateSolidBrush(seg.color);
		::FillRect(dc, &segRect, (HBRUSH)brush);
	}
	if (pressed) {
		CBrush brush; brush.CreateSolidBrush(RGB(255,163,72));
		CRect edge(rc.left, rc.top, rc.left + 2, rc.bottom);
		::FillRect(dc, &edge, (HBRUSH)brush);
	}
}

// Rubber-band helpers for the zoom-region tool: drawing the same rect twice
// with R2_NOT erases it (AnimateBox's pattern).
void CFolderView::MinimalRectOn(CDC *dc, const CRect &rect)
{
	CRect r = rect; r.NormalizeRect();
	dc->SetROP2(R2_NOT);
	MinimalRect(dc, r);
	dc->SetROP2(R2_COPYPEN);
}

void CFolderView::MinimalRectOff(CDC *dc, const CRect &rect)
{
	MinimalRectOn(dc, rect);
}

void CFolderView::DrawTreemapBar(CDC *dc)
{
	int barW = GetBarWidth();
	int dpi = SM_GetWindowDpi(m_hWnd);
	CRect rect;
	GetClientRect(&rect);

	FillBox(dc->m_hDC, ColorFlat, 0, 0, barW, rect.Height());

	int btnH = barW - 2;
	int sepH = MulDiv(10, dpi, 96);
	int y = 2;

	for (int btn = 0; btn < BARB_COUNT; btn++) {
		if (btn == BARB_SEP1 || btn == BARB_SEP2) { y += sepH; continue; }
		CRect rc = BarButtonRect(btn, barW, dpi, rect.Height());
		BOOL pressed = FALSE, grayed = FALSE;
		switch (btn) {
		case BARB_CURSOR: pressed = (m_toolmode == 0); break;
		case BARB_ZOOMREGION: pressed = (m_toolmode == 1); break;
		case BARB_HAND: case BARB_SEARCH: case BARB_GRID: grayed = TRUE; break;
		case BARB_ZOOMFULL: case BARB_ZOOMIN: case BARB_ZOOMOUT:
		case BARB_REFRESH: case BARB_UP: case BARB_DOWN: break;
		case BARB_UNSCANNED: pressed = (showunscanned != 0); break;
		case BARB_FREE: pressed = (showfreespace != 0); break;
		default:
			if (btn >= BARB_MAP_FIRST)
				pressed = (mapmode == BarMapModes[btn - BARB_MAP_FIRST]);
			break;
		}
		if (pressed) FillButtonDown(dc->m_hDC, rc.left, rc.top, rc.Width(), rc.Height());
		else DrawButtonUp(dc->m_hDC, rc.left, rc.top, rc.Width(), rc.Height());

		if (btn >= BARB_MAP_FIRST)
			DrawMapGlyph(dc->m_hDC, btn - BARB_MAP_FIRST, rc, pressed);
		else if (!DrawToolbarIcon(dc->m_hDC, btn, rc, dpi))
			DrawBarGlyph(dc->m_hDC, btn, rc, grayed);
		y += btnH;
	}

	DrawVLine(dc->m_hDC, ColorDark, barW - 1, 0, rect.Height());
}

BOOL CFolderView::HitTestBarButton(CPoint point, int *btnOut)
{
	if (point.x < 0 || point.x >= GetBarWidth()) return(FALSE);

	int barW = GetBarWidth();
	int dpi = SM_GetWindowDpi(m_hWnd);
	int btnH = barW - 2;
	int sepH = MulDiv(10, dpi, 96);
	int y = 2;

	for (int b = 0; b < BARB_COUNT; b++) {
		if (b == BARB_SEP1 || b == BARB_SEP2) { y += sepH; continue; }
		if (point.y >= y && point.y < y + btnH) { *btnOut = b; return(TRUE); }
		y += btnH;
	}
	return(FALSE);
}

void CFolderView::HandleBarButton(int btn)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();

	switch (btn) {
	case BARB_CURSOR: SetToolMode(0); break;
	case BARB_ZOOMREGION: SetToolMode(1); break;
	case BARB_ZOOMFULL: ZoomFull(); break;
	case BARB_ZOOMIN: {
		// Zoom into the folder under the view center, or the selection.
		CPoint center(m_width / 2, m_height / 2);
		const TreemapNode *node = GetDisplayFolderFromPoint(center);
		if (selected != NULL && (selected->flags & 1) != 0) node = selected;
		if (node != NULL && (node->flags & 1) != 0) ZoomIn(node);
		break;
	}
	case BARB_ZOOMOUT: ZoomOut(); break;
	case BARB_REFRESH: app->OnFileRefresh(); break;
	case BARB_UP: ZoomOut(); break;
	case BARB_DOWN: ZoomIn(selected); break;
	case BARB_UNSCANNED: SetShowUnscanned(!showunscanned); break;
	case BARB_FREE: ShowFreeSpace(!showfreespace); break;
	default:
		if (btn >= BARB_MAP_FIRST)
			SetMapMode(BarMapModes[btn - BARB_MAP_FIRST]);
		break;
	}
}

void CFolderView::SetupBarTip(int btn, CPoint point)
{
	const wchar_t *tip = NULL;
	switch (btn) {
	case BARB_CURSOR: tip = CurLang->tip_cursor; break;
	case BARB_ZOOMREGION: tip = CurLang->tip_zoomregion; break;
	case BARB_HAND: case BARB_SEARCH: case BARB_GRID:
		tip = CurLang->tip_deferred; break;
	case BARB_ZOOMFULL: tip = CurLang->tip_zoomfull; break;
	case BARB_ZOOMIN: tip = CurLang->tip_zoomin; break;
	case BARB_ZOOMOUT: case BARB_UP: tip = CurLang->tip_zoomout; break;
	case BARB_DOWN: tip = CurLang->tip_down; break;
	case BARB_REFRESH: tip = CurLang->tip_refresh; break;
	case BARB_UNSCANNED: tip = CurLang->tip_unscanned; break;
	case BARB_FREE: tip = CurLang->tip_freespace; break;
	default:
		if (btn >= BARB_MAP_FIRST && btn < BARB_MAP_FIRST + BARB_MAP_COUNT) {
			const wchar_t *maps[5] = { CurLang->map_physical, CurLang->map_logical,
				CurLang->map_union, CurLang->map_log, CurLang->map_folder };
			tip = maps[btn - BARB_MAP_FIRST];
		}
		break;
	}
	if (tip == NULL) return;

	m_bartip.SetWindowText(tip);
	m_bartip.AutoSize();
	m_bartip.MoveWindow(this, point.x + 18, point.y - 6);
	m_bartip.PushOnScreen();
	m_bartip.EnableWindow(1);
	m_barTipShown = TRUE;
}

void CFolderView::SetMapMode(int mode)
{
	if (mode < 0 || mode > 4 || mode == mapmode) return;
	mapmode = mode;
	theApp.m_settings.mapmode = mode;
	theApp.SaveSettings();
	OnUpdate(GetDocument());
}

void CFolderView::SetShowUnscanned(BOOL shown)
{
	if (!!shown == !!showunscanned) return;
	showunscanned = shown;
	theApp.m_settings.showunscanned = shown;
	theApp.SaveSettings();
	OnUpdate(GetDocument());
}

void CFolderView::SetToolMode(int mode)
{
	if (mode == m_toolmode) return;
	m_toolmode = mode;
	Invalidate(FALSE);
}

/////////////////////////////////////////////////////////////////////////////
//  Drawing

void CFolderView::OnDraw(CDC *pDC)
{
	pDC->SelectObject(&minifont);
	pDC->SetBkMode(TRANSPARENT);
	pDC->SetTextAlign(TA_LEFT | TA_TOP | TA_NOUPDATECP);
	pDC->SelectPalette(&m_palette, 0);
	pDC->RealizePalette();

	DrawBox(pDC->m_hDC, ColorFlat, 0, 0, m_width, m_height);
	FillBox(pDC->m_hDC, ColorFlat, 1, 1, m_width-2, m_height-2);

	m_icons.EnsureLoaded();

	// 2.1 skips drawing any file whose box falls below the view's minimum
	// cell size (the dword_53677C/536780 window, 16 x 12 px at 96 DPI for the
	// default density).  Folders and special blocks always draw, which is why
	// dense folders show a flat colored body with only their largest entries.
	int dpi = (int)GetWindowDpi(m_hWnd);
	const int minCellW = MulDiv(16, dpi, 96);
	const int minCellH = MulDiv(12, dpi, 96);

	// The original 2.1 paints in two passes (box graphics first, then all
	// text) so a label drawn on one block is never overwritten by a
	// neighbouring block's fill in dense areas.  Mirror that order.
	for (const auto &cur : m_layoutNodes) {
		if (!cur.IsFolder() && !cur.IsSpecial()
			&& (cur.w + 1 < minCellW || cur.h + 1 < minCellH))
			continue;
		MinimalDrawDisplayFolder(pDC, &cur, selected == &cur);
	}
	for (const auto &cur : m_layoutNodes) {
		if (!cur.IsFolder() && !cur.IsSpecial()
			&& (cur.w + 1 < minCellW || cur.h + 1 < minCellH))
			continue;
		MinimalDrawDisplayFolderText(pDC, &cur, selected == &cur);
	}

	DrawTreemapBar(pDC);
}

void CFolderView::MinimalDrawDisplayFolder(CDC *pDC, const TreemapNode *cur, BOOL sel)
{
	int x, y, w, h;

	x = cur->x, y = cur->y, w = cur->w + 1, h = cur->h + 1;

	if (cur->depth != -1)
		DrawBox(pDC->m_hDC, black, x, y, w, h);

	if (w > 2 && h > 2) {
		COLORREF color, bright, dark, bodycolor;
		CBrush brush, bbrush, dbrush, bodybrush;
		int colortype = (cur->flags & 1) ? theApp.m_settings.folder_color
			: theApp.m_settings.file_color;

		if (sel && !(cur->flags & 2))
			color = bright = dark = bodycolor = RGB(0,0,0);
		else if (cur->depth != -1) {
			if (colortype == 0) {
				color = BoxColors[cur->depth & 7];
				bright = BoxColors[(cur->depth & 7) + 8];
				dark = BoxColors[(cur->depth & 7) + 16];
				// 2.1 paints a folder's body with the next palette entry (the
				// color its children will carry), while the 12 px header band
				// keeps the folder's own shade.
				bodycolor = BoxColors[(cur->depth + 1) & 7];
			}
			else if (colortype == 1) {
				color = bodycolor = GetSysColor(COLOR_3DFACE);
				bright = GetSysColor(COLOR_3DHILIGHT);
				dark = GetSysColor(COLOR_3DSHADOW);
			}
			else {
				color = bodycolor = FixedColors[colortype-2];
				bright = FixedColors[colortype-2 + 10];
				dark = FixedColors[colortype-2 + 20];
			}
			if (theApp.m_settings.rollover_box) {
				if (cur->flags & 4) dark = color, color = bright, bright = RGB(255,255,255);
				else bright = color, color = dark;
			}
		}
		else color = bright = dark = bodycolor = GetSysColor(COLOR_3DFACE);

		brush.CreateSolidBrush(color);
		bbrush.CreateSolidBrush(bright);
		dbrush.CreateSolidBrush(dark);
		bodybrush.CreateSolidBrush(bodycolor);

		DrawDualBox(pDC->m_hDC, bbrush, dbrush, x + 1, y + 1, w - 2, h - 2);
		if (cur->flags & 1) {
			DrawBox(pDC->m_hDC, brush, x + 2, y + 2, w - 4, h - 4);
			// The original 2.1 header band is 12 px tall (room for the 11 px
			// folder glyph); children begin at y+14.
			FillBox(pDC->m_hDC, brush, x + 2, y + 2, w - 4, 12);
			if (h > 17 && w > 6) {
				FillBox(pDC->m_hDC, bodybrush, x + 3, y + 14, w - 6, h - 17);
			}
		}
		else FillBox(pDC->m_hDC, brush, x + 2, y + 2, w - 4, h - 4);
	}
}

// Text pass of the two-pass tree render: runs after every block's box
// graphics are on screen, matching the original 2.1's paint order.
void CFolderView::MinimalDrawDisplayFolderText(CDC *pDC, const TreemapNode *cur, BOOL sel)
{
	int x = cur->x, y = cur->y, w = cur->w + 1, h = cur->h + 1;

	if (cur->name != NULL) {
		CRgn rgn;
		rgn.CreateRectRgn(x, y, x + w, y + h);
		pDC->SelectClipRgn(&rgn);

		int len = (int)wcslen(cur->name);
		CSize size;
		int tx, ty;

		HFONT nameFont = SM_SelectFontForText(pDC->GetSafeHdc(),
			(HFONT)minifont.GetSafeHandle(), m_unicodeFonts, cur->name, len);
		HGDIOBJ oldNameFont = ::SelectObject(pDC->GetSafeHdc(), nameFont);
		::GetTextExtentPoint32W(pDC->GetSafeHdc(), cur->name, len, &size);
		::SelectObject(pDC->GetSafeHdc(), oldNameFont);
		if (size.cx > w - 2 || (cur->flags & 1)) tx = x + 2;
		else tx = x + (w - size.cx) / 2;
		if (size.cy > h - 2 || (cur->flags & 1)) ty = y + 1;
		else ty = y + (h - size.cy) / 2;

		if ((cur->flags & TREEMAP_FLAG_SPECIAL) && !(cur->flags & TREEMAP_FLAG_UNAVAILABLE)) {
			// There's only one free-space block, so we can afford to
			// be a little less efficient with it.
			CFolderTree *ft = (CFolderTree *)GetDocument();
			if (ft != NULL) {
				CString string;
				ui64 ts = ft->totalspace;
				if (ts <= 1) ts = 1;
				si32 freepercent = (si32)(ft->freespace * (ui64)1000 / ts);
				string.Format(CurLang->freespace_format, freepercent / 10, freepercent % 10);
				size = pDC->GetTextExtent(string);
				if (size.cx > w-2) tx = x + 2;
				else tx = x + (w - size.cx) / 2;
				pDC->TextOut(tx, ty-18, string);

				string = GetSizeString(ft->freespace, ft->totalspace, 0) + L" " + CurLang->free;
				pDC->TextOut(tx, ty-6, string);
				
				string.Format(L"%s  %u", CurLang->files_total, ft->numfiles);
				pDC->TextOut(tx, ty+6, string);
				
				string.Format(L"%s  %u", CurLang->folders_total, ft->numfolders);
				pDC->TextOut(tx, ty+15, string);
			}
		}
		else {
			if (sel) pDC->SetTextColor(RGB(0xFF,0xFF,0xFF));
			if (cur->flags & TREEMAP_FLAG_UNAVAILABLE) {
				// The block is an estimate, so show its label and size without
				// treating it as a real file path.
				const wchar_t *label = cur->name + 1;
				int labelLen = (int)wcslen(label);
				CSize labelSize;
				HFONT labelFont = SM_SelectFontForText(pDC->GetSafeHdc(),
					(HFONT)minifont.GetSafeHandle(), m_unicodeFonts, label, labelLen);
				HGDIOBJ oldLabelFont = ::SelectObject(pDC->GetSafeHdc(), labelFont);
				::GetTextExtentPoint32W(pDC->GetSafeHdc(), label, labelLen, &labelSize);
				int labelX = labelSize.cx > w - 2 ? x + 2 : x + (w - labelSize.cx) / 2;
				::TextOutW(pDC->GetSafeHdc(), labelX, ty - 6, label, labelLen);
				::SelectObject(pDC->GetSafeHdc(), oldLabelFont);

				CFolderTree *ft = (CFolderTree *)GetDocument();
				if (ft != NULL && cur->source != NULL && cur->index != (ui32)-1) {
					CString sizeString = GetSizeString(cur->source->sizes[cur->index], ft->totalspace, 0);
					size = pDC->GetTextExtent(sizeString);
					int sizeX = size.cx > w - 2 ? x + 2 : x + (w - size.cx) / 2;
					pDC->TextOut(sizeX, ty + 6, sizeString);
				}
				pDC->SelectClipRgn(NULL);
				return;
			}

			if (cur->flags & 1) {
				// Folder header: 11x11 folder glyph at the left, name beside
				// it, recursive "size / entries" at the right.
				const int headerIcon = 11;
				HGDIOBJ oldFont = ::SelectObject(pDC->GetSafeHdc(), nameFont);
				if (w > headerIcon + 8 && h > headerIcon) {
					m_icons.Draw(pDC->m_hDC, 1, x + 3, y + 2, headerIcon);
					tx = x + headerIcon + 4;
				}
				else {
					tx = x + 2;
				}
				ty = y + 1;
				if (cur->source != NULL && cur->index != (ui32)-1 && h >= 12 && w >= 16) {
					CString sizestring;
					PrintFileSize(sizestring, cur->source->sizes[cur->index]);
					if (!ScanInProgress()
						&& cur->source->children != NULL
						&& cur->source->children[cur->index] != NULL) {
						CString countstring;
						countstring.Format(L" / %llu",
							(unsigned long long)CountEntries(cur->source->children[cur->index]));
						sizestring += countstring;
					}
					size = pDC->GetTextExtent(sizestring);
					if (size.cx <= w - 4)
						pDC->TextOut(x + w - size.cx - 2, y + 1, sizestring);
				}
				::TextOutW(pDC->GetSafeHdc(), tx, ty, cur->name, len);
				::SelectObject(pDC->GetSafeHdc(), oldFont);
			}
			else {
				// File block, original 2.1 style: a 32x32 (2x-doubled) type
				// icon centred above name / exact byte size / date, with the
				// whole stack centred both ways.  Lines are dropped as the
				// block shrinks: date first, then size, then the icon.
				TEXTMETRICW tm;
				::GetTextMetricsW(pDC->GetSafeHdc(), &tm);
				int pitch = tm.tmHeight > 0 ? tm.tmHeight : 11;
				const int iconH = 32;
				const int iconGap = 2;

				CString nameString(cur->name);
				CString sizeString;
				CString dateString;
				if (cur->source != NULL && cur->index != (ui32)-1) {
					PrintExactBytes(sizeString, cur->source->sizes[cur->index]);
					PrintDate(dateString, cur->source->times[cur->index]);
				}

				int lines = 1;
				BOOL useIcon = FALSE;
				if (h >= iconH + iconGap + (lines + 1) * pitch) lines++;	// size
				if (h >= iconH + iconGap + (lines + 1) * pitch) lines++;	// date
				if (w - 2 >= iconH) useIcon = TRUE;
				if (!useIcon) {
					lines = h >= 2 * pitch ? 2 : 1;
					if (lines > 2 && h >= 3 * pitch) lines = 3;
				}
				else if (h < iconH + iconGap + pitch) {
					// Too short for an icon plus text.
					useIcon = FALSE;
					lines = h >= 2 * pitch ? 2 : 1;
				}
				if (lines > 3) lines = 3;

				int totalH = (useIcon ? iconH + iconGap : 0) + lines * pitch;
				int top = y + (h - totalH) / 2;
				if (top < y + 1) top = y + 1;

				if (useIcon) {
					int iconIndex = m_icons.Classify(cur->name, FALSE);
					m_icons.Draw(pDC->m_hDC, iconIndex, x + (w - iconH) / 2, top, iconH);
					top += iconH + iconGap;
				}

				HGDIOBJ oldFont = ::SelectObject(pDC->GetSafeHdc(), nameFont);
				for (int line = 0; line < lines; ++line) {
					const CString *text;
					if (line == 0) text = &nameString;
					else if (line == 1) text = &sizeString;
					else text = &dateString;
					if (text->IsEmpty()) { top += pitch; continue; }

					CSize textSize;
					::GetTextExtentPoint32W(pDC->GetSafeHdc(), *text, text->GetLength(), &textSize);
					int lx = textSize.cx > w - 2 ? x + 2 : x + (w - textSize.cx) / 2;
					::TextOutW(pDC->GetSafeHdc(), lx, top, *text, text->GetLength());
					top += pitch;
				}
				::SelectObject(pDC->GetSafeHdc(), oldFont);
			}
			if (sel) pDC->SetTextColor(RGB(0,0,0));
		}
		pDC->SelectClipRgn(NULL);
	}
}

BOOL CFolderView::OnEraseBkgnd(CDC* pDC)
{
	// Suppress background erasing to prevent flicker (we paint entire client area)
	return TRUE;
}

void CFolderView::OnPaint()
{
	CPaintDC dc(this);
	CRect rect;
	GetClientRect(&rect);
	int w = rect.Width();
	int h = rect.Height();
	if (w <= 0 || h <= 0) return;

	CDC memDC;
	memDC.CreateCompatibleDC(&dc);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(&dc, w, h);
	CBitmap *oldBitmap = memDC.SelectObject(&bitmap);

	OnDraw(&memDC);

	dc.BitBlt(0, 0, w, h, &memDC, 0, 0, SRCCOPY);
	memDC.SelectObject(oldBitmap);
}

void CFolderView::UpdateLiveScanLayout(AsyncScanEngine& engine, ui64 totalspace, ui64 freespace)
{
	CRect rect;
	GetClientRect(&rect);
	m_width = rect.right - rect.left;
	m_height = rect.bottom - rect.top;

	if (m_width <= 0 || m_height <= 0) return;

	TreemapConfig config;
	config.density = theApp.m_settings.density;
	config.bias = theApp.m_settings.bias;
	config.showFreeSpace = (showfreespace != 0);
	config.showUnscanned = (showunscanned != 0);
	config.sizemode = mapmode;
	config.offsetX = GetBarWidth();
	config.dpi = (int)GetWindowDpi(m_hWnd);
	config.hiddenFilter = HiddenFilter;
	config.hiddenContext = this;

	// Preserve the selection across live frames by re-resolving it by name:
	// the node vector is rebuilt every frame, invalidating any pointer.
	std::wstring selName;
	if (selected != NULL && selected->name != NULL) selName = selected->name;
	selected = NULL;
	lastcur = NULL;

	// Zoom-aware live frames: rootfolder is the zoom target (NULL at full
	// view, where the engine's disk root is used) and zoomlevel its depth,
	// mirroring the static ComputeLayout call in OnSize.
	engine.GenerateLiveLayout(m_width - 1 - GetBarWidth(), m_height - 1,
		totalspace, freespace, config, m_layoutNodes, m_liveNameStorage,
		rootfolder, zoomlevel);

	if (!selName.empty()) {
		for (auto &n : m_layoutNodes) {
			if (n.name != NULL && wcscmp(n.name, selName.c_str()) == 0 && !n.IsSpecial()) {
				selected = &n;
				break;
			}
		}
	}

	// OnPaint already double-buffers, so route through the normal paint path.
	InvalidateRect(NULL, FALSE);
	UpdateWindow();
}

void CFolderView::ClearLiveScanLayout(void)
{
	m_layoutNodes.clear();
	m_liveNameStorage.clear();
	selected = NULL;
	lastcur = NULL;

	if (::IsWindow(m_hWnd)) {
		InvalidateRect(NULL, FALSE);
		UpdateWindow();
	}
}

// Recursive file+subfolder count beneath a folder, matching the original
// 2.1's "size / entries" header text.  Iterative (trees get deep) and
// memoised -- the first frame after a scan walks each visible subtree once.
ui64 CFolderView::CountEntries(CFolder *folder) const
{
	if (folder == NULL) return 0;

	auto cached = m_entryCounts.find(folder);
	if (cached != m_entryCounts.end()) return cached->second;

	std::vector<CFolder *> stack;
	stack.push_back(folder);
	ui64 total = 0;
	while (!stack.empty()) {
		CFolder *cur = stack.back();
		stack.pop_back();
		total += cur->cur;
		for (unsigned int i = 0; i < cur->cur; i++) {
			if (cur->children[i] != NULL) stack.push_back(cur->children[i]);
		}
	}

	m_entryCounts[folder] = total;
	return total;
}

void CFolderView::SetDocument(CFreeDoc *doc)
{
	CFreeView::SetDocument(doc);

	// A different tree means every cached entry count is stale.
	m_entryCounts.clear();

	// Zoom state across the scan bracket SetDocument(NULL)/(doc):
	// - Detaching (scan start) resets to full view -- the old tree, if any,
	//   is about to be replaced.
	// - Reattaching at scan end keeps a mid-scan zoom target: the zoom chain
	//   (rootfolder, zoomlevel) points into the very tree the engine handed
	//   back, so the zoomed view survives the scan completing.
	// - Reattaching with NO tree (cancelled/failed scan deleted it) drops the
	//   target, which would otherwise dangle.
	CFolder *treeRoot = (doc != NULL)
		? ((CFolderTree *)doc)->GetRoot() : NULL;
	if (treeRoot == NULL || rootfolder == NULL) {
		rootfolder = treeRoot;
		zoomlevel = 0;
	}

	// A new tree invalidates the zoom history and any selection (which
	// points into the previous layout's node vector).  Hidden entries are
	// only dropped when the document is DETACHED: the scan start brackets
	// the tree with SetDocument(NULL)/(doc), and a hide made mid-scan must
	// survive the (doc) call at scan end -- the tree object is the same one
	// the mid-scan keys point into.
	m_zoomBack.clear();
	m_zoomForward.clear();
	if (doc == NULL) m_hiddenEntries.clear();
	selected = NULL;
	lastcur = NULL;

	UpdateTitleBar();
	OnSize(0, m_width, m_height);
	CDC *dc = GetDC();
	OnDraw(dc);
	ReleaseDC(dc);
}

void CFolderView::OnActivate(UINT nState, CWnd *pWndOther, BOOL bMinimized)
{
	if (nState == WA_ACTIVE || nState == WA_CLICKACTIVE)
		SetPalette();
}

void CFolderView::SetPalette(void)
{
	CDC *dc = GetDC();
	dc->SelectPalette(&m_palette, 0);
	dc->RealizePalette();
	ReleaseDC(dc);
}

void CFolderView::OnUpdate(CFreeDoc *doc)
{
	// While a live scan owns the layout, re-laying out from the detached
	// (NULL) tree would blank the live frame; display toggles made mid-scan
	// take effect on the next live frame instead.
	if (doc == NULL && ScanInProgress()) return;

	UpdateTitleBar();

	OnSize(0, m_width, m_height);

	CDC *dc = GetDC();
	OnDraw(dc);
	ReleaseDC(dc);

	m_infotipwnd.SetShowDelay(theApp.m_settings.infotip_delay);
	m_nametipwnd.SetShowDelay(theApp.m_settings.nametip_delay);
	m_bartip.SetShowDelay(theApp.m_settings.infotip_delay);
}

void CFolderView::OnSize(UINT nType, int cx, int cy)
{
	CRect rect;
	GetClientRect(&rect);
	m_width = cx = rect.right - rect.left;
	m_height = cy = rect.bottom - rect.top;

	m_layoutNodes.clear();
	m_liveNameStorage.clear();
	selected = NULL;
	lastcur = NULL;

	if (rootfolder == NULL) {
		if (GetDocument() == NULL) return;
		rootfolder = ((CFolderTree *)GetDocument())->GetRoot();
		zoomlevel = 0;
		if (rootfolder == NULL) return;
	}

	TreemapConfig config;
	config.density = theApp.m_settings.density;
	config.bias = theApp.m_settings.bias;
	config.showFreeSpace = (showfreespace != 0);
	config.showUnscanned = (showunscanned != 0);
	config.sizemode = mapmode;
	config.offsetX = GetBarWidth();
	config.dpi = (int)GetWindowDpi(m_hWnd);
	config.hiddenFilter = HiddenFilter;
	config.hiddenContext = this;

	int barW = GetBarWidth();
	TreemapEngine::ComputeLayout(0, 0, cx - 1 - barW, cy - 1, rootfolder, zoomlevel, config, m_layoutNodes);

	if (const wchar_t *dumpPath = _wgetenv(L"SM_LAYOUT_DUMP")) {
		FILE *df = _wfopen(dumpPath, L"w, ccs=UTF-8");
		if (df != NULL) {
			fwprintf(df, L"canvas %d %d\n", cx - 1 - barW, cy - 1);
			for (size_t i = 0; i < m_layoutNodes.size(); i++) {
				const TreemapNode &n = m_layoutNodes[i];
				si64 wt = (n.source != nullptr && n.index != (ui32)-1)
					? TreemapEngine::GetLayoutWeight(n.source, n.index, config) : 0;
				fwprintf(df, L"%ls|%d|%d|%d|%d|%d|%u|%lld\n",
					n.name != nullptr ? n.name : L"", (int)n.depth, (int)n.x, (int)n.y,
					(int)n.w, (int)n.h, n.flags, (long long)wt);
			}
			fclose(df);
		}
	}
}

void CFolderView::ZoomIn(const TreemapNode *folder)
{
	CFolderTree *doc = (CFolderTree *)GetDocument();
	CFolder *oldroot = rootfolder;

	if (folder != NULL && folder->source != NULL && folder->index != (ui32)-1 && folder->source->children[folder->index] != NULL)
		rootfolder = folder->source->children[folder->index];

	if (rootfolder == oldroot) return;

	if (!m_zoomNavigating) {
		m_zoomBack.push_back(oldroot);
		m_zoomForward.clear();
	}

	CRect start(folder->x, folder->y,
		folder->x+folder->w, folder->y+folder->h);
	CRect end;
	GetClientRect(&end);
	end.OffsetRect(-end.left, -end.top);
	if (theApp.m_settings.animated_zoom) AnimateBox(start, end);

	CFolder *parent = rootfolder->parent;
	zoomlevel = 0;
	while (parent != NULL) zoomlevel++, parent = parent->parent;
	OnUpdate(doc);
	UpdateTitleBar();
}

void CFolderView::ZoomOut(void)
{
	CFolderTree *doc = (CFolderTree *)GetDocument();
	CFolder *oldroot = rootfolder;

	if (rootfolder != NULL && rootfolder->parent != NULL)
		rootfolder = rootfolder->parent;

	if (rootfolder == oldroot) return;

	if (!m_zoomNavigating) {
		m_zoomBack.push_back(oldroot);
		m_zoomForward.clear();
	}

	CRect start;
	GetClientRect(&start);
	start.OffsetRect(-start.left, -start.top);
	CRect end;
	end.left = end.right = start.right / 2;
	end.top = end.bottom = start.bottom / 2;
	if (theApp.m_settings.animated_zoom) AnimateBox(start, end);

	zoomlevel--;
	OnUpdate(doc);
	UpdateTitleBar();
}

void CFolderView::ZoomFull(void)
{
	CFolderTree *doc = (CFolderTree *)GetDocument();
	CFolder *oldroot = rootfolder;

	if (doc != NULL)
		rootfolder = ((CFolderTree *)doc)->GetRoot();
	else rootfolder = NULL;

	if (rootfolder == oldroot) return;

	if (!m_zoomNavigating) {
		m_zoomBack.push_back(oldroot);
		m_zoomForward.clear();
	}

	CRect start;
	GetClientRect(&start);
	start.OffsetRect(-start.left, -start.top);
	CRect end;
	end.left = end.right = start.right / 2;
	end.top = end.bottom = start.bottom / 2;
	if (theApp.m_settings.animated_zoom) AnimateBox(start, end);

	zoomlevel = 0;
	OnUpdate(doc);
	UpdateTitleBar();
}

BOOL CFolderView::HasZoomBack(void)
{
	return !m_zoomBack.empty();
}

BOOL CFolderView::HasZoomForward(void)
{
	return !m_zoomForward.empty();
}

void CFolderView::ZoomBack(void)
{
	if (m_zoomBack.empty()) return;

	CFolder *target = m_zoomBack.back();
	m_zoomBack.pop_back();
	m_zoomForward.push_back(rootfolder);

	m_zoomNavigating = TRUE;
	ZoomToFolder(target);
	m_zoomNavigating = FALSE;
}

void CFolderView::ZoomForward(void)
{
	if (m_zoomForward.empty()) return;

	CFolder *target = m_zoomForward.back();
	m_zoomForward.pop_back();
	m_zoomBack.push_back(rootfolder);

	m_zoomNavigating = TRUE;
	ZoomToFolder(target);
	m_zoomNavigating = FALSE;
}

const TreemapNode *CFolderView::NodeForFolder(CFolder *folder)
{
	size_t i;

	if (folder == NULL || folder->parent == NULL) return NULL;
	for (i = 0; i < m_layoutNodes.size(); i++) {
		if (m_layoutNodes[i].source == folder->parent
			&& m_layoutNodes[i].index == folder->parentindex)
			return &m_layoutNodes[i];
	}
	return NULL;
}

void CFolderView::ZoomToFolder(CFolder *target)
{
	CFolderTree *doc = (CFolderTree *)GetDocument();
	int savedAnimatedZoom;
	CFolder *step;
	const TreemapNode *node;

	if (target == NULL || doc == NULL) return;
	// A zoom mid-scan would flash and be clobbered by the next live frame,
	// which rebuilds the layout from the engine root.
	if (ScanInProgress()) return;
	if (target == doc->GetRoot() || target->parent == NULL) {
		ZoomFull();
		return;
	}

	// The whole walk counts as one history step.
	if (!m_zoomNavigating) {
		m_zoomBack.push_back(rootfolder);
		m_zoomForward.clear();
	}

	// Walk down from the current zoom root to the target one level at a
	// time.  Every ZoomIn re-lays-out the view, making the next level's
	// nodes available to find in m_layoutNodes.  Suppress the zoom
	// animation for the duration of the chain so a deep target doesn't
	// play a cartoon of every intermediate hop.
	savedAnimatedZoom = theApp.m_settings.animated_zoom;
	theApp.m_settings.animated_zoom = 0;

	while (rootfolder != target) {
		// Find the ancestor of the target that is a direct child entry of
		// the currently zoomed folder.
		step = target;
		while (step != NULL && step->parent != rootfolder)
			step = step->parent;
		if (step == NULL) break;
		node = NodeForFolder(step);
		if (node == NULL) break;
		ZoomIn(node);
	}

	theApp.m_settings.animated_zoom = savedAnimatedZoom;

	if (rootfolder == target) {
		node = NodeForFolder(target);
		if (node != NULL) SelectFolder(node);
	}
}

bool CFolderView::HiddenFilter(const void *context, CFolder *folder, ui32 index)
{
	const CFolderView *view = (const CFolderView *)context;
	if (view == NULL || folder == NULL || index >= folder->cur
		|| folder->names == NULL || folder->names[index] == NULL)
		return(FALSE);
	std::map<CFolder *, std::set<std::wstring>>::const_iterator it =
		view->m_hiddenEntries.find(folder);
	if (it == view->m_hiddenEntries.end()) return(FALSE);
	return it->second.count(folder->names[index]) != 0;
}

void CFolderView::HideSelection(void)
{
	if (selected == NULL || selected->source == NULL
		|| selected->index == (ui32)-1 || selected->name == NULL)
		return;

	m_hiddenEntries[selected->source].insert(selected->name);
	OnUpdate(GetDocument());
}

void CFolderView::ShowFreeSpace(BOOL shown)
{
	if (showfreespace == shown) return;
	showfreespace = shown;
	OnUpdate(GetDocument());
}

static void ComputeNewRect(CRect &result, const CRect &start, const CRect &end, ui32 max, ui32 step)
{
	if (max <= 0) max = 1;
	result.left = ((start.left * (max - step)) + (end.left * step)) / max;
	result.top = ((start.top * (max - step)) + (end.top * step)) / max;
	result.right = ((start.right * (max - step)) + (end.right * step)) / max;
	result.bottom = ((start.bottom * (max - step)) + (end.bottom * step)) / max;
}

static void MinimalRect(CDC *dc, const CRect &rect)
{
	dc->MoveTo(rect.left, rect.top);
	dc->LineTo(rect.right, rect.top);
	dc->LineTo(rect.right, rect.bottom);
	dc->LineTo(rect.left, rect.bottom);
	dc->LineTo(rect.left, rect.top);
}

void CFolderView::AnimateBox(const CRect &start, const CRect &end)
{
	// Total time of animation: 400 milliseconds + render time, or
	// about a half a second.

	ui32 step;
	CRect rect = start;
	CDC *dc = GetDC();
	dc->SetROP2(R2_NOT);
	for (step = 0; step < 8; step++) {
		ComputeNewRect(rect, start, end, 8, step);
		MinimalRect(dc, rect);
		Sleep(25);
	}
	for (step = 0; step < 8; step++) {
		ComputeNewRect(rect, start, end, 8, step);
		MinimalRect(dc, rect);
		Sleep(25);
	}
	dc->SetROP2(R2_COPYPEN);
	ReleaseDC(dc);
}

void CFolderView::OnIgnoreUpdate(CCmdUI *ui)
{
	GeneralIgnoreUpdate(ui);
}
