#ifndef FOLDERTREE_H
#define FOLDERTREE_H

#include "Folder.h"

#ifdef _AFX

#include <afxwin.h>

class CFolderTree : public CFreeDoc {
public:
	CFolderTree();
	virtual ~CFolderTree();

	BOOL LoadTree(const CString &path, BOOL includespace);
	void GetSpace(const CString &path);
	CFolder *GetRoot(void);

	// Replaces the in-memory tree with one loaded from a scan snapshot file.
	// Returns a FolderSnapshotResult; on failure the current tree is kept.
	int LoadSnapshot(const wchar_t *file);

	CFolder *SetCur(const CString &path);
	CFolder *GetCur(void);
	CFolder *Down(unsigned int index);
	CFolder *Up(void);

protected:
	CFolder *root, *cur;

public:
	CStringArena nameArena;
	CString m_path;
	ui64 freespace, usedspace, totalspace, clustersize;
	ui64 numfiles, numfolders;
	ui64 filespace;
	BOOL m_scanning;		// A LoadTree pass is running (blocks re-entrant scans)
};

#endif // _AFX

#endif // FOLDERTREE_H
