#pragma once
// A program that has Win32 events and semaphores of its own (a recompiled Windows game) gives them to the
// library here, before its first other call: handles then mean the same on both sides, so a fence can set the
// program's event and the program can wait for a swapchain's semaphore. `size` is sizeof of the structure.
#include <stdint.h>
struct W3HostHandles {
  uint32_t size;
  void *(*create_event)(int manual, int set);
  void *(*create_semaphore)(int count, int most);
  int (*set)(void *);
  int (*reset)(void *);
  int (*release)(void *, int n, int *previous);
  uint32_t (*wait)(void *, uint32_t ms);
  int (*close)(void *);
  void *(*duplicate)(void *);
};
extern "C" void w3win32_use_handles(const W3HostHandles *);
