#import <AppKit/AppKit.h>
#include "cocoa.h"
#include <mutex>
#include <pthread.h>
#include <vector>

// a HWND is an NSView*. AppKit answers on the main thread only: another thread gets the last answer and has it renewed;
// its first question needs the main thread's loop running
W3Window w3_window(void *h) {
  static std::mutex mutex;
  static std::vector<std::pair<void *, W3Window>> known;
  auto read = [h]() -> W3Window {
    NSView *view = (NSView *)h;
    NSSize size = [view convertSizeToBacking:view.bounds.size];
    return {int(size.width), int(size.height), bool(view.window.miniaturized)};
  };
  auto keep = [h](W3Window w) {
    std::lock_guard lock(mutex);
    for (auto &[k, v] : known) if (k == h) { v = w; return; }
    known.push_back({h, w});
  };
  if (pthread_main_np()) { W3Window w = read(); keep(w); return w; }
  {
    std::lock_guard lock(mutex);
    for (auto &[k, v] : known)
      if (k == h) {
        W3Window w = v;
        dispatch_async(dispatch_get_main_queue(), ^{ keep(read()); });
        return w;
      }
  }
  __block W3Window w;
  dispatch_sync(dispatch_get_main_queue(), ^{ w = read(); });
  keep(w);
  return w;
}
void w3_display(int *width, int *height, double *refresh) {
  CGDisplayModeRef mode = CGDisplayCopyDisplayMode(CGMainDisplayID());
  *width = int(CGDisplayModeGetPixelWidth(mode));
  *height = int(CGDisplayModeGetPixelHeight(mode));
  *refresh = CGDisplayModeGetRefreshRate(mode);
  CGDisplayModeRelease(mode);
}
