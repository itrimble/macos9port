#include "modifier_remap.h"

#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void) {
    Session s = {0};
    CHECK(session_remap_mods(&s, MOD_CMD | MOD_SHIFT) == (MOD_CMD | MOD_SHIFT));
    s.swap_cmd_option = 1;
    CHECK(session_remap_mods(&s, MOD_CMD) == MOD_OTHER);
    CHECK(session_remap_mods(&s, MOD_OTHER) == MOD_CMD);
    CHECK(session_remap_mods(&s, MOD_SHIFT | MOD_CMD) == (MOD_SHIFT | MOD_OTHER));
    CHECK(session_remap_mods(NULL, MOD_CMD) == MOD_CMD);
    printf("modifier_remap: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
