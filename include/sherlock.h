#ifndef OS999_SHERLOCK_H
#define OS999_SHERLOCK_H
#include "draw.h"
#include "ospi.h"
void sherlock_close(Session *s);
void sherlock_paint(Session *s, Fb *fb);
int sherlock_key(Session *s, int key, int mods);
#endif
