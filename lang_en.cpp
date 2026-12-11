
#include "stdafx.h"
#include "SpaceMonger.h"
#include "lang.h"

LangEntry Langs[] = {
	{ "us", L"English (US)", &LangUs },
	{ "uk", L"English (UK/Aust.)", &LangUk },
	{ "fr", L"Français (Nationale)", &LangFr },
	{ NULL, NULL, NULL },
};

Lang *CurLang = &LangUs;

/////////////////////////////////////////////////////////////////////////////

static const wchar_t *densitynames[] = {
	L"Too Few Files", L"Very Few Files", L"Normal", L"Lots of Files",
	L"Very Many Files", L"Too Many Files",
};

static const wchar_t *uscolornames[] = {
	L"Rainbow", L"Windows Colors", L"White", L"Light Gray", L"Dark Gray",
	L"Red", L"Orange", L"Yellow", L"Green", L"Aqua", L"Blue", L"Violet",
};

static const wchar_t *monthnames[] = {
	L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun",
	L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec",
};

static const wchar_t *attribnames[] = {
	L"Arch", L"Compress", L"Folder", L"Encrypt", L"Hidden", L"Offline",
	L"Read-Only", L"Reparse-Pt", L"Sparse", L"System", L"Temp",
};

Lang LangUs = {
	IDR_TOOLBAR_EN,
	L"About SpaceMonger",
	L"THIS PROGRAM IS FREEWARE.",
	L"You may distribute this program freely.  Because this program is"
		L" free, the author cannot and will not assume responsibility"
		L" for this program's behavior.  There are no warranties of any"
		L" kind, expressed or implied, on this product.",
	L"An independently maintained continuation of the classic SpaceMonger.",
	L"Current maintainer: Johnny J. Andersen (Anderki.dk)",
	L"&Project website",
	L"&Report a bug",
	L"SpaceMonger could not open this URL:\n%s",
	L"OK", L"Cancel",
	L"bytes", L"Kb", L"Mb", L"Gb",
	L"<Free Space: %d.%d%%>",
	L"Zoom &In\t+", L"Zoom &Out\t-", L"Zoom To Fit\tCtrl+A, Shift-Z", L"Open\tEnter, O, Ctrl-O", L"Delete\tDel",
	L"&Open Drive...", L"Refresh\tF5, Shift-F5", L"&Show Free Space\tF",
	L"%lu.%01lu%%", L"%lu.%01lu %s",
	L"Total", L"Free", L"Files Total:", L"Folders Total:", L"Files Found:", L"Folders Found:",
	'.', ',',
	densitynames, uscolornames, monthnames, attribnames,
	L"Deleting...",
	L"Select Drive to View",
	L"Scanning Disk...",
	L"SpaceMonger Settings",
	L"File Layout", L"Density:", L"Bias:", L"Horz", L"Equal", L"Vert",
	L"Display Colors", L"Files", L"Folders",
	L"ToolTips", L"Show file-name-tips", L"Show file-info-tips", L"Delay:", L"msec",
	L"Full Path", L"Filename", L"Small Icon", L"Icon", L"Date / Time", L"File Size", L"Attributes",
	L"Miscellaneous Options",
	L"Auto Rescan on Delete", L"Disable \"Delete\" Command",
	L"Animated Zoom In / Zoom Out", L"Remember Window Position",
	L"Show Rollover Boxes",
	L"Properties\tAlt-Enter",
	L"The scan could not be completed (Windows error %lu).",
	L"Scan results are incomplete: %llu directories could not be fully scanned (first Windows error %lu). Sizes may be understated.",
	L"Scan completed with %llu folders skipped. Sizes may be understated.",
	L"Skipped: %llu",
	L"Scan details",
	L"%llu folders were skipped; showing %llu paths.",
	L"Copy paths",
	L"Unavailable (estimate)",
	L"&Map Network Drive...", L"&Disconnect Network Drive...",
	L"SpaceMonger: Emergency Mode",
	L"There was an error while starting SpaceMonger, and your saved"
		L" configuration appears to be damaged.\n\n"
		L"Yes:  Continue in Emergency Mode with default settings"
		L" (changes will not be saved).\n"
		L"No:  Close SpaceMonger.",
	L" (Emergency Mode)",
	L"Unrecognized or invalid command-line option:\n\"%s\"\n\n"
		L"Run SpaceMonger with --help for usage information.",
	L"SpaceMonger Command Line",
	L"Usage:  spacemonger [options] [path]\n\n"
		L"Options:\n"
		L"  -c, --config FILE     Store settings in FILE instead of the\n"
		L"                        registry or the default SpaceMonger.ini.\n"
		L"  --maximized           Start with the main window maximized.\n"
		L"  --minimized           Start with the main window minimized.\n"
		L"  --hidden              Start with the main window hidden.\n"
		L"  -h, --help            Display this help text and exit.\n\n"
		L"If a path is given, SpaceMonger will immediately scan the\n"
		L"drive or folder that it names.",
	L"SpaceMonger is unable to scan the path \"%s\".",
	L"Drives", L"Folder Tree", L"Favorites", L"Recent",
	L"&Add current location", L"&Remove", L"&Remove",
	L"Zoom To Container\t/, Ctrl+Z", L"Zoom Back\tBack, [", L"Zoom Forward\tCtrl+Back, ]",
	L"Open Container", L"Open in Notepad", L"Hide\tH",
	L"Copy/Move...\tC, M", L"Scan Folder\tCtrl+F5", L"Copy Names to Clipboard",
	L"Copy the selection into the chosen folder?\n\nYes = Copy\nNo = Move\nCancel = Abort",
	L"Cursor: select files and folders",
	L"Zoom to Region: drag a rectangle over a folder",
	L"Zoom Full", L"Zoom In",
	L"Not yet implemented",
	L"Zoom Out", L"Zoom In", L"Refresh",
	L"Show unscanned/hidden space — G", L"Show free space — F",
	L"Physical Map: Organize files by disk space used",
	L"Logical Map: Organize files by their apparent sizes",
	L"Union Map: Display every file exactly the same",
	L"Log Map: Display every file mostly the same, but large files slightly larger",
	L"Folder Map: Display folders large and files small",
	L"Drive %s: is not available right now. The drive list has been refreshed.",
	L"The scan of \"%s\" could not be completed (Windows error %lu).",
	L"Delete Permanently\tCtrl+Del",
	L"Location",
	L"Open in SpaceMongerAI",
	L"Add \"Open in SpaceMongerAI\" to Explorer menus",
	L"Save Scan Results...", L"Open Scan Results...",
	L"SpaceMonger Scan Results (*.smsnap)|*.smsnap|All Files (*.*)|*.*||",
	L"SpaceMonger could not save the scan results to:\n%s\n\n(error %d)",
	L"SpaceMonger could not open the scan results file:\n%s\n\n"
		L"The file may be damaged or from an incompatible version. (error %d)",
};

static const wchar_t *ukcolornames[] = {
	L"Rainbow", L"Windows Colours", L"White", L"Light Gray", L"Dark Gray",
	L"Red", L"Orange", L"Yellow", L"Green", L"Aqua", L"Blue", L"Violet",
};

Lang LangUk = {
	IDR_TOOLBAR_EN,
	L"About SpaceMonger",
	L"THIS PROGRAM IS FREEWARE.",
	L"You may distribute this program freely.  Because this program is"
		L" free, the author cannot and will not assume responsibility"
		L" for this program's behavior.  There are no warranties of any"
		L" kind, expressed or implied, on this product.",
	L"An independently maintained continuation of the classic SpaceMonger.",
	L"Current maintainer: Johnny J. Andersen (Anderki.dk)",
	L"&Project website",
	L"&Report a bug",
	L"SpaceMonger could not open this URL:\n%s",
	L"OK", L"Cancel",
	L"bytes", L"Kb", L"Mb", L"Gb",
	L"<Free Space: %d.%d%%>",
	L"Zoom &In\t+", L"Zoom &Out\t-", L"Zoom To Fit\tCtrl+A, Shift-Z", L"Open\tEnter, O, Ctrl-O", L"Delete\tDel",
	L"&Open Drive...", L"Refresh\tF5, Shift-F5", L"&Show Free Space\tF",
	L"%lu.%01lu%%", L"%lu.%01lu %s",
	L"Total", L"Free", L"Files Total:", L"Folders Total:", L"Files Found:", L"Folders Found:",
	'.', ',',
	densitynames, ukcolornames, monthnames, attribnames,
	L"Deleting...",
	L"Select Drive to View",
	L"Scanning Disk...",
	L"SpaceMonger Settings",
	L"File Layout", L"Density:", L"Bias:", L"Horz", L"Equal", L"Vert",
	L"Display Colours", L"Files", L"Folders",
	L"ToolTips", L"Show file-name-tips", L"Show file-info-tips", L"Delay:", L"msec",
	L"Full Path", L"Filename", L"Small Icon", L"Icon", L"Date / Time", L"File Size", L"Attributes",
	L"Miscellaneous Options",
	L"Auto Rescan on Delete", L"Disable \"Delete\" Command",
	L"Animated Zoom In / Zoom Out", L"Remember Window Position",
	L"Show Rollover Boxes",
	L"Properties\tAlt-Enter",
	L"The scan could not be completed (Windows error %lu).",
	L"Scan results are incomplete: %llu directories could not be fully scanned (first Windows error %lu). Sizes may be understated.",
	L"Scan completed with %llu folders skipped. Sizes may be understated.",
	L"Skipped: %llu",
	L"Scan details",
	L"%llu folders were skipped; showing %llu paths.",
	L"Copy paths",
	L"Unavailable (estimate)",
	L"&Map Network Drive...", L"&Disconnect Network Drive...",
	L"SpaceMonger: Emergency Mode",
	L"There was an error while starting SpaceMonger, and your saved"
		L" configuration appears to be damaged.\n\n"
		L"Yes:  Continue in Emergency Mode with default settings"
		L" (changes will not be saved).\n"
		L"No:  Close SpaceMonger.",
	L" (Emergency Mode)",
	L"Unrecognized or invalid command-line option:\n\"%s\"\n\n"
		L"Run SpaceMonger with --help for usage information.",
	L"SpaceMonger Command Line",
	L"Usage:  spacemonger [options] [path]\n\n"
		L"Options:\n"
		L"  -c, --config FILE     Store settings in FILE instead of the\n"
		L"                        registry or the default SpaceMonger.ini.\n"
		L"  --maximized           Start with the main window maximized.\n"
		L"  --minimized           Start with the main window minimized.\n"
		L"  --hidden              Start with the main window hidden.\n"
		L"  -h, --help            Display this help text and exit.\n\n"
		L"If a path is given, SpaceMonger will immediately scan the\n"
		L"drive or folder that it names.",
	L"SpaceMonger is unable to scan the path \"%s\".",
	L"Drives", L"Folder Tree", L"Favorites", L"Recent",
	L"&Add current location", L"&Remove", L"&Remove",
	L"Zoom To Container\t/, Ctrl+Z", L"Zoom Back\tBack, [", L"Zoom Forward\tCtrl+Back, ]",
	L"Open Container", L"Open in Notepad", L"Hide\tH",
	L"Copy/Move...\tC, M", L"Scan Folder\tCtrl+F5", L"Copy Names to Clipboard",
	L"Copy the selection into the chosen folder?\n\nYes = Copy\nNo = Move\nCancel = Abort",
	L"Cursor: select files and folders",
	L"Zoom to Region: drag a rectangle over a folder",
	L"Zoom Full", L"Zoom In",
	L"Not yet implemented",
	L"Zoom Out", L"Zoom In", L"Refresh",
	L"Show unscanned/hidden space — G", L"Show free space — F",
	L"Physical Map: Organize files by disk space used",
	L"Logical Map: Organize files by their apparent sizes",
	L"Union Map: Display every file exactly the same",
	L"Log Map: Display every file mostly the same, but large files slightly larger",
	L"Folder Map: Display folders large and files small",
	L"Drive %s: is not available right now. The drive list has been refreshed.",
	L"The scan of \"%s\" could not be completed (Windows error %lu).",
	L"Delete Permanently\tCtrl+Del",
	L"Location",
	L"Open in SpaceMongerAI",
	L"Add \"Open in SpaceMongerAI\" to Explorer menus",
	L"Save Scan Results...", L"Open Scan Results...",
	L"SpaceMonger Scan Results (*.smsnap)|*.smsnap|All Files (*.*)|*.*||",
	L"SpaceMonger could not save the scan results to:\n%s\n\n(error %d)",
	L"SpaceMonger could not open the scan results file:\n%s\n\n"
		L"The file may be damaged or from an incompatible version. (error %d)",
};

