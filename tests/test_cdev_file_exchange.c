#include "control_panels.h"
#include "control_panels_int.h"
#include "appearance_panel.h"
#include "desktop_assets.h"
#include "file_exchange.h"
#include "os999_cdev.h"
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
    char root[] = "/tmp/os999-fx-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(volume_seed(root) == 0);
    Session *s = session_create(root);
    CHECK(s != NULL);
    if (!s) return 1;
    CHECK(os999_cdev_find("file_exchange") != NULL);
    CHECK(control_panels_open_module(s, "file_exchange") == 0);
    uint32_t *px = calloc((size_t)(OSPI_W * OSPI_H), sizeof *px);
    CHECK(px != NULL);
    session_paint(s, px, OSPI_W, OSPI_H);
    Rect regions[2];
    CHECK(appearance_panel_regions(s, regions) == 1);
    Rect r = {regions[0].x, regions[0].y, regions[0].w - 3, regions[0].h - 3};
    Rect c = cp_content_rect(r);
    click_at(s, c.x + 20, c.y + 60);                  /* .txt: AUTO -> TEXT */
    CHECK(file_exchange_handler(s, "note.txt") == FILE_EXCHANGE_TEXT);
    click_at(s, c.x + 20, c.y + 60);                  /* TEXT -> MOVIE */
    CHECK(file_exchange_handler(s, "note.txt") == FILE_EXCHANGE_MOVIE);
    click_at(s, c.x + 20, c.y + 60);                  /* MOVIE -> AUTO */
    CHECK(file_exchange_handler(s, "note.txt") == FILE_EXCHANGE_AUTO);
    free(px);
    control_panels_close();
    session_destroy(s);
    desktop_assets_reset();
    char cmd[200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    printf("cdev_file_exchange: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
