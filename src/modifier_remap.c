#include "modifier_remap.h"

int session_remap_mods(const Session *s, int mods) {
    if (!s || !s->swap_cmd_option) return mods;
    int cmd = mods & MOD_CMD, other = mods & MOD_OTHER;
    mods &= ~(MOD_CMD | MOD_OTHER);
    if (other) mods |= MOD_CMD;
    if (cmd) mods |= MOD_OTHER;
    return mods;
}
