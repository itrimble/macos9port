#include "picture_window.h"
#include "picture_host.h"
#include "desktop_assets.h"
#include "ospi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
char *mkdtemp(char *);

static int fake_open(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    (void)path; (void)err; (void)n;
    uint32_t *px = malloc(4 * sizeof *px);
    if (!px) return -1;
    px[0] = 0xFFFF0000u; px[1] = 0xFF00FF00u; px[2] = 0xFF0000FFu; px[3] = 0xFFFFFFFFu;
    *pixels = px; *w = 2; *h = 2;
    return 0;
}

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(int argc, char **argv) {
    CHECK(desktop_assets_load(argc > 1 ? argv[1] : "assets/icons/ospi-icons.icl8"));
    char root[] = "/tmp/os999-picture-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(volume_seed(root) == 0);
    static const PictureHostBackend fake = {fake_open};
    picture_host_install(&fake);
    char rel[] = "Desktop Folder/picture.ppm";
    Session *s = session_create(root);
    CHECK(s != NULL);
    if (!s) return 1;
    CHECK(picture_is_name("x.png") && picture_is_name("x.JPG") && !picture_is_name("x.txt"));
    int before = s->nwin;
    int opened = picture_window_open(s, "picture.ppm", rel);
    CHECK(opened == 1 && s->nwin == before + 1 && s->win[s->nwin - 1].kind == WIN_PICTURE);
    uint32_t *px = calloc((size_t)(OSPI_W * OSPI_H), sizeof *px);
    CHECK(px != NULL);
    session_paint(s, px, OSPI_W, OSPI_H);
    session_command(s, CMD_CLOSE_ALL);
    CHECK(s->nwin == 0);
    free(px);
    session_destroy(s);
    desktop_assets_reset();
    char cmd[200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    printf("picture_window: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
