#define _DARWIN_C_SOURCE 1
#include "control_panels.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
char *mkdtemp(char *);
#include "control_panels_int.h"
#include "appearance_panel.h"
#include "desktop_assets.h"
#include "os999_cdev.h"
#include "ospi.h"

#include <stdlib.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void click_at(Session *s, int x, int y) { session_down(s, x, y, 1); session_up(s, x, y); }

int main(int argc, char **argv) {
    CHECK(desktop_assets_load(argc > 1 ? argv[1] : "assets/icons/ospi-icons.icl8"));
    char root[] = "/tmp/os999-cdevdt-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(volume_seed(root) == 0);
    Session *s = session_create(root);
    CHECK(s != NULL);
    if (!s) return 1;
    CHECK(os999_cdev_find("date_time") != NULL);
    CHECK(s->clock_24h == 0 && s->clock_seconds == 0);
    CHECK(control_panels_open_module(s, "date_time") == 0);
    CHECK(control_panels_active_module_id() && !strcmp(control_panels_active_module_id(), "date_time"));
    uint32_t *px = calloc((size_t)(OSPI_W * OSPI_H), sizeof *px);
    CHECK(px != NULL);
    session_paint(s, px, OSPI_W, OSPI_H);
    Rect regions[2];
    CHECK(appearance_panel_regions(s, regions) == 1);
    Rect r = {regions[0].x, regions[0].y, regions[0].w - 3, regions[0].h - 3};
    Rect c = cp_content_rect(r);
    click_at(s, c.x + 22, c.y + 42);                  /* Use 24-hour time */
    CHECK(s->clock_24h == 1);
    click_at(s, c.x + 22, c.y + 70);                  /* Show seconds */
    CHECK(s->clock_seconds == 1);
    session_paint(s, px, OSPI_W, OSPI_H);
    control_panels_close();
    CHECK(control_panels_open_module(s, "date_time") == 0);   /* reloads the saved toggles */
    CHECK(s->clock_24h == 1 && s->clock_seconds == 1);
    free(px);
    session_destroy(s);
    s = session_create(root);                                  /* a fresh session reads the saved format */
    CHECK(s != NULL && s->clock_24h == 1 && s->clock_seconds == 1);
    session_destroy(s);
    desktop_assets_reset();
    char cmd[200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    printf("cdev_datetime: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
