#ifndef OS999_DISK_UTILITY_H
#define OS999_DISK_UTILITY_H
#include "draw.h"
#include "ospi.h"
int disk_utility_command(Session *s, int cmd);
void disk_utility_paint(Fb *fb, const Window *w);
#endif
