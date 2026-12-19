#pragma once
// The Win32 calls Mullion makes, for a macOS build without Wine (src/win32/win32.cpp). A HWND is an NSView*.
// What has no native counterpart fails and says so once with a [RED] line.
#include "windows_base.h"

// structures are returned through a pointer argument, as the Windows x64 ABI and Mullion's own code have it
#define WIDL_EXPLICIT_AGGREGATE_RETURNS
#undef DEFINE_ENUM_FLAG_OPERATORS
#ifdef __cplusplus
#define DEFINE_ENUM_FLAG_OPERATORS(T) extern "C++" { \
  constexpr T operator&(T a, T b) { return T(unsigned(a) & unsigned(b)); } \
  constexpr T operator|(T a, T b) { return T(unsigned(a) | unsigned(b)); } \
  constexpr T operator^(T a, T b) { return T(unsigned(a) ^ unsigned(b)); } \
  constexpr T operator~(T a) { return T(~unsigned(a)); } \
  inline T &operator&=(T &a, T b) { return a = a & b; } \
  inline T &operator|=(T &a, T b) { return a = a | b; } \
  inline T &operator^=(T &a, T b) { return a = a ^ b; } }
#else
#define DEFINE_ENUM_FLAG_OPERATORS(T)
#endif
#ifndef D3D12_ERROR_ADAPTER_NOT_FOUND
#define D3D12_ERROR_ADAPTER_NOT_FOUND ((HRESULT)0x887E0001)
#define D3D12_ERROR_DRIVER_VERSION_MISMATCH ((HRESULT)0x887E0002)
#endif

typedef int64_t LONG64, *PLONG64, *LPLONG64;
typedef uint64_t DWORD64, DWORDLONG, *PULONG64;
typedef int64_t LRESULT, LPARAM;
typedef uint64_t WPARAM;
typedef uint8_t BOOLEAN;
typedef uint16_t ATOM;
typedef int32_t NTSTATUS_;
typedef const WCHAR *PCWSTR;
typedef HANDLE HHOOK, HWINEVENTHOOK, HRGN, HGDIOBJ, HBRUSH, HICON, HCURSOR, HMENU;
typedef HANDLE DPI_AWARENESS_CONTEXT;
typedef SECURITY_ATTRIBUTES *LPSECURITY_ATTRIBUTES;

#define CALLBACK
#define APIENTRY
#define NTAPI
#define CDECL
#define __cdecl
#ifndef DECLSPEC_IMPORT
#define DECLSPEC_IMPORT
#endif
#define __declspec(x) __attribute__((visibility("default")))
#define INFINITE 0xffffffffu
#define CCHDEVICENAME 32
#define THREAD_PRIORITY_LOWEST (-2)
#define THREAD_PRIORITY_BELOW_NORMAL (-1)
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000
#define MEM_FREE 0x10000
#define MEM_WRITE_WATCH 0x200000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_WRITECOPY 0x08
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_GUARD 0x100
#define FILE_MAP_WRITE 2
#define FILE_MAP_READ 4
#define FILE_MAP_ALL_ACCESS 0xf001f
#define GENERIC_ALL 0x10000000u
#define EVENT_MODIFY_STATE 2
#define GET_MODULE_HANDLE_EX_FLAG_PIN 1
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 2
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 4
#define EVENT_SYSTEM_MINIMIZESTART 0x16
#define EVENT_SYSTEM_MINIMIZEEND 0x17
#define WINEVENT_INCONTEXT 4
#define OBJID_WINDOW 0
#define WH_GETMESSAGE 3
#define HC_ACTION 0
#define PM_REMOVE 1
#define WM_NULL 0
#define WM_SIZE 5
#define WM_SYSKEYDOWN 0x104
#define VK_RETURN 0x0d
#define KF_REPEAT 0x4000
#define KF_ALTDOWN 0x2000
#define GA_ROOT 2
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define WS_CHILD 0x40000000L
#define WS_EX_TOPMOST 8
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((DPI_AWARENESS_CONTEXT)-4)
#define DCX_CACHE 2
#define DIB_RGB_COLORS 0
#define BI_RGB 0
#define SRCCOPY 0xCC0020
#define COLORONCOLOR 3
#define RGN_AND 1
#define RGN_DIFF 4
#define CP_ACP 0
#define CP_UTF8 65001
#define ERROR_SUCCESS 0
#define ERROR_INVALID_HANDLE 6
#define ERROR_NOT_SUPPORTED 50
#define ERROR_ALREADY_EXISTS 183
#define E_ACCESSDENIED ((HRESULT)0x80070005)
#define E_UNEXPECTED ((HRESULT)0x8000FFFF)
#define E_HANDLE ((HRESULT)0x80070006)
#define E_ABORT ((HRESULT)0x80004004)
#define HRESULT_FROM_WIN32(x) ((HRESULT)(x) <= 0 ? (HRESULT)(x) : (HRESULT)(((x) & 0xffff) | 0x80070000))
#ifndef ARRAYSIZE
#define ARRAYSIZE(a) (sizeof(a) / sizeof(*(a)))
#endif
#ifndef MAKEFOURCC
#define MAKEFOURCC(a, b, c, d) ((DWORD)(BYTE)(a) | ((DWORD)(BYTE)(b) << 8) | ((DWORD)(BYTE)(c) << 16) | ((DWORD)(BYTE)(d) << 24))
#endif
#define LOWORD(x) ((WORD)((uint64_t)(x) & 0xffff))
#define HIWORD(x) ((WORD)(((uint64_t)(x) >> 16) & 0xffff))

typedef struct { DWORD dwOemId, dwPageSize; void *lpMinimumApplicationAddress, *lpMaximumApplicationAddress;
  uint64_t dwActiveProcessorMask; DWORD dwNumberOfProcessors, dwProcessorType, dwAllocationGranularity;
  WORD wProcessorLevel, wProcessorRevision; } SYSTEM_INFO;
typedef struct { void *BaseAddress, *AllocationBase; DWORD AllocationProtect; WORD PartitionId; SIZE_T RegionSize;
  DWORD State, Protect, Type; } MEMORY_BASIC_INFORMATION;
typedef struct { DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage;
  LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant; } BITMAPINFOHEADER;
typedef struct { BITMAPINFOHEADER bmiHeader; DWORD bmiColors[1]; } BITMAPINFO;
typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;
typedef struct W3Wait *PTP_WAIT;
typedef void *PTP_CALLBACK_INSTANCE;
typedef DWORD TP_WAIT_RESULT;
typedef struct { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef void (*PTP_WAIT_CALLBACK)(PTP_CALLBACK_INSTANCE, void *, PTP_WAIT, TP_WAIT_RESULT);
typedef LRESULT (*HOOKPROC)(int, WPARAM, LPARAM);
typedef void (*WINEVENTPROC)(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);
typedef INT_PTR (*FARPROC)();

#ifdef __cplusplus
extern "C" {
#endif
HANDLE GetCurrentProcess(void);
HANDLE GetCurrentThread(void);
DWORD GetCurrentProcessId(void);
DWORD GetCurrentThreadId(void);
DWORD GetLastError(void);
void SetLastError(DWORD);
BOOL ProcessIdToSessionId(DWORD, DWORD *);
BOOL SetThreadPriority(HANDLE, int);
void Sleep(DWORD);
BOOL QueryPerformanceCounter(LARGE_INTEGER *);
BOOL QueryPerformanceFrequency(LARGE_INTEGER *);
uint64_t GetTickCount64(void);
HANDLE CreateEventW(SECURITY_ATTRIBUTES *, BOOL manual, BOOL set, LPCWSTR name);
BOOL SetEvent(HANDLE);
BOOL ResetEvent(HANDLE);
HANDLE CreateSemaphoreW(SECURITY_ATTRIBUTES *, LONG count, LONG most, LPCWSTR name);
BOOL ReleaseSemaphore(HANDLE, LONG, LONG *);
BOOL CloseHandle(HANDLE);
BOOL DuplicateHandle(HANDLE, HANDLE, HANDLE, HANDLE *, DWORD, BOOL, DWORD);
DWORD WaitForSingleObject(HANDLE, DWORD ms);
PTP_WAIT CreateThreadpoolWait(PTP_WAIT_CALLBACK, void *, void *);
void SetThreadpoolWait(PTP_WAIT, HANDLE, FILETIME *);
int32_t NtSetEvent(HANDLE, void *);
int32_t NtClose(HANDLE);
int32_t NtDuplicateObject(HANDLE, HANDLE, HANDLE, HANDLE *, uint32_t, uint32_t, uint32_t);
void GetSystemInfo(SYSTEM_INFO *);
void *VirtualAlloc(void *, SIZE_T, DWORD, DWORD);
BOOL VirtualFree(void *, SIZE_T, DWORD);
SIZE_T VirtualQuery(const void *, MEMORY_BASIC_INFORMATION *, SIZE_T);
HANDLE CreateFileMappingA(HANDLE, SECURITY_ATTRIBUTES *, DWORD, DWORD, DWORD, LPCSTR);
HANDLE CreateFileMappingW(HANDLE, SECURITY_ATTRIBUTES *, DWORD, DWORD, DWORD, LPCWSTR);
HANDLE OpenFileMappingA(DWORD, BOOL, LPCSTR);
HANDLE OpenFileMappingW(DWORD, BOOL, LPCWSTR);
void *MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, SIZE_T);
BOOL UnmapViewOfFile(const void *);
HMODULE GetModuleHandleA(LPCSTR);
HMODULE GetModuleHandleW(LPCWSTR);
BOOL GetModuleHandleExW(DWORD, LPCWSTR, HMODULE *);
FARPROC GetProcAddress(HMODULE, LPCSTR);
BOOL DisableThreadLibraryCalls(HMODULE);
int WideCharToMultiByte(UINT, DWORD, const WCHAR *, int, char *, int, const char *, BOOL *);
BOOL GetClientRect(HWND, RECT *);
BOOL GetWindowRect(HWND, RECT *);
int MapWindowPoints(HWND, HWND, POINT *, UINT);
HWND GetAncestor(HWND, UINT);
HWND GetDesktopWindow(void);
LONG GetWindowLongW(HWND, int);
BOOL IsIconic(HWND);
BOOL IsWindow(HWND);
int GetSystemMetrics(int);
DPI_AWARENESS_CONTEXT SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT);
DWORD GetWindowThreadProcessId(HWND, DWORD *);
BOOL PostMessageW(HWND, UINT, WPARAM, LPARAM);
HHOOK SetWindowsHookExW(int, HOOKPROC, HINSTANCE, DWORD);
BOOL UnhookWindowsHookEx(HHOOK);
LRESULT CallNextHookEx(HHOOK, int, WPARAM, LPARAM);
HWINEVENTHOOK SetWinEventHook(DWORD, DWORD, HMODULE, WINEVENTPROC, DWORD, DWORD, UINT);
BOOL UnhookWinEvent(HWINEVENTHOOK);
HDC GetDCEx(HWND, HRGN, DWORD);
int ReleaseDC(HWND, HDC);
int SetStretchBltMode(HDC, int);
int StretchDIBits(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD);
HRGN CreateRectRgn(int, int, int, int);
HRGN CreateRectRgnIndirect(const RECT *);
int CombineRgn(HRGN, HRGN, HRGN, int);
DWORD GetRegionData(HRGN, DWORD, RGNDATA *);
BOOL DeleteObject(HGDIOBJ);
#ifdef __cplusplus
}
#define CreateEvent CreateEventW
#define CreateSemaphore CreateSemaphoreW
#define GetModuleHandle GetModuleHandleA
static inline LONG64 InterlockedIncrement64(LONG64 volatile *p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
static inline LONG64 InterlockedAdd64(LONG64 volatile *p, LONG64 v) { return __atomic_add_fetch(p, v, __ATOMIC_SEQ_CST); }
#endif
