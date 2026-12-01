#include "calculator.h"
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
    char root[] = "/tmp/os999-calc-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(volume_seed(root) == 0);
    Session *s = session_create(root);
    CHECK(s != NULL);
    if (!s) return 1;
    session_command(s, CMD_CALCULATOR);
    CHECK(s->nwin > 0 && s->win[s->nwin - 1].kind == WIN_CALC);
    Window *w = &s->win[s->nwin - 1];
    CHECK(!strcmp(calculator_display(w), "0"));
    session_key(s, '1', 0); session_key(s, '+', 0); session_key(s, '2', 0); session_key(s, '\r', 0);
    CHECK(!strcmp(calculator_display(w), "3"));
    session_key(s, 'C', 0);
    CHECK(!strcmp(calculator_display(w), "0"));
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
    printf("calculator: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
