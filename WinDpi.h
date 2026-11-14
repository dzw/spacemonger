
#ifndef WINDPI_H
#define WINDPI_H

#include <windows.h>

// Per-monitor DPI lookup for the window, shared by the treemap view and the
// sidebar.  GetDpiForWindow is loaded dynamically so the code still runs on
// older Windows versions without the call.

inline UINT SM_GetWindowDpi(HWND hwnd)
{
	typedef UINT (WINAPI *GetDpiForWindowProc)(HWND);
	HMODULE hUser32 = GetModuleHandleA("user32.dll");
	if (hUser32 != NULL) {
		GetDpiForWindowProc pGetDpiForWindow = (GetDpiForWindowProc)GetProcAddress(hUser32, "GetDpiForWindow");
		if (pGetDpiForWindow != NULL && hwnd != NULL) {
			UINT dpi = pGetDpiForWindow(hwnd);
			if (dpi != 0) return dpi;
		}
	}
	HDC hdc = ::GetDC(hwnd);
	UINT dpi = 96;
	if (hdc != NULL) {
		dpi = ::GetDeviceCaps(hdc, LOGPIXELSY);
		::ReleaseDC(hwnd, hdc);
	}
	return (dpi != 0) ? dpi : 96;
}

#endif
