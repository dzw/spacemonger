
#ifndef PATHLIST_H
#define PATHLIST_H

#include <windows.h>
#include <string.h>

// A fixed-capacity list of paths stored in a single '|' delimited wide-string
// buffer, newest item first.  '|' cannot legally appear in a Win32 path, so it
// makes a safe separator.  This backs the sidebar's Favorites and Recent lists,
// which persist through CCurrentSettings (registry REG_SZ / roving INI value).
//
// The functions are deliberately MFC-free and allocation-free (fixed buffers
// only) so they compile headless into a test target.

#define SM_PATHLIST_MAXCHARS	4000	// max chars in a serialized list, no NUL
#define SM_PATHLIST_MAXITEMS	16
#define SM_PATHLIST_BUFSIZE		(SM_PATHLIST_MAXCHARS + 2)

// Bounded copy helper (the strncpy family is deprecated in the MSVC CRT and
// every length here is already computed).
inline void SM_PathListCopyChars(wchar_t *dst, const wchar_t *src, int len)
{
	int i;
	for (i = 0; i < len; i++) dst[i] = src[i];
}

// Number of items currently in the list.  An empty buffer is an empty list.
inline int SM_PathListCount(const wchar_t *list)
{
	int count;
	const wchar_t *p;

	if (list == NULL || list[0] == 0) return 0;
	count = 1;
	for (p = list; *p; p++)
		if (*p == L'|') count++;
	return count;
}

// Copies item `index` (0-based, newest first) into `out` (at most cap chars
// including the terminator).  Returns 1 on success.
inline int SM_PathListGet(const wchar_t *list, int index, wchar_t *out, int cap)
{
	const wchar_t *p, *end;
	int len;

	if (list == NULL || out == NULL || cap <= 0 || index < 0) return 0;
	if (list[0] == 0) return 0;

	p = list;
	while (index > 0) {
		while (*p && *p != L'|') p++;
		if (*p == 0) return 0;
		p++;
		index--;
	}
	end = p;
	while (*end && *end != L'|') end++;
	len = (int)(end - p);
	if (len >= cap) len = cap - 1;
	SM_PathListCopyChars(out, p, len);
	out[len] = 0;
	return 1;
}

// Splits the list into at most maxitems (pointer,length) pairs.  Returns the
// number of items found.
inline int SM_PathListSplit(const wchar_t *list, const wchar_t *starts[], int lens[],
	int maxitems)
{
	int count = 0;
	const wchar_t *p = list;

	if (list == NULL || list[0] == 0 || starts == NULL || lens == NULL) return 0;
	while (*p && count < maxitems) {
		const wchar_t *end = p;
		while (*end && *end != L'|') end++;
		starts[count] = p;
		lens[count] = (int)(end - p);
		count++;
		p = (*end) ? end + 1 : end;
	}
	return count;
}

// Inserts `path` at the front of the list.  A duplicate (compared
// case-insensitively, like the shell treats paths) keeps its stored spelling
// and moves to the front instead of growing the list.  The list is trimmed to
// `maxitems` items; oldest items fall off the back first, and a list that
// would exceed its character budget loses its oldest entries until it fits.
// Returns 1 if the buffer changed.
inline int SM_PathListAdd(wchar_t *list, int listcap, const wchar_t *path, int maxitems)
{
	const wchar_t *starts[SM_PATHLIST_MAXITEMS];
	int lens[SM_PATHLIST_MAXITEMS];
	wchar_t fresh[SM_PATHLIST_MAXCHARS + 2];
	int count, i, freshLen = 0, plen, dup = -1, budget, changed;

	if (list == NULL || path == NULL || path[0] == 0 || listcap <= 0) return 0;
	plen = (int)wcslen(path);
	if (plen > SM_PATHLIST_MAXCHARS || plen >= listcap) return 0;

	count = SM_PathListSplit(list, starts, lens, SM_PATHLIST_MAXITEMS);
	for (i = 0; i < count; i++)
		if (lens[i] == plen && _wcsnicmp(starts[i], path, (size_t)plen) == 0)
			dup = i;

	// Front item: a duplicated entry keeps its stored spelling.
	if (dup >= 0) {
		SM_PathListCopyChars(fresh, starts[dup], lens[dup]);
		freshLen = lens[dup];
	} else {
		SM_PathListCopyChars(fresh, path, plen);
		freshLen = plen;
	}
	fresh[freshLen] = 0;

	budget = maxitems - 1;
	for (i = 0; i < count; i++) {
		if (i == dup) continue;
		if (budget <= 0) break;
		if (freshLen + 1 + lens[i] > SM_PATHLIST_MAXCHARS)
			break;		// character budget exhausted: oldest entries go first
		fresh[freshLen++] = L'|';
		SM_PathListCopyChars(fresh + freshLen, starts[i], lens[i]);
		freshLen += lens[i];
		fresh[freshLen] = 0;
		budget--;
	}

	changed = (wcscmp(list, fresh) != 0);
	if ((int)wcslen(fresh) < listcap) {
		SM_PathListCopyChars(list, fresh, (int)wcslen(fresh) + 1);
	}
	return changed;
}

// Removes the item at `index` (0-based, newest first).  Returns 1 if the
// buffer changed.
inline int SM_PathListRemoveAt(wchar_t *list, int listcap, int index)
{
	const wchar_t *starts[SM_PATHLIST_MAXITEMS];
	int lens[SM_PATHLIST_MAXITEMS];
	wchar_t fresh[SM_PATHLIST_MAXCHARS + 2];
	int count, i, freshLen = 0;

	if (list == NULL || listcap <= 0) return 0;
	count = SM_PathListSplit(list, starts, lens, SM_PATHLIST_MAXITEMS);
	if (index < 0 || index >= count) return 0;

	fresh[0] = 0;
	for (i = 0; i < count; i++) {
		if (i == index) continue;
		if (freshLen > 0) fresh[freshLen++] = L'|';
		SM_PathListCopyChars(fresh + freshLen, starts[i], lens[i]);
		freshLen += lens[i];
		fresh[freshLen] = 0;
	}

	if (wcscmp(list, fresh) == 0) return 0;
	if ((int)wcslen(fresh) < listcap) {
		SM_PathListCopyChars(list, fresh, (int)wcslen(fresh) + 1);
	}
	return 1;
}

#endif
