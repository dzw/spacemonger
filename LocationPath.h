#ifndef LOCATIONPATH_H
#define LOCATIONPATH_H

#include <windows.h>
#include <wchar.h>

// Turns whatever the user typed into the Location bar into a path the scanner
// can be handed.  Deliberately MFC-free (like PathList.h) so it compiles
// headless into a test target; it does need ExpandEnvironmentStringsW, which
// is why this header pulls in <windows.h> itself.

#define SM_LOCATIONPATH_MAX		4096

// Trims surrounding blanks, strips one pair of surrounding quotes (Explorer's
// "Copy as path" adds them), converts forward slashes to backslashes, expands
// %ENVIRONMENT% variables, and gives a bare drive ("C:") its trailing
// backslash.  `out` always receives a terminated string.  Returns 1 when the
// result is a non-empty path.
inline int SM_NormalizeLocationPath(const wchar_t *text, wchar_t *out, int cap)
{
	int len, i;

	if (text == NULL || out == NULL || cap < 8) return 0;

	out[0] = 0;

	while (*text == L' ' || *text == L'\t') text++;
	len = (int)wcslen(text);
	while (len > 0 && (text[len - 1] == L' ' || text[len - 1] == L'\t')) len--;

	if (len >= 2) {
		wchar_t first = text[0];
		wchar_t last = text[len - 1];
		if ((first == L'"' && last == L'"') || (first == L'\'' && last == L'\'')) {
			text++;
			len -= 2;
		}
	}

	if (len <= 0 || len >= cap) return 0;

	for (i = 0; i < len; i++)
		out[i] = (text[i] == L'/') ? L'\\' : text[i];
	out[len] = 0;

	if (wcschr(out, L'%') != NULL) {
		wchar_t expanded[SM_LOCATIONPATH_MAX];
		DWORD needed = ExpandEnvironmentStringsW(out, expanded, SM_LOCATIONPATH_MAX);
		if (needed > 0 && needed <= SM_LOCATIONPATH_MAX
			&& (int)wcslen(expanded) < cap) {
			wcscpy_s(out, (size_t)cap, expanded);
		}
	}

	len = (int)wcslen(out);
	if (len == 2 && out[1] == L':' && len + 1 < cap) {
		out[2] = L'\\';
		out[3] = 0;
	}

	return(out[0] != 0);
}

#endif
