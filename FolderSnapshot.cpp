#include "FolderSnapshot.h"
#include "Folder.h"
#include "FolderEntryArrays.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <new>
#include <vector>

namespace {

const char kSnapshotMagic[8] = { 'S', 'M', 'S', 'N', 'A', 'P', '1', '\0' };
const ui32 kSnapshotVersion = 1;
const ui32 kMaxNameChars = 32768;			// Long paths stay far below this
const ui64 kMaxEntriesPerFolder = 16u * 1024 * 1024;
const ui64 kMaxTotalEntries = 256u * 1024 * 1024;
const unsigned int kMaxDepth = 512;			// Scans stop at depth 128
const size_t kBufferSize = 256 * 1024;

class SnapshotWriter {
public:
	explicit SnapshotWriter(FILE *file)
		: m_file(file), m_ok(true), m_used(0) { m_buffer.resize(kBufferSize); }

	bool ok() const { return m_ok; }

	void U8(ui8 value) { Raw(&value, sizeof(value)); }
	void U32(ui32 value) { Raw(&value, sizeof(value)); }
	void U64(ui64 value) { Raw(&value, sizeof(value)); }
	void Bytes(const void *data, size_t length)
	{
		if (length > 0) Raw(data, length);
	}

	bool Finish()
	{
		if (m_ok && !Flush()) m_ok = false;
		if (m_ok && fflush(m_file) != 0) m_ok = false;
		return m_ok;
	}

private:
	void Raw(const void *data, size_t length)
	{
		if (!m_ok) return;

		const char *src = (const char *)data;
		while (length > 0) {
			if (m_used == m_buffer.size() && !Flush()) return;
			size_t space = m_buffer.size() - m_used;
			size_t take = length < space ? length : space;
			memcpy(&m_buffer[m_used], src, take);
			m_used += take;
			src += take;
			length -= take;
		}
	}

	bool Flush()
	{
		if (m_used > 0 && fwrite(&m_buffer[0], 1, m_used, m_file) != m_used) {
			m_ok = false;
			return false;
		}
		m_used = 0;
		return true;
	}

	FILE *m_file;
	bool m_ok;
	std::vector<char> m_buffer;
	size_t m_used;
};

class SnapshotReader {
public:
	explicit SnapshotReader(FILE *file)
		: m_file(file), m_pos(0), m_avail(0), m_ioError(false) { m_buffer.resize(kBufferSize); }

	bool U8(ui8 *value) { return Bytes(value, sizeof(*value)); }
	bool U32(ui32 *value) { return Bytes(value, sizeof(*value)); }
	bool U64(ui64 *value) { return Bytes(value, sizeof(*value)); }

	bool Bytes(void *data, size_t length)
	{
		char *dest = (char *)data;
		while (length > 0) {
			if (m_pos == m_avail && !Fill()) return false;
			size_t available = m_avail - m_pos;
			size_t take = length < available ? length : available;
			memcpy(dest, &m_buffer[m_pos], take);
			m_pos += take;
			dest += take;
			length -= take;
		}
		return true;
	}

	// True when the stream ended cleanly at an entry boundary.  Used only for
	// diagnostics; a truncated stream inside a record is a format error.
	bool ioError() const { return m_ioError; }

private:
	bool Fill()
	{
		m_pos = 0;
		m_avail = fread(&m_buffer[0], 1, m_buffer.size(), m_file);
		if (m_avail == 0) {
			m_ioError = ferror(m_file) != 0;
			return false;
		}
		return true;
	}

	FILE *m_file;
	std::vector<char> m_buffer;
	size_t m_pos, m_avail;
	bool m_ioError;
};

bool WriteWString(SnapshotWriter &writer, const wchar_t *string)
{
	size_t length = (string != NULL) ? wcslen(string) : 0;
	if (length > 0xFFFFFFFFu) return false;
	writer.U32((ui32)length);
	writer.Bytes(string, length * sizeof(wchar_t));
	return writer.ok();
}

bool WriteFolder(SnapshotWriter &writer, const CFolder *folder, unsigned int depth)
{
	if (depth > kMaxDepth) return false;
	writer.U32((ui32)folder->cur);
	if (!writer.ok()) return false;

	for (unsigned int i = 0; i < folder->cur; i++) {
		bool isFolder = folder->children[i] != NULL;
		writer.U8(isFolder ? 1 : 0);

		const wchar_t *name = folder->names[i] != NULL ? folder->names[i] : L"";
		if (!WriteWString(writer, name)) return false;

		writer.U64(folder->sizes[i]);
		writer.U64(folder->actualsizes[i]);
		writer.U64(folder->times[i]);
		if (!writer.ok()) return false;

		if (isFolder && !WriteFolder(writer, folder->children[i], depth + 1))
			return false;
	}

	return writer.ok();
}

// Reads a structural error from the stream: a genuine I/O failure is reported
// as such, everything else (EOF mid-record) as a damaged snapshot.
int ReadStructureError(const SnapshotReader &reader)
{
	return reader.ioError() ? FOLDER_SNAPSHOT_ERR_READ : FOLDER_SNAPSHOT_ERR_FORMAT;
}

bool ReadWString(SnapshotReader &reader, std::wstring &string)
{
	ui32 length;
	if (!reader.U32(&length)) return false;
	if (length > kMaxNameChars) return false;

	string.resize(length);
	if (length > 0 && !reader.Bytes(&string[0], (size_t)length * sizeof(wchar_t)))
		return false;
	return true;
}

wchar_t *ReadArenaName(SnapshotReader &reader, CStringArena &arena, int *error)
{
	ui32 length;
	if (!reader.U32(&length) || length > kMaxNameChars) {
		*error = FOLDER_SNAPSHOT_ERR_FORMAT;
		return NULL;
	}

	wchar_t *name = arena.Allocate((size_t)length + 1);
	if (name == NULL) {
		*error = FOLDER_SNAPSHOT_ERR_MEMORY;
		return NULL;
	}

	if (length > 0 && !reader.Bytes(name, (size_t)length * sizeof(wchar_t))) {
		*error = ReadStructureError(reader);
		return NULL;
	}
	name[length] = 0;
	return name;
}

CFolder *ReadFolder(SnapshotReader &reader, CStringArena &arena,
	ui64 &totalEntries, unsigned int depth, int *error)
{
	if (depth > kMaxDepth) {
		*error = FOLDER_SNAPSHOT_ERR_FORMAT;
		return NULL;
	}

	ui32 count;
	if (!reader.U32(&count)) {
		*error = ReadStructureError(reader);
		return NULL;
	}
	if ((ui64)count > kMaxEntriesPerFolder
		|| totalEntries + (ui64)count > kMaxTotalEntries) {
		*error = FOLDER_SNAPSHOT_ERR_FORMAT;
		return NULL;
	}

	CFolder *folder = new (std::nothrow) CFolder();
	if (folder == NULL) {
		*error = FOLDER_SNAPSHOT_ERR_MEMORY;
		return NULL;
	}

	if (count > 0) {
		CFolderEntryArrays arrays;
		if (!SM_AllocateFolderEntryArrays(&arrays, count)) {
			delete folder;
			*error = FOLDER_SNAPSHOT_ERR_MEMORY;
			return NULL;
		}
		folder->names = arrays.names;
		folder->sizes = arrays.sizes;
		folder->actualsizes = arrays.actualsizes;
		folder->children = arrays.children;
		folder->times = arrays.times;
		folder->max = count;
	}

	for (unsigned int i = 0; i < count; i++) {
		ui8 kind;
		if (!reader.U8(&kind) || kind > 1) {
			*error = FOLDER_SNAPSHOT_ERR_FORMAT;
			delete folder;
			return NULL;
		}

		wchar_t *name = ReadArenaName(reader, arena, error);
		if (name == NULL) {
			delete folder;
			return NULL;
		}
		folder->names[i] = name;

		ui64 size, actualSize, time;
		if (!reader.U64(&size) || !reader.U64(&actualSize) || !reader.U64(&time)) {
			*error = ReadStructureError(reader);
			delete folder;
			return NULL;
		}
		folder->sizes[i] = size;
		folder->actualsizes[i] = actualSize;
		folder->times[i] = time;

		if (kind == 1) {
			CFolder *child = ReadFolder(reader, arena, totalEntries, depth + 1, error);
			if (child == NULL) {
				delete folder;
				return NULL;
			}
			child->parent = folder;
			child->parentindex = i;
			folder->children[i] = child;
			folder->size_children += size;
		}
		else {
			folder->children[i] = NULL;
			folder->size_self += size;
		}

		// Destructor coverage: only complete entries count as live.
		folder->cur = i + 1;
		totalEntries++;
	}

	return folder;
}

} // namespace

int SM_SaveFolderSnapshot(const wchar_t *file, const CFolder *root,
	const FolderSnapshotMeta &meta)
{
	if (file == NULL || file[0] == 0 || root == NULL) return FOLDER_SNAPSHOT_ERR_OPEN;

	FILE *stream = NULL;
	if (_wfopen_s(&stream, file, L"wb") != 0 || stream == NULL)
		return FOLDER_SNAPSHOT_ERR_OPEN;

	SnapshotWriter writer(stream);
	writer.Bytes(kSnapshotMagic, sizeof(kSnapshotMagic));
	writer.U32(kSnapshotVersion);
	writer.U32(0);
	WriteWString(writer, meta.rootPath.c_str());
	writer.U64(meta.clusterSize);
	writer.U64(meta.freeSpace);
	writer.U64(meta.usedSpace);
	writer.U64(meta.totalSpace);
	writer.U64(meta.numFiles);
	writer.U64(meta.numFolders);
	writer.U64(meta.fileSpace);

	bool written = writer.ok() && WriteFolder(writer, root, 0);
	if (written) writer.Finish();
	if (writer.ok() == false) written = false;

	int closeResult = fclose(stream);
	if (!written || closeResult != 0) return FOLDER_SNAPSHOT_ERR_WRITE;
	return FOLDER_SNAPSHOT_OK;
}

int SM_LoadFolderSnapshot(const wchar_t *file, CStringArena &arena,
	CFolder **outRoot, FolderSnapshotMeta *outMeta)
{
	if (outRoot != NULL) *outRoot = NULL;
	if (file == NULL || file[0] == 0 || outRoot == NULL) return FOLDER_SNAPSHOT_ERR_OPEN;

	FILE *stream = NULL;
	if (_wfopen_s(&stream, file, L"rb") != 0 || stream == NULL)
		return FOLDER_SNAPSHOT_ERR_OPEN;

	SnapshotReader reader(stream);
	char magic[sizeof(kSnapshotMagic)];
	ui32 version, reserved;

	if (!reader.Bytes(magic, sizeof(magic))
		|| memcmp(magic, kSnapshotMagic, sizeof(magic)) != 0) {
		fclose(stream);
		return FOLDER_SNAPSHOT_ERR_FORMAT;
	}
	if (!reader.U32(&version) || !reader.U32(&reserved)) {
		fclose(stream);
		return FOLDER_SNAPSHOT_ERR_FORMAT;
	}
	if (version != kSnapshotVersion) {
		fclose(stream);
		return FOLDER_SNAPSHOT_ERR_VERSION;
	}

	FolderSnapshotMeta meta;
	if (!ReadWString(reader, meta.rootPath)
		|| !reader.U64(&meta.clusterSize)
		|| !reader.U64(&meta.freeSpace)
		|| !reader.U64(&meta.usedSpace)
		|| !reader.U64(&meta.totalSpace)
		|| !reader.U64(&meta.numFiles)
		|| !reader.U64(&meta.numFolders)
		|| !reader.U64(&meta.fileSpace)) {
		fclose(stream);
		return FOLDER_SNAPSHOT_ERR_FORMAT;
	}

	ui64 totalEntries = 0;
	int error = FOLDER_SNAPSHOT_OK;
	CFolder *root = ReadFolder(reader, arena, totalEntries, 0, &error);
	fclose(stream);

	if (root == NULL) return error != FOLDER_SNAPSHOT_OK ? error : FOLDER_SNAPSHOT_ERR_FORMAT;

	*outRoot = root;
	if (outMeta != NULL) *outMeta = meta;
	return FOLDER_SNAPSHOT_OK;
}
