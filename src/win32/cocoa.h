#pragma once
// AppKit's side, apart because its headers and windows.h both define BOOL and GetCurrentThread
struct W3Window { int width, height; bool minimized; }; // client area in pixels
W3Window w3_window(void *view);
void w3_display(int *width, int *height, double *refresh);
