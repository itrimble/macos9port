#ifndef OS999_CALCULATOR_H
#define OS999_CALCULATOR_H
#include "draw.h"
#include "ospi.h"
int calculator_command(Session *s, int cmd);
int calculator_key(Session *s, int key, int mods);
int calculator_click(Session *s, int x, int y, int clicks);
void calculator_paint(Fb *fb, const Window *w);
void calculator_release(Window *w);
const char *calculator_display(const Window *w);
#endif
