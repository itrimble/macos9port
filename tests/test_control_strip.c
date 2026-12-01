#include "control_strip.h"
#include "desktop_assets.h"
#include "ospi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
char *mkdtemp(char *);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)
static void click_at(Session *s, int x, int y) { session_down(s, x, y, 1); session_up(s, x, y); }

int main(int argc, char **argv) {
    CHECK(desktop_assets_load(argc > 1 ? argv[1] : "assets/icons/ospi-icons.icl8"));
    char root[] = "/tmp/os999-strip-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(volume_seed(root) == 0);
    Session *s = session_create(root);
    CHECK(s != NULL);
    if (!s) return 1;
    CHECK(s->control_strip_visible == 0);
    uint32_t *px = calloc((size_t)(OSPI_W * OSPI_H), sizeof *px);
    CHECK(px != NULL);
    session_paint(s, px, OSPI_W, OSPI_H);
    click_at(s, 8 + 10, OSPI_H - 28 + 10);         /* expand the tab */
    CHECK(s->control_strip_visible == 1);
    session_paint(s, px, OSPI_W, OSPI_H);
    int before = s->system_volume;
    click_at(s, 8 + 92 + 10, OSPI_H - 68 + 15);   /* volume + */
    CHECK(s->system_volume > before && s->volume_sync_request == 1);
    int muted = s->sound_muted;
    click_at(s, 8 + 60, OSPI_H - 68 + 15);         /* mute */
    CHECK(s->sound_muted != muted);
    click_at(s, 8 + 10, OSPI_H - 68 + 15);         /* collapse */
    CHECK(s->control_strip_visible == 0);
    click_at(s, 8 + 10, OSPI_H - 28 + 10);         /* expand tab */
    CHECK(s->control_strip_visible == 1);
    session_paint(s, px, OSPI_W, OSPI_H);
    free(px);
    session_destroy(s);
    s = session_create(root);                       /* expanded state persists */
    CHECK(s != NULL && s->control_strip_visible == 1);
    session_destroy(s);
    desktop_assets_reset();
    char cmd[200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    printf("control_strip: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
