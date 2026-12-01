#include "sherlock.h"
#include "desktop_assets.h"
#include "ospi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
char *mkdtemp(char *);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(int argc, char **argv) {
    CHECK(desktop_assets_load(argc > 1 ? argv[1] : "assets/icons/ospi-icons.icl8"));
    char root[] = "/tmp/os999-sherlock-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(volume_seed(root) == 0);
    Session *s = session_create(root);
    CHECK(s != NULL);
    if (!s) return 1;
    session_key(s, ' ', MOD_CMD);
    CHECK(s->sherlock_open == 1);
    session_key(s, 't', 0); session_key(s, 'e', 0); session_key(s, 'r', 0); session_key(s, 'm', 0);
    CHECK(!strcmp(s->sherlock_query, "term"));
    uint32_t *px = calloc((size_t)(OSPI_W * OSPI_H), sizeof *px);
    CHECK(px != NULL);
    session_paint(s, px, OSPI_W, OSPI_H);
    session_key(s, '\r', 0);
    CHECK(s->sherlock_open == 0 && s->nwin > 0);
    session_key(s, ' ', MOD_CMD);
    CHECK(s->sherlock_open == 1 && s->sherlock_query[0] == 0);
    session_key(s, 27, 0);
    CHECK(s->sherlock_open == 0);
    char freq[OSPI_PATH + 40];
    snprintf(freq, sizeof freq, "%s/.os999-sherlock", root);
    FILE *f = fopen(freq, "r");
    CHECK(f != NULL);
    if (f) fclose(f);
    free(px);
    session_destroy(s);
    desktop_assets_reset();
    char cmd[200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    printf("sherlock: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
