
#ifndef CMDLINE_H
#define CMDLINE_H

#include <string.h>

// Command-line parser for SpaceMonger, modeled after the original 2.1 binary's
// usage ("spacemonger [options] [path|commands...]"), which was recovered from
// the binary's embedded usage text.  This parser is deliberately free of MFC
// and of the e.h/StdAfx.h type macros so it can be compiled headless into a
// test target.
//
// Fields use int/plain pointers instead of bool: StdAfx.h does "#define bool
// char" for the MFC build, and the header must keep identical layout and
// semantics under both that and a normal C++ compile.

struct SM_CommandLine {
	int show_help;				// -h / --help / -? was given
	int showcmd_override;		// -1 = none, else SW_HIDE/SW_SHOWMINIMIZED/SW_SHOWMAXIMIZED
	const wchar_t *config_path;	// -c / --config FILE (NULL when absent)
	const wchar_t *scan_path;	// first positional argument (NULL when absent)
	const wchar_t *bad_option;	// offending token when parsing failed, else NULL
};

inline void SM_ParseCommandLine(int argc, const wchar_t **argv, SM_CommandLine *out)
{
	int i;

	out->show_help = 0;
	out->showcmd_override = -1;
	out->config_path = NULL;
	out->scan_path = NULL;
	out->bad_option = NULL;

	for (i = 1; i < argc; i++) {
		const wchar_t *arg = argv[i];
		if (arg == NULL) continue;
		if (arg[0] == L'-' || arg[0] == L'/') {
			const wchar_t *name = arg + 1;
			if (name[0] == L'-') name++;	// accept both "-x" and "--xxx"
			if (!_wcsicmp(name, L"help") || !_wcsicmp(name, L"h") || !_wcsicmp(name, L"?")) {
				out->show_help = 1;
			}
			else if (!_wcsicmp(name, L"maximized")) {
				out->showcmd_override = SW_SHOWMAXIMIZED;
			}
			else if (!_wcsicmp(name, L"minimized")) {
				out->showcmd_override = SW_SHOWMINIMIZED;
			}
			else if (!_wcsicmp(name, L"hidden")) {
				out->showcmd_override = SW_HIDE;
			}
			else if (!_wcsicmp(name, L"config") || !_wcsicmp(name, L"c")) {
				if (i + 1 >= argc || argv[i + 1] == NULL || argv[i + 1][0] == 0) {
					out->bad_option = arg;
					return;
				}
				out->config_path = argv[++i];
			}
			else {
				out->bad_option = arg;
				return;
			}
		}
		else if (out->scan_path == NULL) {
			out->scan_path = arg;
		}
		else {
			// The original accepted further "commands"; this remake only
			// understands a single path, so anything else is an error.
			out->bad_option = arg;
			return;
		}
	}
}

// Shell-verb invocations quote %%1, so a path ending in a backslash (a drive
// root such as "C:\") arrives with the backslash escaping the closing quote:
// CommandLineToArgvW yields `C:"` and the scan never starts.  Windows file
// names cannot contain a quote, so a trailing quote is always that artifact.
// A bare drive spec ("C:") is also expanded, since GetFileAttributesW treats
// it as relative to that drive's current directory.
inline void SM_NormalizeScanPath(wchar_t *path)
{
	int len = (int)wcslen(path);

	if (len > 0 && path[len - 1] == L'"')
		path[--len] = 0;
	if (len == 2 && path[1] == L':' &&
		((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z'))) {
		path[2] = L'\\';
		path[3] = 0;
	}
}

#endif
