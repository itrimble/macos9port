#ifndef OS999_PICTURE_WINDOW_H
#define OS999_PICTURE_WINDOW_H
#include "draw.h"
#include "ospi.h"
int picture_is_name(const char *name);
int picture_window_open(Session *s, const char *title, const char *rel);
void picture_window_release(Window *w);
void picture_window_paint(Fb *fb, const Window *w);
#endif
