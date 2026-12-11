#ifndef FOLDERSNAPSHOT_H
#define FOLDERSNAPSHOT_H

#ifdef bool
#pragma push_macro("bool")
#undef bool
#endif
#include <string>
#ifdef bool
#pragma pop_macro("bool")
#endif

#include "e.h"
#include "StringArena.h"

struct CFolder;

// On-disk scan snapshots: the whole CFolder tree plus the volume metadata the
// view needs, so a saved scan can be displayed again without touching the
// filesystem.  The store is deliberately free of MFC (like Folder.cpp) so it
// can be compiled headless into a test target.
//
// Layout (little-endian):
//   char[8]  magic "SMSNAP1\0"
//   ui32     version (currently 1)
//   ui32     reserved (0)
//   wstring  scanned root path
//   ui64     cluster size, free/used/total volume space
//   ui64     file count, folder count, scanned file bytes
//   folder   root folder (see below)
//
// folder:
//   ui32     entry count
//   entry[]  entries, already in CFolder's size-descending order
//
// entry:
//   ui8      kind (0 = file, 1 = folder)
//   ui32     name length in wchar_t units
//   wchar_t[] name (no terminator on disk)
//   ui64     logical size
//   ui64     allocated size
//   ui64     timestamp
//   folder   child folder (kind == 1 only)

enum FolderSnapshotResult {
	FOLDER_SNAPSHOT_OK = 0,
	FOLDER_SNAPSHOT_ERR_OPEN = 1,		// The file could not be opened
	FOLDER_SNAPSHOT_ERR_READ = 2,		// I/O failure while reading
	FOLDER_SNAPSHOT_ERR_WRITE = 3,		// I/O failure while writing
	FOLDER_SNAPSHOT_ERR_FORMAT = 4,		// Damaged or truncated snapshot
	FOLDER_SNAPSHOT_ERR_VERSION = 5,	// Snapshot written by a newer version
	FOLDER_SNAPSHOT_ERR_MEMORY = 6,		// Out of memory while rebuilding
};

struct FolderSnapshotMeta {
	std::wstring rootPath;
	ui64 clusterSize;
	ui64 freeSpace;
	ui64 usedSpace;
	ui64 totalSpace;
	ui64 numFiles;
	ui64 numFolders;
	ui64 fileSpace;

	FolderSnapshotMeta()
		: clusterSize(0), freeSpace(0), usedSpace(0), totalSpace(0),
		  numFiles(0), numFolders(0), fileSpace(0) {}
};

// Writes the tree and metadata to file.  Returns a FolderSnapshotResult.
int SM_SaveFolderSnapshot(const wchar_t *file, const CFolder *root,
	const FolderSnapshotMeta &meta);

// Loads a snapshot into arena and returns the rebuilt root through *outRoot.
// On failure *outRoot is NULL and nothing needs to be freed by the caller.
// *outMeta (optional) receives the stored metadata.
int SM_LoadFolderSnapshot(const wchar_t *file, CStringArena &arena,
	CFolder **outRoot, FolderSnapshotMeta *outMeta);

#endif // FOLDERSNAPSHOT_H
