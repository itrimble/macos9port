#ifndef OS999_ACTIVITY_WINDOW_H
#define OS999_ACTIVITY_WINDOW_H
#include "draw.h"
#include "ospi.h"
int activity_command(Session *s, int cmd);
void activity_window_paint(Fb *fb, const Window *w);
#endif
