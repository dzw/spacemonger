#include "stdafx.h"
#include "spacemonger.h"
#include "FolderTree.h"
#include "FolderView.h"
#include "MainFrm.h"
#include "AsyncScanEngine.h"
#include "FolderSnapshot.h"
#include "PathUtil.h"
#include "ScanAccounting.h"
#include "Lang.h"
#include "ScanStatusBar.h"
#include <cmath>

CFolderTree::CFolderTree()
{
	root = cur = NULL;
	freespace = usedspace = totalspace = 0;
	m_path = "";
	m_scanning = 0;
}

CFolderTree::~CFolderTree()
{
	if (root != NULL) delete root;
}

BOOL CFolderTree::LoadTree(const CString &path, BOOL includespace)
{
	if (path == "") return 1;

	// Exposed so command handlers can refuse to re-enter mid-scan.
	struct ScanningFlag {
		BOOL &flag;
		ScanningFlag(BOOL &f) : flag(f) { flag = 1; }
		~ScanningFlag() { flag = 0; }
	} scanningGuard(m_scanning);

	CMainFrame *frame = (CMainFrame *)theApp.m_mainframe;
	CScanStatusBar *status = NULL;
	if (frame != NULL && ::IsWindow(frame->m_hWnd)) {
		frame->ClearScanNotice();
		if (::IsWindow(frame->m_scanStatus.m_hWnd)) status = &frame->m_scanStatus;
	}

	if (status != NULL) status->BeginScan();

	m_path = path;
	GetSpace(path);
	if (root != NULL) { delete root; root = NULL; }
	nameArena.Reset();
	cur = NULL;
	filespace = 0;

	std::wstring widePath(path.GetString());
	std::wstring absPath = PathUtil::GetAbsolutePath(widePath);
	absPath = PathUtil::EnsureTrailingBackslash(absPath);
	wchar_t volumePath[MAX_PATH] = { 0 };
	bool isVolumeRoot = GetVolumePathNameW(absPath.c_str(), volumePath, _countof(volumePath))
		&& _wcsicmp(absPath.c_str(), volumePath) == 0;
	std::wstring preparedPath = PathUtil::PrepareLongPath(absPath);
	preparedPath = PathUtil::EnsureTrailingBackslash(preparedPath);
	BOOL aligned = (clustersize != 0 && (clustersize & (clustersize - 1)) == 0);

	AsyncScanEngine engine;
	if (!engine.StartScan(preparedPath, clustersize - 1, aligned)) {
		if (status != NULL) status->EndScan();
		return 0;
	}

	// Pumps pending messages; returns 0 if WM_QUIT arrived (scan is torn down).
	auto pumpMessages = [&]() -> BOOL {
		MSG msg;
		while (::PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
			if (msg.message == WM_QUIT) {
				engine.Cancel();
				engine.WaitForCompletion();
				if (status != NULL) status->EndScan();
				::PostQuitMessage((int)msg.wParam);
				return 0;
			}
			// Esc cancels the scan, like the old dialog's Cancel button.
			if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE
				&& status != NULL)
				status->cancelled = 1;
			// Route accelerator keys through MFC: the raw pump bypasses the
			// app's normal message loop.
			if (AfxGetApp() != NULL && AfxGetApp()->PreTranslateMessage(&msg))
				continue;
			::TranslateMessage(&msg);
			::DispatchMessage(&msg);
		}
		return 1;
	};

	DWORD last_ui_tick = 0;
	DWORD last_render_tick = 0;
	ui64 last_render_bytes = (ui64)-1;
	ui64 last_render_entries = (ui64)-1;
	while (engine.IsScanning()) {
		if (!pumpMessages()) return 0;

		if (status != NULL && status->cancelled) {
			engine.Cancel();
			break;
		}

		DWORD now = ::GetTickCount();
		if (now - last_ui_tick >= 50) {
			last_ui_tick = now;
			if (status != NULL) status->UpdateFromProgress(engine.GetProgress(), usedspace);
		}

		if (now - last_render_tick >= 250) {
			last_render_tick = now;
			CFolderView *fv = (CFolderView *)theApp.m_view;
			if (fv != NULL && ::IsWindow(fv->m_hWnd)) {
				// Re-walking and re-laying-out the tree stalls the workers
				// (it holds the tree lock), so skip it when nothing changed.
				ScanProgress progress = engine.GetProgress();
				ui64 entries = progress.numFiles + progress.numFolders;
				if (progress.bytesScanned != last_render_bytes || entries != last_render_entries) {
					last_render_bytes = progress.bytesScanned;
					last_render_entries = entries;
					// Free space belongs to the volume, not to a folder scan;
					// passing 0 keeps the live map consistent with the final
					// tree, which only adds it at a volume root.
					fv->UpdateLiveScanLayout(engine, totalspace, isVolumeRoot ? freespace : 0);
				}
			}
		}

		::Sleep(15);
	}

	// Keep pumping while the workers wind down so the UI stays responsive even
	// if one of them is stuck in a slow filesystem call.
	engine.RequestStop();
	while (!engine.IsFinished()) {
		if (!pumpMessages()) return 0;
		if (status != NULL && status->cancelled) engine.Cancel();
		::Sleep(10);
	}

	engine.WaitForCompletion();
	ScanProgress resultProgress = engine.GetProgress();

	if ((status != NULL && status->cancelled) || engine.IsCancelled() || resultProgress.isFailed) {
		// The view may still show the last live-scan frame; drop it so a
		// dead scan's half-built map doesn't linger on screen.
		CFolderView *fv = (CFolderView *)theApp.m_view;
		if (fv != NULL && ::IsWindow(fv->m_hWnd)) {
			fv->ClearLiveScanLayout();
		}
		if (root != NULL) { delete root; root = NULL; }
		nameArena.Reset();
		root = cur = NULL;
		freespace = usedspace = totalspace = 0;
		m_path = "";
		if (status != NULL) status->EndScan();
		if (resultProgress.isFailed) {
			CString message;
			message.Format(CurLang->scan_failed_path_format,
				path.GetString(), resultProgress.firstError);
			AfxMessageBox(message, MB_OK | MB_ICONEXCLAMATION);
		}
		return 0;
	}

	root = engine.DetachResult(nameArena);
	if (root == NULL) {
		nameArena.Reset();
		root = cur = NULL;
		freespace = usedspace = totalspace = 0;
		m_path = "";
		if (status != NULL) status->EndScan();
		return 0;
	}

	cur = root;
	ScanProgress finalProgress = engine.GetProgress();
	numfiles = finalProgress.numFiles;
	numfolders = finalProgress.numFolders;
	filespace = finalProgress.bytesScanned;

	if (status != NULL) status->UpdateFromProgress(finalProgress, usedspace);

	// SpaceMonger 2.1 only accounts for drive free space when the scan root is
	// the volume itself; a subfolder scan maps just the folder contents.
	if (includespace && isVolumeRoot
		&& !root->AddFileWithArena(nameArena, L"<<<<<<<<<<<<<<<<<<<<", 1, freespace, freespace, 0)) {
		delete root;
		nameArena.Reset();
		root = cur = NULL;
		freespace = usedspace = totalspace = 0;
		m_path = "";
		if (status != NULL) status->EndScan();
		return 0;
	}

	ui64 unaccountedSpace = ComputeUnaccountedSpace(usedspace, filespace);
	if (resultProgress.isPartial && isVolumeRoot && unaccountedSpace > 0) {
		std::wstring unavailableName = L"|";
		unavailableName += CurLang->scan_unavailable;
		if (!root->AddFileWithArena(nameArena, unavailableName.c_str(),
			(ui32)unavailableName.size(), unaccountedSpace, unaccountedSpace, 0)) {
			delete root;
			nameArena.Reset();
			root = cur = NULL;
			freespace = usedspace = totalspace = 0;
			m_path = "";
			if (status != NULL) status->EndScan();
			return 0;
		}
	}

	root->Finalize();
	if (status != NULL) status->EndScan();
	if (resultProgress.isPartial) {
		if (frame != NULL && ::IsWindow(frame->m_hWnd)) {
			frame->SetScanNotice(resultProgress.skippedDirectories,
				resultProgress.firstError, engine.GetSkippedDirectories());
		}
	}

	return 1;
}

int CFolderTree::LoadSnapshot(const wchar_t *file)
{
	if (file == NULL || file[0] == 0 || m_scanning)
		return FOLDER_SNAPSHOT_ERR_OPEN;

	// Load into a fresh arena first so a damaged file leaves the current tree
	// untouched.
	CStringArena newArena;
	CFolder *newRoot = NULL;
	FolderSnapshotMeta meta;
	int result = SM_LoadFolderSnapshot(file, newArena, &newRoot, &meta);
	if (result != FOLDER_SNAPSHOT_OK || newRoot == NULL)
		return result != FOLDER_SNAPSHOT_OK ? result : FOLDER_SNAPSHOT_ERR_FORMAT;

	if (root != NULL) delete root;
	root = cur = newRoot;
	nameArena.Reset();
	nameArena.Merge(newArena);
	m_path = meta.rootPath.c_str();
	clustersize = meta.clusterSize;
	freespace = meta.freeSpace;
	usedspace = meta.usedSpace;
	totalspace = meta.totalSpace;
	numfiles = meta.numFiles;
	numfolders = meta.numFolders;
	filespace = meta.fileSpace;
	return FOLDER_SNAPSHOT_OK;
}

void CFolderTree::GetSpace(const CString &path)
{
	DWORD SecPerClus = 0, BytesPerSec = 0, ClusPerDisk = 0, FreeClus = 0;
	ui64 oddfree = 0, total = 0, totalfree = 0;
	BOOL gotclusters;

	typedef BOOL (WINAPI *GetFreeDiskSpaceExFunc)(LPCTSTR pathname,
		ui64 *oddfree, ui64 *total, ui64 *totalfree);

	// First, compute the cluster size (which will be needed later)
	gotclusters = GetDiskFreeSpace(path, &SecPerClus, &BytesPerSec, &FreeClus, &ClusPerDisk);
	clustersize = gotclusters ? (ui64)BytesPerSec * (ui64)SecPerClus : 1;

	// Next, load in Kernel32 and use GetDiskFreeSpaceEx to find out
	// the size of the disk. If GetDiskFreeSpaceEx doesn't exist, then
	// fall back on the values from GetDiskFreeSpace.
	HINSTANCE hLibrary = LoadLibraryW(L"KERNEL32.DLL");
	GetFreeDiskSpaceExFunc getfreediskspaceex =
		hLibrary == NULL ? NULL : (GetFreeDiskSpaceExFunc)GetProcAddress(hLibrary, "GetDiskFreeSpaceExW");
	if (getfreediskspaceex != NULL && getfreediskspaceex(path, &oddfree, &total, &totalfree)) {
		freespace = totalfree;
		totalspace = total;
	}
	else if (gotclusters) {
		freespace = clustersize * (ui64)FreeClus;
		totalspace = clustersize * (ui64)ClusPerDisk;
	}
	else {
		freespace = totalspace = 0;
	}
	if (hLibrary != NULL) FreeLibrary(hLibrary);

	usedspace = totalspace - freespace;
}

CFolder *CFolderTree::GetRoot(void)
{
	return(root);
}

CFolder *CFolderTree::SetCur(const CString &path)
{
	return(cur);
}

CFolder *CFolderTree::GetCur(void)
{
	return(cur);
}

CFolder *CFolderTree::Down(unsigned int index)
{
	if (index < cur->cur) {
		CFolder *newfolder = cur->children[index];
		if (newfolder != NULL) {
			cur = newfolder;
			return(cur);
		}
	}
	return(NULL);
}

CFolder *CFolderTree::Up(void)
{
	if (cur != root) {
		cur = cur->parent;
		return(cur);
	}
	return(NULL);
}
