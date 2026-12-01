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
    char root[] = "/tmp/os999-simpletext-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(volume_seed(root) == 0);
    Session *s = session_create(root);
    CHECK(s != NULL);
    if (!s) return 1;
    session_command(s, CMD_SIMPLE_TEXT);
    CHECK(s->nwin > 0 && s->win[s->nwin - 1].kind == WIN_TEXT);
    CHECK(!strcmp(s->win[s->nwin - 1].rel, "Documents/Untitled 1.txt"));
    CHECK(notes_active(s));
    notes_input(s, "hello");
    char path[512];
    snprintf(path, sizeof path, "%s/Documents/Untitled 1.txt", root);
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL);
    if (f) { char b[16] = ""; CHECK(fread(b, 1, sizeof b - 1, f) >= 5 && !strncmp(b, "hello", 5)); fclose(f); }
    session_command(s, CMD_SIMPLE_TEXT);
    CHECK(!strcmp(s->win[s->nwin - 1].rel, "Documents/Untitled 2.txt"));
    session_destroy(s);
    desktop_assets_reset();
    char cmd[200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    printf("simpletext: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
