
#include "stdafx.h"
#include "SpaceMonger.h"
#include "Lang.h"
#include "MainFrm.h"
#include "FolderTree.h"
#include "FolderView.h"
#include "WinDpi.h"
#include "Sidebar.h"

// Base metrics, in 96-DPI pixels; scaled per window at runtime.
#define SIDEBAR_STRIP_BASEW		30
#define SIDEBAR_CONTENT_BASEW	146
#define SIDEBAR_TAB_MINSIZEH	64
#define SIDEBAR_ICON_PX			16
#define SIDEBAR_TAB_ACCENT		RGB(255,163,72)

/////////////////////////////////////////////////////////////////////////////
// CSidebar

CSidebar::CSidebar()
{
	m_active = SIDEBAR_TAB_DRIVES;
	m_dpi = 96;
	m_updatingTree = 0;
	m_created = FALSE;
	for (int i = 0; i < SIDEBAR_TAB_COUNT; i++)
		m_tabIconHandles[i] = NULL;
}

CSidebar::~CSidebar()
{
}

BEGIN_MESSAGE_MAP(CSidebar, CWnd)
	ON_WM_CREATE()
	ON_WM_DESTROY()
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_SIZE()
	ON_WM_LBUTTONDOWN()
	ON_WM_CONTEXTMENU()
	ON_NOTIFY(NM_DBLCLK, IDC_SIDEBAR_DRIVES, OnDrivesDblClk)
	ON_NOTIFY(NM_CLICK, IDC_SIDEBAR_FAVORITES, OnFavoritesClick)
	ON_NOTIFY(NM_CLICK, IDC_SIDEBAR_RECENT, OnRecentClick)
	ON_NOTIFY(TVN_SELCHANGED, IDC_SIDEBAR_TREE, OnTreeSelChanged)
	ON_NOTIFY(TVN_ITEMEXPANDED, IDC_SIDEBAR_TREE, OnTreeExpanded)
END_MESSAGE_MAP()

BOOL CSidebar::Create(CWnd *parent)
{
	if (!CWnd::Create(NULL, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
		CRect(0, 0, 1, 1), parent, IDC_SIDEBAR))
		return(FALSE);
	m_created = TRUE;
	return(TRUE);
}

int CSidebar::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CWnd::OnCreate(lpCreateStruct) == -1) return(-1);

	m_dpi = SM_GetWindowDpi(m_hWnd);

	if (!m_drivesList.Create(
			WS_CHILD | WS_VISIBLE | WS_BORDER | WS_CLIPSIBLINGS |
			LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS |
			LVS_NOCOLUMNHEADER | LVS_NOSORTHEADER,
			CRect(0, 0, 1, 1), this, IDC_SIDEBAR_DRIVES)) return(-1);
	m_drivesList.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_INFOTIP);

	if (!m_tree.Create(
			WS_CHILD | WS_VISIBLE | WS_BORDER | WS_CLIPSIBLINGS |
			TVS_HASLINES | TVS_HASBUTTONS | TVS_LINESATROOT |
			TVS_SHOWSELALWAYS | TVS_DISABLEDRAGDROP,
			CRect(0, 0, 1, 1), this, IDC_SIDEBAR_TREE)) return(-1);

	if (!m_favList.Create(
			WS_CHILD | WS_VISIBLE | WS_BORDER | WS_CLIPSIBLINGS |
			LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS |
			LVS_NOCOLUMNHEADER | LVS_NOSORTHEADER,
			CRect(0, 0, 1, 1), this, IDC_SIDEBAR_FAVORITES)) return(-1);
	m_favList.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_INFOTIP);

	if (!m_recentList.Create(
			WS_CHILD | WS_VISIBLE | WS_BORDER | WS_CLIPSIBLINGS |
			LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS |
			LVS_NOCOLUMNHEADER | LVS_NOSORTHEADER,
			CRect(0, 0, 1, 1), this, IDC_SIDEBAR_RECENT)) return(-1);
	m_recentList.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_INFOTIP);

	m_drivesList.InsertColumn(0, L"Name", LVCFMT_LEFT, 100);
	m_favList.InsertColumn(0, L"Path", LVCFMT_LEFT, 100);
	m_recentList.InsertColumn(0, L"Path", LVCFMT_LEFT, 100);

	RecreateGdiObjects();

	// Give the controls a standard GUI font (they would otherwise keep the
	// System font from their raw creation).
	HFONT guifont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
	m_drivesList.SendMessage(WM_SETFONT, (WPARAM)guifont, MAKELPARAM(TRUE, 0));
	m_tree.SendMessage(WM_SETFONT, (WPARAM)guifont, MAKELPARAM(TRUE, 0));
	m_favList.SendMessage(WM_SETFONT, (WPARAM)guifont, MAKELPARAM(TRUE, 0));
	m_recentList.SendMessage(WM_SETFONT, (WPARAM)guifont, MAKELPARAM(TRUE, 0));

	ShowActivePanel();
	RefreshAll();

	return(0);
}

void CSidebar::OnDestroy(void)
{
	if (m_tabFont.m_hObject != NULL) m_tabFont.DeleteObject();
	m_driveIcons.DeleteImageList();
	m_treeIcons.DeleteImageList();
	m_tabIcons.DeleteImageList();
	for (int i = 0; i < SIDEBAR_TAB_COUNT; i++) {
		if (m_tabIconHandles[i] != NULL) {
			DestroyIcon(m_tabIconHandles[i]);
			m_tabIconHandles[i] = NULL;
		}
	}
	CWnd::OnDestroy();
}

void CSidebar::RecreateGdiObjects(void)
{
	int i;

	m_dpi = SM_GetWindowDpi(m_hWnd);

	if (m_tabFont.m_hObject != NULL) m_tabFont.DeleteObject();
	m_tabFont.CreateFont(-MulDiv(9, m_dpi, 72),
		0, 900, 900, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE, L"Tahoma");

	if (m_accentBrush.m_hObject != NULL) m_accentBrush.DeleteObject();
	m_accentBrush.CreateSolidBrush(SIDEBAR_TAB_ACCENT);

	// Detach the image lists from the controls before destroying them, so a
	// DPI change doesn't leave stale handles behind.
	m_tree.SetImageList(NULL, TVSIL_NORMAL);
	m_drivesList.SetImageList(NULL, LVSIL_SMALL);
	for (i = 0; i < SIDEBAR_TAB_COUNT; i++) {
		if (m_tabIconHandles[i] != NULL) {
			DestroyIcon(m_tabIconHandles[i]);
			m_tabIconHandles[i] = NULL;
		}
	}

	m_tabIcons.DeleteImageList();
	m_treeIcons.DeleteImageList();
	m_driveIcons.DeleteImageList();
	m_tabIcons.Create(SIDEBAR_ICON_PX, SIDEBAR_ICON_PX, ILC_COLOR32, 4, 1);
	m_treeIcons.Create(SIDEBAR_ICON_PX, SIDEBAR_ICON_PX, ILC_COLOR32, 1, 1);
	m_driveIcons.Create(SIDEBAR_ICON_PX, SIDEBAR_ICON_PX, ILC_COLOR32, 4, 8);

	SHFILEINFOW fi;
	for (i = 0; i < SIDEBAR_TAB_COUNT; i++) {
		const wchar_t *iconPath = NULL;
		DWORD attrs = 0;
		DWORD flags = SHGFI_ICON | SHGFI_SMALLICON;
		switch (i) {
		case SIDEBAR_TAB_DRIVES:		iconPath = L"C:\\"; break;
		case SIDEBAR_TAB_FOLDERTREE:
			attrs = FILE_ATTRIBUTE_DIRECTORY;
			flags |= SHGFI_USEFILEATTRIBUTES;
			break;
		case SIDEBAR_TAB_FAVORITES:
			iconPath = NULL;
			break;
		case SIDEBAR_TAB_RECENT:
			iconPath = NULL;
			break;
		}
		if (i == SIDEBAR_TAB_FAVORITES || i == SIDEBAR_TAB_RECENT) {
			wchar_t shellpath[MAX_PATH];
			int csidl = (i == SIDEBAR_TAB_FAVORITES) ? CSIDL_FAVORITES : CSIDL_RECENT;
			if (!SHGetSpecialFolderPathW(NULL, shellpath, csidl, FALSE)) continue;
			iconPath = shellpath;
		}
		if (SHGetFileInfoW(iconPath, attrs, &fi, sizeof(fi), flags)) {
			m_tabIcons.Add(fi.hIcon);
			m_tabIconHandles[i] = fi.hIcon;
		} else m_tabIconHandles[i] = NULL;
	}

	{
		wchar_t windir[MAX_PATH];
		if (GetWindowsDirectoryW(windir, MAX_PATH) > 0
			&& SHGetFileInfoW(windir, 0, &fi, sizeof(fi), SHGFI_ICON | SHGFI_SMALLICON)) {
			m_treeIcons.Add(fi.hIcon);
			DestroyIcon(fi.hIcon);
		}
	}

	m_tree.SetImageList(&m_treeIcons, TVSIL_NORMAL);
	m_drivesList.SetImageList(&m_driveIcons, LVSIL_SMALL);
	m_favList.SetImageList(NULL, LVSIL_SMALL);
	m_recentList.SetImageList(NULL, LVSIL_SMALL);
}

/////////////////////////////////////////////////////////////////////////////
// Metrics and layout

int CSidebar::GetIdealWidth(void)
{
	if (m_hWnd == NULL) return MulDiv(SIDEBAR_STRIP_BASEW + SIDEBAR_CONTENT_BASEW, 96, 96);
	int dpi = SM_GetWindowDpi(m_hWnd);
	return MulDiv(SIDEBAR_STRIP_BASEW + SIDEBAR_CONTENT_BASEW, dpi, 96);
}

void CSidebar::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	LayoutPanels();
}

void CSidebar::LayoutPanels(void)
{
	CRect rect;
	int stripW, contentW, contentH;

	if (!m_created || m_hWnd == NULL) return;
	GetClientRect(&rect);
	if (rect.Width() <= 0 || rect.Height() <= 0) return;

	stripW = MulDiv(SIDEBAR_STRIP_BASEW, m_dpi, 96);
	contentW = rect.Width() - stripW - 6;
	contentH = rect.Height() - 6;
	if (contentW < 10) contentW = 10;
	if (contentH < 10) contentH = 10;

	CRect content(stripW + 4, 3, stripW + 4 + contentW, 3 + contentH);
	m_drivesList.MoveWindow(&content);
	m_tree.MoveWindow(&content);
	m_favList.MoveWindow(&content);
	m_recentList.MoveWindow(&content);

	m_drivesList.SetColumnWidth(0, contentW - 8);
	m_favList.SetColumnWidth(0, contentW - 8);
	m_recentList.SetColumnWidth(0, contentW - 8);
}

void CSidebar::ShowActivePanel(void)
{
	m_drivesList.ShowWindow(m_active == SIDEBAR_TAB_DRIVES ? SW_SHOW : SW_HIDE);
	m_tree.ShowWindow(m_active == SIDEBAR_TAB_FOLDERTREE ? SW_SHOW : SW_HIDE);
	m_favList.ShowWindow(m_active == SIDEBAR_TAB_FAVORITES ? SW_SHOW : SW_HIDE);
	m_recentList.ShowWindow(m_active == SIDEBAR_TAB_RECENT ? SW_SHOW : SW_HIDE);
}

/////////////////////////////////////////////////////////////////////////////
// Painting

BOOL CSidebar::OnEraseBkgnd(CDC *pDC)
{
	return(TRUE);	// OnPaint fills everything
}

void CSidebar::OnPaint(void)
{
	CPaintDC dc(this);
	CRect rect;
	CDC mem;
	CBitmap bmp, *oldbmp;
	int stripW, tabH, i;

	GetClientRect(&rect);
	if (rect.Width() <= 0 || rect.Height() <= 0) return;

	mem.CreateCompatibleDC(&dc);
	bmp.CreateCompatibleBitmap(&dc, rect.Width(), rect.Height());
	oldbmp = mem.SelectObject(&bmp);

	FillBox(mem.m_hDC, ColorFlat, 0, 0, rect.Width(), rect.Height());

	// --- Vertical tab strip ---
	stripW = MulDiv(SIDEBAR_STRIP_BASEW, m_dpi, 96);
	tabH = rect.Height() / SIDEBAR_TAB_COUNT;
	if (tabH < MulDiv(SIDEBAR_TAB_MINSIZEH, m_dpi, 96))
		tabH = MulDiv(SIDEBAR_TAB_MINSIZEH, m_dpi, 96);

	CFont *oldfont = mem.SelectObject(&m_tabFont);
	int oldbk = mem.SetBkMode(TRANSPARENT);

	for (i = 0; i < SIDEBAR_TAB_COUNT; i++) {
		int y = i * tabH;
		COLORREF oldtext;

		// Tab face: the active tab gets the classic accent and a raised
		// border, inactive ones sit flat with separators.
		if (i == m_active) {
			FillBox(mem.m_hDC, ColorFlat, 0, y, stripW, tabH);
			FillBox(mem.m_hDC, (HBRUSH)m_accentBrush, 1, y + 1, stripW - 2, tabH - 2);
			DrawRaisedBox(mem.m_hDC, 0, y, stripW, tabH);
		} else {
			FillBox(mem.m_hDC, ColorFlat, 0, y, stripW, tabH);
			DrawVLine(mem.m_hDC, ColorDark, stripW - 1, y, tabH);
			DrawHLine(mem.m_hDC, ColorDark, 0, y + tabH - 1, stripW);
		}

		// Icon, centered horizontally near the top of the tab.
		if (m_tabIconHandles[i] != NULL)
			DrawIconEx(mem.m_hDC, (stripW - SIDEBAR_ICON_PX) / 2,
				y + MulDiv(8, m_dpi, 96), m_tabIconHandles[i],
				SIDEBAR_ICON_PX, SIDEBAR_ICON_PX, 0, NULL, DI_NORMAL);

		// Rotated label below the icon, reading bottom-up like the original.
		const wchar_t *label = NULL;
		switch (i) {
		case SIDEBAR_TAB_DRIVES:		label = CurLang->sidebar_drives; break;
		case SIDEBAR_TAB_FOLDERTREE:	label = CurLang->sidebar_foldertree; break;
		case SIDEBAR_TAB_FAVORITES:		label = CurLang->sidebar_favorites; break;
		case SIDEBAR_TAB_RECENT:		label = CurLang->sidebar_recent; break;
		}
		oldtext = mem.SetTextColor(GetSysColor(COLOR_WINDOWTEXT));
		if (label != NULL) {
			SIZE extent;
			::GetTextExtentPoint32W(mem.m_hDC, label, (int)wcslen(label), &extent);
			mem.TextOut((stripW - extent.cx) / 2,
				y + tabH - MulDiv(6, m_dpi, 96), label, (int)wcslen(label));
		}
		mem.SetTextColor(oldtext);
	}

	mem.SelectObject(oldfont);
	mem.SetBkMode(oldbk);

	// --- Content area frame around the active panel ---
	DrawEditBox(mem.m_hDC, stripW + 1, 0,
		rect.Width() - stripW - 1, rect.Height());

	dc.BitBlt(0, 0, rect.Width(), rect.Height(), &mem, 0, 0, SRCCOPY);
	mem.SelectObject(oldbmp);
}

BOOL CSidebar::HitTestTab(CPoint point, int *tabOut)
{
	CRect rect;
	GetClientRect(&rect);
	int stripW = MulDiv(SIDEBAR_STRIP_BASEW, m_dpi, 96);
	if (point.x < 0 || point.x >= stripW) return(FALSE);
	int tabH = rect.Height() / SIDEBAR_TAB_COUNT;
	if (tabH < MulDiv(SIDEBAR_TAB_MINSIZEH, m_dpi, 96))
		tabH = MulDiv(SIDEBAR_TAB_MINSIZEH, m_dpi, 96);
	int tab = point.y / tabH;
	if (tab < 0 || tab >= SIDEBAR_TAB_COUNT) return(FALSE);
	*tabOut = tab;
	return(TRUE);
}

void CSidebar::OnLButtonDown(UINT nFlags, CPoint point)
{
	int tab;
	if (HitTestTab(point, &tab) && tab != m_active) {
		m_active = tab;
		ShowActivePanel();
		Invalidate(FALSE);
	}
	CWnd::OnLButtonDown(nFlags, point);
}

BOOL CSidebar::OnWndMsg(UINT message, WPARAM wParam, LPARAM lParam, LRESULT *pResult)
{
	if (message == 0x02E0 /* WM_DPICHANGED */) {
		RecreateGdiObjects();
		m_dpi = SM_GetWindowDpi(m_hWnd);
		LayoutPanels();
		Invalidate(FALSE);
	}
	return CWnd::OnWndMsg(message, wParam, lParam, pResult);
}

/////////////////////////////////////////////////////////////////////////////
// Refresh

void CSidebar::RefreshAll(void)
{
	RefreshDrives();
	RefreshTree();
	RefreshFavorites();
	RefreshRecent();
}

void CSidebar::RefreshDrives(void)
{
	DWORD drivemask = GetLogicalDrives();
	int i;

	m_drivesList.SetRedraw(FALSE);
	m_drivesList.DeleteAllItems();
	m_driveIcons.DeleteImageList();
	m_driveIcons.Create(SIDEBAR_ICON_PX, SIDEBAR_ICON_PX, ILC_COLOR32, 4, 8);
	m_drivesList.SetImageList(&m_driveIcons, LVSIL_SMALL);

	for (i = 0; i < 26; i++) {
		wchar_t root[8];
		SHFILEINFOW fi;
		UINT type;
		LVITEMW item;
		int image;

		if (!(drivemask & (1u << i))) continue;
		swprintf(root, 8, L"%c:\\", (wchar_t)(L'A' + i));
		type = GetDriveTypeW(root);
		if (type == DRIVE_UNKNOWN || type == DRIVE_NO_ROOT_DIR) continue;
		if (!SHGetFileInfoW(root, 0, &fi, sizeof(fi),
				SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_SMALLICON)) continue;
		image = m_driveIcons.Add(fi.hIcon);
		DestroyIcon(fi.hIcon);

		ZeroMemory(&item, sizeof(item));
		item.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_PARAM;
		item.iItem = m_drivesList.GetItemCount();
		item.pszText = fi.szDisplayName;
		item.iImage = image;
		item.lParam = i;	// drive letter index, for the scan handler
		m_drivesList.InsertItem(&item);
	}
	LayoutPanels();
	m_drivesList.SetRedraw(TRUE);
	m_drivesList.Invalidate(FALSE);
}

static BOOL FolderHasFolderChildrenStatic(CFolder *folder)
{
	unsigned int i;
	for (i = 0; i < folder->cur; i++)
		if (folder->children[i] != NULL) return(TRUE);
	return(FALSE);
}

BOOL CSidebar::FolderHasFolderChildren(CFolder *folder)
{
	return FolderHasFolderChildrenStatic(folder);
}

void CSidebar::InsertTreeLevel(HTREEITEM parent, CFolder *folder)
{
	TVITEMW item;
	TVINSERTSTRUCTW insert;
	unsigned int i;

	for (i = 0; i < folder->cur; i++) {
		CFolder *kid = folder->children[i];
		if (kid == NULL) continue;

		ZeroMemory(&item, sizeof(item));
		item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE
			| TVIF_PARAM | TVIF_CHILDREN;
		// The entry's own name lives in the parent's names[] array; indexing
		// the child's array with the parent's index read past its allocation
		// and handed garbage pointers to TreeView_InsertItem (crash.log
		// 0xC0000005 inside comctl32's item-text copy).
		item.pszText = folder->names[i];
		item.iImage = 0;
		item.iSelectedImage = 0;
		item.lParam = (LPARAM)kid;
		item.cChildren = FolderHasFolderChildrenStatic(kid);

		insert.hParent = parent;
		insert.hInsertAfter = TVI_LAST;
		insert.item = item;
		m_tree.InsertItem(&insert);
	}
}

void CSidebar::RefreshTree(void)
{
	CFolderTree *ft = (CFolderTree *)theApp.m_document;

	if (!m_created || m_hWnd == NULL) return;

	m_tree.SetRedraw(FALSE);
	m_updatingTree = 1;
	m_tree.DeleteAllItems();
	if (ft != NULL && ft->GetRoot() != NULL && ft->m_path.GetLength() > 0) {
		TVITEMW item;
		TVINSERTSTRUCTW insert;

		ZeroMemory(&item, sizeof(item));
		item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE
			| TVIF_PARAM | TVIF_CHILDREN;
		item.pszText = (wchar_t *)(LPCTSTR)ft->m_path;
		item.iImage = 0;
		item.iSelectedImage = 0;
		item.lParam = (LPARAM)ft->GetRoot();
		item.cChildren = FolderHasFolderChildrenStatic(ft->GetRoot());
		insert.hParent = NULL;
		insert.hInsertAfter = TVI_ROOT;
		insert.item = item;
		HTREEITEM hroot = m_tree.InsertItem(&insert);
		InsertTreeLevel(hroot, ft->GetRoot());
		m_tree.Expand(hroot, TVE_EXPAND);
	}
	m_updatingTree = 0;
	m_tree.SetRedraw(TRUE);
	m_tree.Invalidate(FALSE);
}

void CSidebar::RefreshFavorites(void)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	int i, n;

	if (app == NULL) return;
	m_favList.SetRedraw(FALSE);
	m_favList.DeleteAllItems();
	n = SM_PathListCount(app->m_settings.favorites);
	for (i = 0; i < n; i++) {
		wchar_t path[SM_PATHLIST_BUFSIZE];
		if (!SM_PathListGet(app->m_settings.favorites, i, path, SM_PATHLIST_BUFSIZE))
			continue;
		m_favList.InsertItem(i, path);
	}
	LayoutPanels();
	m_favList.SetRedraw(TRUE);
	m_favList.Invalidate(FALSE);
}

void CSidebar::RefreshRecent(void)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	int i, n;

	if (app == NULL) return;
	m_recentList.SetRedraw(FALSE);
	m_recentList.DeleteAllItems();
	n = SM_PathListCount(app->m_settings.recent);
	for (i = 0; i < n; i++) {
		wchar_t path[SM_PATHLIST_BUFSIZE];
		if (!SM_PathListGet(app->m_settings.recent, i, path, SM_PATHLIST_BUFSIZE))
			continue;
		m_recentList.InsertItem(i, path);
	}
	LayoutPanels();
	m_recentList.SetRedraw(TRUE);
	m_recentList.Invalidate(FALSE);
}

/////////////////////////////////////////////////////////////////////////////
// Interaction

void CSidebar::ScanPath(const wchar_t *path)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();

	if (app == NULL) return;
	app->ScanPath(path);
}

// Matches the Select Drive dialog: a click only selects the drive, and a
// double-click opens it (CDriveDialog::OnDriveDblClk -> OnFileOpen).
// Same item-data discipline as the Select Drive dialog: the item's lParam
// stores the drive letter index, validated before use.
static int GetDriveIndex(CListCtrl *list, int item)
{
	const DWORD_PTR driveIndex = list->GetItemData(item);
	if (driveIndex > static_cast<DWORD_PTR>('Z' - 'A')) {
		ASSERT(FALSE);
		return -1;
	}
	return static_cast<int>(driveIndex);
}

// Mirrors CDriveDialog::OnDriveDblClk: exactly one selected drive, resolved
// through GetDriveIndex, then scanned.
void CSidebar::OnDrivesDblClk(NMHDR *hdr, LRESULT *result)
{
	if (m_drivesList.GetSelectedCount() != 1) return;

	int i, max = m_drivesList.GetItemCount();
	for (i = 0; i < max; i++) {
		if (m_drivesList.GetItemState(i, LVIS_SELECTED)) {
			int drive = GetDriveIndex(&m_drivesList, i);
			if (drive < 0) { *result = 0; return; }

			wchar_t root[8];
			swprintf(root, 8, L"%c:\\", (wchar_t)(L'A' + drive));

			// The drive list was built at startup (and on device changes): a
			// drive can still be unplugged / disconnected / not-ready at
			// double-click time.  Probe it first; on failure refresh the list
			// so the dead entry goes away, and tell the user which drive it
			// was.
			if (GetFileAttributesW(root) == INVALID_FILE_ATTRIBUTES) {
				RefreshDrives();
				CString message;
				message.Format(CurLang->drive_not_ready_format,
					(wchar_t)(L'A' + drive));
				AfxMessageBox(message, MB_OK | MB_ICONEXCLAMATION);
				*result = 0;
				return;
			}

			ScanPath(root);
		}
	}
	*result = 0;
}

static int ClickedPathFromList(CListCtrl *list, LPNMITEMACTIVATE click,
	wchar_t *out, int cap)
{
	if (click->iItem < 0 || out == NULL || cap <= 0) return 0;
	out[0] = 0;
	list->GetItemText(click->iItem, 0, out, cap);
	return out[0] != 0;
}

void CSidebar::OnFavoritesClick(NMHDR *hdr, LRESULT *result)
{
	LPNMITEMACTIVATE click = (LPNMITEMACTIVATE)hdr;
	wchar_t path[SM_PATHLIST_BUFSIZE];
	if (ClickedPathFromList(&m_favList, click, path, SM_PATHLIST_BUFSIZE))
		ScanPath(path);
	*result = 0;
}

void CSidebar::OnRecentClick(NMHDR *hdr, LRESULT *result)
{
	LPNMITEMACTIVATE click = (LPNMITEMACTIVATE)hdr;
	wchar_t path[SM_PATHLIST_BUFSIZE];
	if (ClickedPathFromList(&m_recentList, click, path, SM_PATHLIST_BUFSIZE))
		ScanPath(path);
	*result = 0;
}

void CSidebar::OnTreeSelChanged(NMHDR *hdr, LRESULT *result)
{
	NMTREEVIEW *nm = (NMTREEVIEW *)hdr;
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	CFolderView *view;

	if (m_updatingTree) return;
	if (app == NULL || app->m_view == NULL) return;
	CFolder *folder = (CFolder *)m_tree.GetItemData(nm->itemNew.hItem);
	if (folder == NULL) return;
	view = (CFolderView *)app->m_view;
	view->ZoomToFolder(folder);
	*result = 0;
}

void CSidebar::OnTreeExpanded(NMHDR *hdr, LRESULT *result)
{
	NMTREEVIEW *nm = (NMTREEVIEW *)hdr;
	HTREEITEM hitem;
	CFolder *folder;

	if (m_updatingTree) return;
	if (nm->action != TVE_EXPAND) return;
	hitem = nm->itemNew.hItem;
	if (m_tree.ItemHasChildren(hitem)) return;
	folder = (CFolder *)m_tree.GetItemData(hitem);
	if (folder == NULL) return;
	m_tree.SetRedraw(FALSE);
	InsertTreeLevel(hitem, folder);
	m_tree.SetRedraw(TRUE);
	*result = 0;
}

void CSidebar::FavoriteAddCurrent(void)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	CFolderTree *ft;

	if (app == NULL) return;
	ft = (CFolderTree *)app->m_document;
	if (ft == NULL || ft->m_path.GetLength() == 0) return;
	SM_PathListAdd(app->m_settings.favorites, SM_PATHLIST_BUFSIZE,
		ft->m_path, SIDEBAR_FAVORITES_MAX);
	RefreshFavorites();
}

static BOOL RemoveSelectedFromList(CListCtrl *list, wchar_t *store, int storecap)
{
	int sel = list->GetSelectionMark();
	if (sel < 0) return(FALSE);
	return(SM_PathListRemoveAt(store, storecap, sel) ? TRUE : FALSE);
}

void CSidebar::FavoriteRemoveSelected(void)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	if (app == NULL) return;
	if (RemoveSelectedFromList(&m_favList, app->m_settings.favorites, SM_PATHLIST_BUFSIZE))
		RefreshFavorites();
}

void CSidebar::RecentRemoveSelected(void)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	if (app == NULL) return;
	if (RemoveSelectedFromList(&m_recentList, app->m_settings.recent, SM_PATHLIST_BUFSIZE))
		RefreshRecent();
}

void CSidebar::OnContextMenu(CWnd *wnd, CPoint point)
{
	CSpaceMonger *app = (CSpaceMonger *)AfxGetApp();
	HMENU menu;
	BOOL favRemoveOK, recentRemoveOK;

	if (app == NULL || app->m_mainframe == NULL) return;
	favRemoveOK = m_favList.GetSelectionMark() >= 0;
	recentRemoveOK = m_recentList.GetSelectionMark() >= 0;

	if (wnd == &m_favList) {
		menu = ::CreatePopupMenu();
		::AppendMenuW(menu, MF_STRING, ID_SIDEBAR_FAV_ADD, CurLang->favorites_add);
		::AppendMenuW(menu, MF_STRING | (favRemoveOK ? 0 : MF_GRAYED),
			ID_SIDEBAR_FAV_REMOVE, CurLang->favorites_remove);
		::TrackPopupMenuEx(menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON,
			point.x, point.y, app->m_mainframe->m_hWnd, NULL);
		::DestroyMenu(menu);
	}
	else if (wnd == &m_recentList) {
		menu = ::CreatePopupMenu();
		::AppendMenuW(menu, MF_STRING | (recentRemoveOK ? 0 : MF_GRAYED),
			ID_SIDEBAR_RECENT_REMOVE, CurLang->recent_remove);
		::TrackPopupMenuEx(menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON,
			point.x, point.y, app->m_mainframe->m_hWnd, NULL);
		::DestroyMenu(menu);
	}
}
