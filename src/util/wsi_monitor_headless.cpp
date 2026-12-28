/*
 * This file is part of DXMT, Copyright (c) 2023 Feifan He
 *
 * Derived from a part of DXVK (originally under zlib License),
 * Copyright (c) 2017 Philip Rebohle
 * Copyright (c) 2019 Joshua Ashton
 *
 * See <https://github.com/doitsujin/dxvk/blob/master/LICENSE>
 */

// before windows.h, which makes a macro of the word interface
#include <CoreGraphics/CoreGraphics.h>

#include "wsi_monitor.hpp"

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

// A native program's one monitor: the main display, in pixels. The program's window opens there, and its own user32
// knows no other. Without it EnumOutputs has nothing to give, and an application that asks its output for the color
// space never learns that the screen does HDR.
namespace mullion::wsi {

static HMONITOR const kMain = reinterpret_cast<HMONITOR>(1);

HMONITOR getDefaultMonitor() {
  return kMain;
}

HMONITOR enumMonitors(uint32_t index) {
  // no display: a run without a screen
  return index == 0 && CGMainDisplayID() != kCGNullDirectDisplay ? kMain : nullptr;
}

bool getDisplayName(HMONITOR hMonitor, WCHAR (&Name)[32]) {
  if (hMonitor != kMain)
    return false;
  static const char name[] = "\\\\.\\DISPLAY1";
  std::memset(Name, 0, sizeof(Name));
  std::copy(std::begin(name), std::end(name), Name);
  return true;
}

static bool currentMode(WsiMode *pMode) {
  CGDisplayModeRef mode = CGDisplayCopyDisplayMode(CGMainDisplayID());
  if (!mode)
    return false;
  const double hz = CGDisplayModeGetRefreshRate(mode);  // 0: a display that does not say
  *pMode = {uint32_t(CGDisplayModeGetPixelWidth(mode)), uint32_t(CGDisplayModeGetPixelHeight(mode)),
            {uint32_t((hz > 0 ? hz : 60) * 1000 + 0.5), 1000}, 32, false};
  CGDisplayModeRelease(mode);
  return pMode->width && pMode->height;
}

bool getDesktopCoordinates(HMONITOR hMonitor, RECT *pRect) {
  WsiMode mode;
  if (hMonitor != kMain || !currentMode(&mode))
    return false;
  *pRect = {0, 0, LONG(mode.width), LONG(mode.height)};
  return true;
}

// The sizes to choose from: the display's own, and the usual ones that fit in it. The display's mode is never changed
// (setWindowMode), the layer scales a picture of any size, and a MacBook's own modes have none of the usual sizes.
bool getDisplayMode(HMONITOR hMonitor, uint32_t modeNumber, WsiMode *pMode) {
  WsiMode mode;
  if (hMonitor != kMain || !currentMode(&mode))
    return false;
  std::vector<std::pair<uint32_t, uint32_t>> sizes;
  for (auto [w, h] : {std::pair<uint32_t, uint32_t>{1280, 720}, {1280, 800}, {1600, 900}, {1680, 1050}, {1920, 1080},
                      {1920, 1200}, {2560, 1440}, {2560, 1600}, {3440, 1440}, {3840, 2160}})
    if (w <= mode.width && h <= mode.height && !(w == mode.width && h == mode.height))
      sizes.emplace_back(w, h);
  sizes.emplace_back(mode.width, mode.height);
  if (modeNumber >= sizes.size())
    return false;
  mode.width = sizes[modeNumber].first;
  mode.height = sizes[modeNumber].second;
  *pMode = mode;
  return true;
}

bool getCurrentDisplayMode(HMONITOR hMonitor, WsiMode *pMode) {
  return hMonitor == kMain && currentMode(pMode);
}

bool getDesktopDisplayMode(HMONITOR hMonitor, WsiMode *pMode) {
  return getCurrentDisplayMode(hMonitor, pMode);
}

} // namespace mullion::wsi
