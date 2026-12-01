#ifndef OS999_PROFILER_WINDOW_H
#define OS999_PROFILER_WINDOW_H
#include "draw.h"
#include "ospi.h"
int profiler_command(Session *s, int cmd);
void profiler_window_paint(Fb *fb, const Window *w);
#endif
