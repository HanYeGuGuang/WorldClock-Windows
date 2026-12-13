/* 手写的最小 Win32 声明(无 Windows SDK 头文件可用)。仅使用 Windows 7 已有的 API。
   API(...) 行同时被 gen_defs.py 解析,用来生成导入库,请保持格式不变。 */
#ifndef WIN_H
#define WIN_H
#define NULL ((void*)0)
#define TRUE 1
#define FALSE 0
typedef unsigned int UINT, DWORD;
typedef int INT, BOOL, LONG;
typedef unsigned short WORD, WCHAR;
typedef unsigned char BYTE;
typedef __UINTPTR_TYPE__ UINT_PTR, WPARAM, SOCKET;
typedef __INTPTR_TYPE__ LONG_PTR, LPARAM, LRESULT;
typedef void *HANDLE, *HWND, *HINSTANCE, *HDC, *HFONT, *HBRUSH, *HPEN, *HICON, *HCURSOR, *HMENU, *HBITMAP, *HGDIOBJ, *HKEY, *PVOID;
typedef const WCHAR *LPCWSTR;
typedef WCHAR *LPWSTR;
typedef unsigned int COLORREF;

typedef struct { LONG x, y; } POINT;
typedef struct { LONG left, top, right, bottom; } RECT;
typedef struct { DWORD lo, hi; } FILETIME;
typedef struct { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef struct {
    LONG Bias; WCHAR StandardName[32]; SYSTEMTIME StandardDate; LONG StandardBias;
    WCHAR DaylightName[32]; SYSTEMTIME DaylightDate; LONG DaylightBias;
} TIME_ZONE_INFORMATION;
typedef struct { LONG Bias, StandardBias, DaylightBias; SYSTEMTIME StandardDate, DaylightDate; } TZI_REG;
typedef LRESULT (__stdcall *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef DWORD (__stdcall *THREADPROC)(PVOID);
typedef struct {
    UINT cbSize, style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance;
    HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; LPCWSTR lpszMenuName, lpszClassName; HICON hIconSm;
} WNDCLASSEXW;
typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;
typedef struct { HDC hdc; BOOL fErase; RECT rcPaint; BOOL fRestore, fIncUpdate; BYTE rgbReserved[32]; } PAINTSTRUCT;
typedef struct { UINT cbSize, fMask; int nMin, nMax; UINT nPage; int nPos, nTrackPos; } SCROLLINFO;
typedef struct { POINT ptReserved, ptMaxSize, ptMaxPosition, ptMinTrackSize, ptMaxTrackSize; } MINMAXINFO;
typedef struct { short sin_family; unsigned short sin_port; unsigned int sin_addr; char sin_zero[8]; } SOCKADDR_IN;
typedef struct { char *h_name; char **h_aliases; short h_addrtype; short h_length; char **h_addr_list; } HOSTENT;

#define API(dll, ret, name, args)  __declspec(dllimport) ret __stdcall name args;
#define APIC(dll, ret, name, args) __declspec(dllimport) ret __cdecl name args;

/* kernel32 */
API(kernel32, HINSTANCE, GetModuleHandleW, (LPCWSTR))
API(kernel32, void, ExitProcess, (UINT))
API(kernel32, void, GetSystemTimeAsFileTime, (FILETIME*))
API(kernel32, BOOL, FileTimeToSystemTime, (const FILETIME*, SYSTEMTIME*))
API(kernel32, BOOL, SystemTimeToFileTime, (const SYSTEMTIME*, FILETIME*))
API(kernel32, BOOL, SystemTimeToTzSpecificLocalTime, (const TIME_ZONE_INFORMATION*, const SYSTEMTIME*, SYSTEMTIME*))
API(kernel32, DWORD, GetTimeZoneInformation, (TIME_ZONE_INFORMATION*))
API(kernel32, HANDLE, CreateThread, (PVOID, __SIZE_TYPE__, THREADPROC, PVOID, DWORD, DWORD*))
API(kernel32, BOOL, CloseHandle, (HANDLE))
API(kernel32, int, MultiByteToWideChar, (UINT, DWORD, const char*, int, LPWSTR, int))
/* advapi32 */
API(advapi32, LONG, RegOpenKeyExW, (HKEY, LPCWSTR, DWORD, DWORD, HKEY*))
API(advapi32, LONG, RegCreateKeyExW, (HKEY, LPCWSTR, DWORD, PVOID, DWORD, DWORD, PVOID, HKEY*, DWORD*))
API(advapi32, LONG, RegQueryValueExW, (HKEY, LPCWSTR, DWORD*, DWORD*, BYTE*, DWORD*))
API(advapi32, LONG, RegSetValueExW, (HKEY, LPCWSTR, DWORD, DWORD, const BYTE*, DWORD))
API(advapi32, LONG, RegCloseKey, (HKEY))
/* user32 */
API(user32, WORD, RegisterClassExW, (const WNDCLASSEXW*))
API(user32, HWND, CreateWindowExW, (DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, PVOID))
API(user32, BOOL, ShowWindow, (HWND, int))
API(user32, BOOL, UpdateWindow, (HWND))
API(user32, BOOL, DestroyWindow, (HWND))
API(user32, BOOL, GetMessageW, (MSG*, HWND, UINT, UINT))
API(user32, BOOL, TranslateMessage, (const MSG*))
API(user32, LRESULT, DispatchMessageW, (const MSG*))
API(user32, LRESULT, DefWindowProcW, (HWND, UINT, WPARAM, LPARAM))
API(user32, LRESULT, SendMessageW, (HWND, UINT, WPARAM, LPARAM))
API(user32, BOOL, PostMessageW, (HWND, UINT, WPARAM, LPARAM))
API(user32, void, PostQuitMessage, (int))
API(user32, UINT_PTR, SetTimer, (HWND, UINT_PTR, UINT, PVOID))
API(user32, BOOL, KillTimer, (HWND, UINT_PTR))
API(user32, BOOL, InvalidateRect, (HWND, const RECT*, BOOL))
API(user32, HDC, BeginPaint, (HWND, PAINTSTRUCT*))
API(user32, BOOL, EndPaint, (HWND, const PAINTSTRUCT*))
API(user32, BOOL, GetClientRect, (HWND, RECT*))
API(user32, HCURSOR, LoadCursorW, (HINSTANCE, LPCWSTR))
API(user32, HICON, LoadIconW, (HINSTANCE, LPCWSTR))
API(user32, BOOL, MoveWindow, (HWND, int, int, int, int, BOOL))
API(user32, int, SetScrollInfo, (HWND, int, const SCROLLINFO*, BOOL))
API(user32, BOOL, GetScrollInfo, (HWND, int, SCROLLINFO*))
API(user32, int, FillRect, (HDC, const RECT*, HBRUSH))
API(user32, int, DrawTextW, (HDC, LPCWSTR, int, RECT*, UINT))
API(user32, HDC, GetDC, (HWND))
API(user32, int, ReleaseDC, (HWND, HDC))
API(user32, BOOL, SetProcessDPIAware, (void))
API(user32, int, MessageBoxW, (HWND, LPCWSTR, LPCWSTR, UINT))
APIC(user32, int, wsprintfW, (LPWSTR, LPCWSTR, ...))
/* gdi32 */
API(gdi32, HFONT, CreateFontW, (int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR))
API(gdi32, HBRUSH, CreateSolidBrush, (COLORREF))
API(gdi32, HPEN, CreatePen, (int, int, COLORREF))
API(gdi32, HGDIOBJ, SelectObject, (HDC, HGDIOBJ))
API(gdi32, HGDIOBJ, GetStockObject, (int))
API(gdi32, BOOL, DeleteObject, (HGDIOBJ))
API(gdi32, int, SetBkMode, (HDC, int))
API(gdi32, COLORREF, SetTextColor, (HDC, COLORREF))
API(gdi32, BOOL, RoundRect, (HDC, int, int, int, int, int, int))
API(gdi32, HDC, CreateCompatibleDC, (HDC))
API(gdi32, HBITMAP, CreateCompatibleBitmap, (HDC, int, int))
API(gdi32, BOOL, BitBlt, (HDC, int, int, int, int, HDC, int, int, DWORD))
API(gdi32, BOOL, DeleteDC, (HDC))
API(gdi32, int, GetDeviceCaps, (HDC, int))
/* shell32 */
API(shell32, HINSTANCE, ShellExecuteW, (HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, int))
/* winhttp(Windows 7 自带;检查更新用) */
API(winhttp, HANDLE, WinHttpOpen, (LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD))
API(winhttp, BOOL, WinHttpSetTimeouts, (HANDLE, int, int, int, int))
API(winhttp, BOOL, WinHttpSetOption, (HANDLE, DWORD, PVOID, DWORD))
API(winhttp, HANDLE, WinHttpConnect, (HANDLE, LPCWSTR, DWORD, DWORD))
API(winhttp, HANDLE, WinHttpOpenRequest, (HANDLE, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, PVOID, DWORD))
API(winhttp, BOOL, WinHttpSendRequest, (HANDLE, LPCWSTR, DWORD, PVOID, DWORD, DWORD, UINT_PTR))
API(winhttp, BOOL, WinHttpReceiveResponse, (HANDLE, PVOID))
API(winhttp, BOOL, WinHttpQueryHeaders, (HANDLE, DWORD, LPCWSTR, PVOID, DWORD*, DWORD*))
API(winhttp, BOOL, WinHttpReadData, (HANDLE, PVOID, DWORD, DWORD*))
API(winhttp, BOOL, WinHttpCloseHandle, (HANDLE))
/* comctl32 */
API(comctl32, void, InitCommonControls, (void))
/* ws2_32 */
API(ws2_32, int, WSAStartup, (WORD, PVOID))
API(ws2_32, SOCKET, socket, (int, int, int))
API(ws2_32, int, closesocket, (SOCKET))
API(ws2_32, int, setsockopt, (SOCKET, int, int, const char*, int))
API(ws2_32, int, sendto, (SOCKET, const char*, int, int, const PVOID, int))
API(ws2_32, int, recvfrom, (SOCKET, char*, int, int, PVOID, int*))
API(ws2_32, HOSTENT*, gethostbyname, (const char*))

#define RGB(r,g,b) ((COLORREF)((r) | ((g) << 8) | ((b) << 16)))
#define LOWORD(l) ((WORD)((__UINTPTR_TYPE__)(l) & 0xffff))
#define HIWORD(l) ((WORD)(((__UINTPTR_TYPE__)(l) >> 16) & 0xffff))
#define MAKEINTRESOURCEW(i) ((LPCWSTR)(__UINTPTR_TYPE__)(WORD)(i))
#define HKEY_CURRENT_USER  ((HKEY)(__INTPTR_TYPE__)(int)0x80000001)
#define HKEY_LOCAL_MACHINE ((HKEY)(__INTPTR_TYPE__)(int)0x80000002)

enum {
    WM_CREATE = 0x1, WM_DESTROY = 0x2, WM_SIZE = 0x5, WM_PAINT = 0xF, WM_ERASEBKGND = 0x14,
    WM_GETMINMAXINFO = 0x24, WM_SETFONT = 0x30, WM_COMMAND = 0x111, WM_TIMER = 0x113,
    WM_VSCROLL = 0x115, WM_MOUSEWHEEL = 0x20A, WM_APP = 0x8000,
    WS_CHILD = 0x40000000, WS_VISIBLE = 0x10000000, WS_TABSTOP = 0x00010000, WS_VSCROLL = 0x00200000,
    WS_CLIPCHILDREN = 0x02000000, WS_OVERLAPPEDWINDOW = 0x00CF0000,
    CBS_DROPDOWNLIST = 3, CB_ADDSTRING = 0x143, CB_GETCURSEL = 0x147, CB_SETCURSEL = 0x14E, CBN_SELCHANGE = 1,
    BN_CLICKED = 0, SW_SHOW = 5, SB_VERT = 1, SB_LINEUP = 0, SB_LINEDOWN = 1, SB_PAGEUP = 2, SB_PAGEDOWN = 3,
    SB_THUMBPOSITION = 4, SB_THUMBTRACK = 5, SIF_RANGE = 1, SIF_PAGE = 2, SIF_POS = 4, SIF_TRACKPOS = 0x10, SIF_ALL = 0x17,
    DT_LEFT = 0, DT_RIGHT = 2, DT_VCENTER = 4, DT_WORDBREAK = 0x10, DT_SINGLELINE = 0x20, DT_NOPREFIX = 0x800,
    DT_END_ELLIPSIS = 0x8000, TRANSPARENT = 1, NULL_PEN = 8, LOGPIXELSX = 88, SRCCOPY = 0x00CC0020,
    KEY_READ = 0x20019, KEY_WRITE = 0x20006, KEY_WOW64_64KEY = 0x100, REG_DWORD = 4,
    MB_YESNO = 4, MB_ICONINFORMATION = 0x40, MB_ICONQUESTION = 0x20, IDYES = 6, CP_UTF8 = 65001,
    IDC_ARROW = 32512, CS_HREDRAW = 2, CS_VREDRAW = 1
};
#define CW_USEDEFAULT ((int)0x80000000)
#endif
