#ifndef OS999_KEYCAPS_H
#define OS999_KEYCAPS_H
#include "draw.h"
#include "ospi.h"
int keycaps_command(Session *s, int cmd);
int keycaps_key(Session *s, int key, int mods);
void keycaps_paint(Fb *fb, const Window *w);
#endif
