#ifndef OS999_MODIFIER_REMAP_H
#define OS999_MODIFIER_REMAP_H
#include "ospi.h"
/* Apply the Keyboard panel's Command/Option swap to incoming modifiers. */
int session_remap_mods(const Session *s, int mods);
#endif
