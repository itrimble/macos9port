#ifndef OS999_CONTROL_STRIP_H
#define OS999_CONTROL_STRIP_H
#include "draw.h"
#include "ospi.h"
void control_strip_init(Session *s);
void control_strip_draw(Session *s, Fb *fb);
int control_strip_down(Session *s, int x, int y, int clicks);
#endif
