#include "../FolderSnapshot.h"
#include "../Folder.h"
#include "../TreemapLayout.h"

#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <vector>

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "CHECK failed: %s at %s:%d\n", #condition, __FILE__, __LINE__); \
			return 0; \
		} \
	} while (0)

static CFolder *BuildTree(CStringArena &arena)
{
	CFolder *sub = new CFolder();
	CHECK(sub->AddFileWithArena(arena, L"a.txt", 5, 10, 4096, 222));
	CHECK(sub->AddFileWithArena(arena, L"b.txt", 5, 20, 4096, 223));

	CFolder *root = new CFolder();
	CHECK(root->AddFileWithArena(arena, L"big.bin", 7, 1000, 4096, 111));
	CHECK(root->AddFolderWithArena(arena, L"sub", 3, sub, 333));
	CHECK(root->AddFileWithArena(arena, L"<<<<<<", 6, 500, 500, 444));
	root->Finalize();
	return root;
}

static int CompareFolders(const CFolder *expected, const CFolder *actual)
{
	CHECK(expected->cur == actual->cur);
	CHECK(expected->size_self == actual->size_self);
	CHECK(expected->size_children == actual->size_children);

	for (unsigned int i = 0; i < expected->cur; i++) {
		CHECK(actual->names[i] != NULL);
		CHECK(wcscmp(expected->names[i], actual->names[i]) == 0);
		CHECK(expected->sizes[i] == actual->sizes[i]);
		CHECK(expected->actualsizes[i] == actual->actualsizes[i]);
		CHECK(expected->times[i] == actual->times[i]);
		CHECK((expected->children[i] == NULL) == (actual->children[i] == NULL));

		if (expected->children[i] != NULL) {
			CHECK(actual->children[i]->parent == actual);
			CHECK(actual->children[i]->parentindex == i);
			if (!CompareFolders(expected->children[i], actual->children[i])) return 0;
		}
	}
	return 1;
}

static int snapshot_round_trip()
{
	wchar_t directory[MAX_PATH];
	wchar_t file[MAX_PATH];
	CHECK(GetTempPathW(MAX_PATH, directory) != 0);
	CHECK(GetTempFileNameW(directory, L"sm", 0, file) != 0);

	CStringArena savedArena;
	CFolder *saved = BuildTree(savedArena);

	FolderSnapshotMeta meta;
	meta.rootPath = L"C:\\Test";
	meta.clusterSize = 4096;
	meta.freeSpace = 100;
	meta.usedSpace = 200;
	meta.totalSpace = 300;
	meta.numFiles = 4;
	meta.numFolders = 2;
	meta.fileSpace = 1530;

	CHECK(SM_SaveFolderSnapshot(file, saved, meta) == FOLDER_SNAPSHOT_OK);

	CStringArena loadedArena;
	CFolder *loaded = NULL;
	FolderSnapshotMeta loadedMeta;
	CHECK(SM_LoadFolderSnapshot(file, loadedArena, &loaded, &loadedMeta) == FOLDER_SNAPSHOT_OK);
	CHECK(loaded != NULL);
	CHECK(loadedMeta.rootPath == L"C:\\Test");
	CHECK(loadedMeta.clusterSize == 4096);
	CHECK(loadedMeta.freeSpace == 100);
	CHECK(loadedMeta.usedSpace == 200);
	CHECK(loadedMeta.totalSpace == 300);
	CHECK(loadedMeta.numFiles == 4);
	CHECK(loadedMeta.numFolders == 2);
	CHECK(loadedMeta.fileSpace == 1530);
	CHECK(CompareFolders(saved, loaded));

	// The loaded tree must be layout-ready: the treemap walks sizes and
	// parent chains exactly as it does after a scan.
	TreemapConfig config;
	std::vector<TreemapNode> nodes;
	TreemapEngine::ComputeLayout(0, 0, 400, 300, loaded, 0, config, nodes);
	CHECK(!nodes.empty());

	delete saved;
	delete loaded;
	DeleteFileW(file);
	return 1;
}

static int truncated_snapshot_is_rejected()
{
	wchar_t directory[MAX_PATH];
	wchar_t file[MAX_PATH];
	CHECK(GetTempPathW(MAX_PATH, directory) != 0);
	CHECK(GetTempFileNameW(directory, L"sm", 0, file) != 0);

	CStringArena savedArena;
	CFolder *saved = BuildTree(savedArena);
	FolderSnapshotMeta meta;
	CHECK(SM_SaveFolderSnapshot(file, saved, meta) == FOLDER_SNAPSHOT_OK);

	FILE *input = NULL;
	CHECK(_wfopen_s(&input, file, L"rb") == 0 && input != NULL);
	char header[20];
	CHECK(fread(header, 1, sizeof(header), input) == sizeof(header));
	fclose(input);

	wchar_t truncated[MAX_PATH];
	CHECK(GetTempFileNameW(directory, L"sm", 0, truncated) != 0);
	FILE *output = NULL;
	CHECK(_wfopen_s(&output, truncated, L"wb") == 0 && output != NULL);
	CHECK(fwrite(header, 1, sizeof(header), output) == sizeof(header));
	fclose(output);

	CStringArena loadedArena;
	CFolder *loaded = NULL;
	int result = SM_LoadFolderSnapshot(truncated, loadedArena, &loaded, NULL);
	CHECK(result != FOLDER_SNAPSHOT_OK);
	CHECK(loaded == NULL);

	delete saved;
	DeleteFileW(file);
	DeleteFileW(truncated);
	return 1;
}

static int newer_version_is_rejected()
{
	wchar_t directory[MAX_PATH];
	wchar_t file[MAX_PATH];
	CHECK(GetTempPathW(MAX_PATH, directory) != 0);
	CHECK(GetTempFileNameW(directory, L"sm", 0, file) != 0);

	CStringArena savedArena;
	CFolder *saved = BuildTree(savedArena);
	FolderSnapshotMeta meta;
	CHECK(SM_SaveFolderSnapshot(file, saved, meta) == FOLDER_SNAPSHOT_OK);

	FILE *stream = NULL;
	CHECK(_wfopen_s(&stream, file, L"r+b") == 0 && stream != NULL);
	ui32 futureVersion = 99;
	CHECK(fseek(stream, 8, SEEK_SET) == 0);
	CHECK(fwrite(&futureVersion, sizeof(futureVersion), 1, stream) == 1);
	fclose(stream);

	CStringArena loadedArena;
	CFolder *loaded = NULL;
	CHECK(SM_LoadFolderSnapshot(file, loadedArena, &loaded, NULL) == FOLDER_SNAPSHOT_ERR_VERSION);
	CHECK(loaded == NULL);

	delete saved;
	DeleteFileW(file);
	return 1;
}

int main()
{
	if (!snapshot_round_trip()) return 1;
	if (!truncated_snapshot_is_rejected()) return 1;
	if (!newer_version_is_rejected()) return 1;
	return 0;
}
