#include "desktop_assets.h"
#include "notes.h"
#include "ospi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
char *mkdtemp(char *);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(int argc, char **argv) {
    CHECK(desktop_assets_load(argc > 1 ? argv[1] : "assets/icons/ospi-icons.icl8"));
    char root[] = "/tmp/os999-stickies-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(volume_seed(root) == 0);
    Session *s = session_create(root);
    CHECK(s != NULL);
    if (!s) return 1;
    session_command(s, CMD_STICKIES);
    CHECK(s->nwin > 0 && s->win[s->nwin - 1].kind == WIN_TEXT);
    CHECK(!strcmp(s->win[s->nwin - 1].rel, "Documents/Stickies.txt"));
    int n = s->nwin;
    session_command(s, CMD_STICKIES);
    CHECK(s->nwin == n);
    CHECK(notes_active(s));
    notes_input(s, "sticky text");
    char path[512];
    snprintf(path, sizeof path, "%s/Documents/Stickies.txt", root);
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL);
    if (f) {
        char body[64] = "";
        size_t got = fread(body, 1, sizeof body - 1, f);
        CHECK(got >= 10 && !strncmp(body, "sticky text", 10));
        fclose(f);
    }
    session_command(s, CMD_CLOSE_ALL);
    session_command(s, CMD_STICKIES);
    CHECK(s->nwin > 0 && !strncmp(window_text(&s->win[s->nwin - 1]), "sticky text", 10));
    session_destroy(s);
    desktop_assets_reset();
    char cmd[200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    printf("stickies: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
