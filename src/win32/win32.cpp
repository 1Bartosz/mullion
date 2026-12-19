// The Win32 calls Mullion makes, natively on macOS. See include/native/windows/win32_compat.h.
#include <windows.h>
#include "cocoa.h"
#include "host_handles.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <atomic>
#include <dlfcn.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/mach_vm.h>
#include <pthread/qos.h>
#include <sys/mman.h>
#include <unistd.h>

// the first call of something that is not here
#define RED() do { static std::atomic_flag said; if (!said.test_and_set()) fprintf(stderr, "[RED] w3win32: %s is not implemented\n", __func__); } while (0)

static thread_local DWORD last_error;

namespace {
constexpr uint32_t kMagic = 0x57334f42;
struct Object {
  uint32_t magic = kMagic;
  bool semaphore = false, manual = false;
  LONG count = 0, most = 1;
  std::atomic<int> references = 1;
  std::mutex mutex;
  std::condition_variable changed;
};
Object *object(HANDLE h) {
  auto o = static_cast<Object *>(h);
  if (!h || intptr_t(h) < 0 || (uintptr_t(h) & 7) || o->magic != kMagic) {
    last_error = ERROR_INVALID_HANDLE;
    return nullptr;
  }
  return o;
}
void release(Object *o) {
  if (--o->references == 0) {
    o->magic = 0;
    delete o;
  }
}
} // namespace

// the host's handles are small numbers, the objects here are pointers
static std::atomic<const W3HostHandles *> host;
static const W3HostHandles *of_host(HANDLE h) { return h && uintptr_t(h) < 1ull << 32 ? host.load() : nullptr; }

struct W3Wait {
  PTP_WAIT_CALLBACK callback;
  void *context;
  std::mutex mutex;
  std::condition_variable changed;
  HANDLE armed = nullptr;
};

extern "C" {
void w3win32_use_handles(const W3HostHandles *h) {
  if (h->size == sizeof *h) host = h; else fprintf(stderr, "[RED] w3win32: the host's handle table has another size\n");
}
HANDLE GetCurrentProcess() { return (HANDLE)-1; }
HANDLE GetCurrentThread() { return (HANDLE)-2; }
DWORD GetCurrentProcessId() { return getpid(); }
DWORD GetCurrentThreadId() {
  static thread_local DWORD id = [] { uint64_t t = 0; pthread_threadid_np(nullptr, &t); return DWORD(t); }();
  return id;
}
DWORD GetLastError() { return last_error; }
void SetLastError(DWORD e) { last_error = e; }
BOOL ProcessIdToSessionId(DWORD, DWORD *id) { *id = 1; return TRUE; }
BOOL SetThreadPriority(HANDLE thread, int priority) {
  if (thread != GetCurrentThread()) { RED(); return FALSE; }
  qos_class_t qos = priority <= THREAD_PRIORITY_LOWEST ? QOS_CLASS_UTILITY
                    : priority < 0 ? QOS_CLASS_DEFAULT : QOS_CLASS_USER_INITIATED;
  return !pthread_set_qos_class_self_np(qos, 0);
}
void Sleep(DWORD ms) { ms ? std::this_thread::sleep_for(std::chrono::milliseconds(ms)) : std::this_thread::yield(); }
// 100 ns ticks, as Windows; mach_absolute_time, whose clock Metal's times are on
BOOL QueryPerformanceFrequency(LARGE_INTEGER *f) { f->QuadPart = 10000000; return TRUE; }
BOOL QueryPerformanceCounter(LARGE_INTEGER *c) { c->QuadPart = clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 100; return TRUE; }
uint64_t GetTickCount64() { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW) / 1000000; }

HANDLE CreateEventW(SECURITY_ATTRIBUTES *, BOOL manual, BOOL set, LPCWSTR name) {
  if (name) RED();
  if (auto w = host.load()) return w->create_event(manual, set);
  auto o = new Object;
  o->manual = manual;
  o->count = set ? 1 : 0;
  return o;
}
HANDLE CreateSemaphoreW(SECURITY_ATTRIBUTES *, LONG count, LONG most, LPCWSTR name) {
  if (name) RED();
  if (auto w = host.load()) return w->create_semaphore(count, most);
  auto o = new Object;
  o->semaphore = true;
  o->count = count;
  o->most = most;
  return o;
}
BOOL SetEvent(HANDLE h) {
  if (auto w = of_host(h)) return w->set(h);
  auto o = object(h);
  if (!o || o->semaphore) return FALSE;
  std::lock_guard lock(o->mutex);
  o->count = 1;
  o->manual ? o->changed.notify_all() : o->changed.notify_one();
  return TRUE;
}
BOOL ResetEvent(HANDLE h) {
  if (auto w = of_host(h)) return w->reset(h);
  auto o = object(h);
  if (!o || o->semaphore) return FALSE;
  std::lock_guard lock(o->mutex);
  o->count = 0;
  return TRUE;
}
BOOL ReleaseSemaphore(HANDLE h, LONG n, LONG *previous) {
  if (auto w = of_host(h)) return w->release(h, n, previous);
  auto o = object(h);
  if (!o || !o->semaphore || n <= 0) return FALSE;
  std::lock_guard lock(o->mutex);
  if (o->count > o->most - n) return FALSE;
  if (previous) *previous = o->count;
  o->count += n;
  o->changed.notify_all();
  return TRUE;
}
DWORD WaitForSingleObject(HANDLE h, DWORD ms) {
  if (auto w = of_host(h)) return w->wait(h, ms);
  auto o = object(h);
  if (!o) return WAIT_FAILED;
  o->references++;
  DWORD result = WAIT_OBJECT_0;
  {
    std::unique_lock lock(o->mutex);
    auto ready = [&] { return o->count > 0; };
    if (ms == INFINITE)
      o->changed.wait(lock, ready);
    else if (!o->changed.wait_for(lock, std::chrono::milliseconds(ms), ready))
      result = WAIT_TIMEOUT;
    if (result == WAIT_OBJECT_0 && !o->manual)
      o->count--;
  }
  release(o);
  return result;
}
BOOL CloseHandle(HANDLE h) {
  if (auto w = of_host(h)) return w->close(h);
  auto o = object(h);
  if (!o) return FALSE;
  release(o);
  return TRUE;
}
// a duplicate is the same pointer with one more reference
BOOL DuplicateHandle(HANDLE, HANDLE h, HANDLE, HANDLE *out, DWORD, BOOL, DWORD options) {
  if (auto w = of_host(h)) {
    if (options & DUPLICATE_CLOSE_SOURCE) { *out = h; return TRUE; }
    return (*out = w->duplicate(h)) != nullptr;
  }
  auto o = object(h);
  if (!o) return FALSE;
  if (!(options & DUPLICATE_CLOSE_SOURCE)) o->references++;
  *out = h;
  return TRUE;
}
int32_t NtSetEvent(HANDLE h, void *) { return SetEvent(h) ? 0 : int32_t(0xC0000008); }
int32_t NtClose(HANDLE h) { return CloseHandle(h) ? 0 : int32_t(0xC0000008); }
int32_t NtDuplicateObject(HANDLE a, HANDLE h, HANDLE b, HANDLE *out, uint32_t, uint32_t, uint32_t options) {
  return DuplicateHandle(a, h, b, out, 0, FALSE, options) ? 0 : int32_t(0xC0000008);
}
// one thread for each wait object; a wait fires once for each SetThreadpoolWait, and lives as long as the process
PTP_WAIT CreateThreadpoolWait(PTP_WAIT_CALLBACK callback, void *context, void *) {
  auto w = new W3Wait{callback, context};
  std::thread([w] {
    pthread_setname_np("w3-threadpool-wait");
    for (;;) {
      HANDLE h;
      {
        std::unique_lock lock(w->mutex);
        w->changed.wait(lock, [&] { return w->armed; });
        h = std::exchange(w->armed, nullptr);
      }
      w->callback(nullptr, w->context, w, WaitForSingleObject(h, INFINITE));
    }
  }).detach();
  return w;
}
void SetThreadpoolWait(PTP_WAIT w, HANDLE h, FILETIME *timeout) {
  if (timeout || !h) RED();
  std::lock_guard lock(w->mutex);
  w->armed = h;
  w->changed.notify_one();
}

void GetSystemInfo(SYSTEM_INFO *info) {
  *info = {};
  info->dwPageSize = info->dwAllocationGranularity = getpagesize();
  info->dwNumberOfProcessors = std::thread::hardware_concurrency();
}
// the size of each allocation is kept in a page before it
void *VirtualAlloc(void *address, SIZE_T size, DWORD type, DWORD protect) {
  if (address || !(type & MEM_RESERVE) || protect != PAGE_READWRITE) { RED(); return nullptr; }
  size_t page = getpagesize(), length = ((size + page - 1) & ~(page - 1)) + page;
  void *p = mmap(nullptr, length, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  if (p == MAP_FAILED) return nullptr;
  *static_cast<size_t *>(p) = length;
  return static_cast<char *>(p) + page;
}
BOOL VirtualFree(void *address, SIZE_T size, DWORD type) {
  if (!address || size || type != MEM_RELEASE) { RED(); return FALSE; }
  auto p = static_cast<char *>(address) - getpagesize();
  return !munmap(p, *reinterpret_cast<size_t *>(p));
}
SIZE_T VirtualQuery(const void *, MEMORY_BASIC_INFORMATION *, SIZE_T) { RED(); return 0; }
HANDLE CreateFileMappingA(HANDLE, SECURITY_ATTRIBUTES *, DWORD, DWORD, DWORD, LPCSTR) { RED(); last_error = ERROR_NOT_SUPPORTED; return nullptr; }
HANDLE CreateFileMappingW(HANDLE, SECURITY_ATTRIBUTES *, DWORD, DWORD, DWORD, LPCWSTR) { RED(); last_error = ERROR_NOT_SUPPORTED; return nullptr; }
HANDLE OpenFileMappingA(DWORD, BOOL, LPCSTR) { RED(); last_error = ERROR_NOT_SUPPORTED; return nullptr; }
HANDLE OpenFileMappingW(DWORD, BOOL, LPCWSTR) { RED(); last_error = ERROR_NOT_SUPPORTED; return nullptr; }
void *MapViewOfFile(HANDLE, DWORD, DWORD, DWORD, SIZE_T) { RED(); return nullptr; }
BOOL UnmapViewOfFile(const void *) { RED(); return FALSE; }

// a module is whatever dladdr says holds an address: libraries here are never unloaded
HMODULE GetModuleHandleA(LPCSTR) { RED(); return nullptr; }
HMODULE GetModuleHandleW(LPCWSTR) { RED(); return nullptr; }
BOOL GetModuleHandleExW(DWORD flags, LPCWSTR address, HMODULE *module) {
  Dl_info info;
  if (!(flags & GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS) || !dladdr(address, &info)) { RED(); return FALSE; }
  *module = info.dli_fbase;
  return TRUE;
}
FARPROC GetProcAddress(HMODULE, LPCSTR) { RED(); return nullptr; }
BOOL DisableThreadLibraryCalls(HMODULE) { return TRUE; }
// WCHAR is wchar_t, 4 bytes, in this build
int WideCharToMultiByte(UINT page, DWORD, const WCHAR *wide, int length, char *out, int size, const char *, BOOL *) {
  if (page != CP_UTF8 && page != CP_ACP) RED();
  size_t n = length < 0 ? wcslen(wide) + 1 : length;
  std::string s;
  for (size_t i = 0; i < n; i++) {
    uint32_t c = wide[i];
    if (c < 0x80) s += char(c);
    else if (c < 0x800) s += {char(0xc0 | c >> 6), char(0x80 | (c & 63))};
    else if (c < 0x10000) s += {char(0xe0 | c >> 12), char(0x80 | (c >> 6 & 63)), char(0x80 | (c & 63))};
    else s += {char(0xf0 | c >> 18), char(0x80 | (c >> 12 & 63)), char(0x80 | (c >> 6 & 63)), char(0x80 | (c & 63))};
  }
  if (!size || !out) return int(s.size());
  if (size_t(size) < s.size()) return 0;
  memcpy(out, s.data(), s.size());
  return int(s.size());
}

} // extern "C"
struct Window { RECT client; bool minimized; };
static Window window(HWND h) {
  W3Window w = w3_window(h);
  return {{0, 0, w.width, w.height}, w.minimized};
}
extern "C" {
BOOL GetClientRect(HWND h, RECT *r) { if (!h) return FALSE; *r = window(h).client; return TRUE; }
BOOL GetWindowRect(HWND h, RECT *r) { return GetClientRect(h, r); }
int MapWindowPoints(HWND, HWND, POINT *, UINT) { return 0; } // the only window there is
HWND GetAncestor(HWND h, UINT) { return h; }
HWND GetDesktopWindow() { return nullptr; }
LONG GetWindowLongW(HWND, int) { return 0; }
BOOL IsIconic(HWND h) { return h && window(h).minimized; }
BOOL IsWindow(HWND h) { return h != nullptr; }
int GetSystemMetrics(int i) {
  int width, height;
  double refresh;
  w3_display(&width, &height, &refresh);
  return i == SM_CXSCREEN ? width : i == SM_CYSCREEN ? height : 0;
}
DPI_AWARENESS_CONTEXT SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT c) { return c; }
DWORD GetWindowThreadProcessId(HWND h, DWORD *process) { if (process) *process = getpid(); return h ? GetCurrentThreadId() : 0; }
BOOL PostMessageW(HWND, UINT, WPARAM, LPARAM) { RED(); return FALSE; }
// Alt+Enter and minimize notices: the host's window code does these, so a hook is accepted and never called
HHOOK SetWindowsHookExW(int, HOOKPROC, HINSTANCE, DWORD) { RED(); return (HHOOK)1; }
BOOL UnhookWindowsHookEx(HHOOK) { return TRUE; }
LRESULT CallNextHookEx(HHOOK, int, WPARAM, LPARAM) { return 0; }
HWINEVENTHOOK SetWinEventHook(DWORD, DWORD, HMODULE, WINEVENTPROC, DWORD, DWORD, UINT) { RED(); return (HWINEVENTHOOK)1; }
BOOL UnhookWinEvent(HWINEVENTHOOK) { return TRUE; }
HDC GetDCEx(HWND, HRGN, DWORD) { RED(); return nullptr; }
int ReleaseDC(HWND, HDC) { return 0; }
int SetStretchBltMode(HDC, int) { return 0; }
int StretchDIBits(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD) { RED(); return 0; }

// a region is a list of rectangles that do not overlap
} // extern "C"
using Region = std::vector<RECT>;
static RECT cut(const RECT &a, const RECT &b) {
  return {std::max(a.left, b.left), std::max(a.top, b.top), std::min(a.right, b.right), std::min(a.bottom, b.bottom)};
}
static void add(Region &r, RECT a) { if (a.left < a.right && a.top < a.bottom) r.push_back(a); }
extern "C" {
HRGN CreateRectRgnIndirect(const RECT *r) { auto g = new Region; add(*g, *r); return g; }
HRGN CreateRectRgn(int l, int t, int r, int b) { RECT a{l, t, r, b}; return CreateRectRgnIndirect(&a); }
int CombineRgn(HRGN out, HRGN ha, HRGN hb, int mode) {
  Region a = *(Region *)ha, b = *(Region *)hb, r;
  if (mode == RGN_AND) {
    for (auto &x : a) for (auto &y : b) add(r, cut(x, y));
  } else if (mode == RGN_DIFF) {
    for (auto &y : b) {
      Region next;
      for (auto &x : a) {
        RECT c = cut(x, y);
        if (c.left >= c.right || c.top >= c.bottom) { next.push_back(x); continue; }
        add(next, {x.left, x.top, x.right, c.top});
        add(next, {x.left, c.bottom, x.right, x.bottom});
        add(next, {x.left, c.top, c.left, c.bottom});
        add(next, {c.right, c.top, x.right, c.bottom});
      }
      a = std::move(next);
    }
    r = std::move(a);
  } else { RED(); return 0; }
  *(Region *)out = std::move(r);
  return 1;
}
DWORD GetRegionData(HRGN h, DWORD size, RGNDATA *data) {
  auto &r = *(Region *)h;
  DWORD need = DWORD(sizeof(RGNDATAHEADER) + r.size() * sizeof(RECT));
  if (!data) return need;
  if (size < need) return 0;
  data->rdh = {sizeof(RGNDATAHEADER), 1, DWORD(r.size()), DWORD(r.size() * sizeof(RECT)), {}};
  memcpy(data->Buffer, r.data(), r.size() * sizeof(RECT));
  return need;
}
BOOL DeleteObject(HGDIOBJ h) { delete (Region *)h; return TRUE; }
}
