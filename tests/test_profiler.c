#include "desktop_assets.h"
#include "profiler_window.h"
#include "activity_window.h"
#include "disk_utility.h"
#include "script_editor.h"
#include "session_int.h"
#include "ospi.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
char *mkdtemp(char *);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(int argc, char **argv) {
    CHECK(desktop_assets_load(argc > 1 ? argv[1] : "assets/icons/ospi-icons.icl8"));
    char root[] = "/tmp/os999-profiler-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    CHECK(volume_seed(root) == 0);
    Session *s = session_create(root);
    CHECK(s != NULL);
    if (!s) return 1;
    session_command(s, CMD_SYSTEM_PROFILER);
    CHECK(s->nwin > 0 && s->win[s->nwin - 1].kind == WIN_PROFILER);
    Window *w = &s->win[s->nwin - 1];
    CHECK(strstr(w->text, "OS999 System Profiler") != NULL);
    CHECK(strstr(w->text, "Architecture:") != NULL);
    CHECK(strstr(w->text, "Memory:") != NULL);
    CHECK(strstr(w->text, root) != NULL);
    int before = s->nwin;
    session_command(s, CMD_SYSTEM_PROFILER);
    CHECK(s->nwin == before);   /* one profiler window, brought forward */
    uint32_t *px = calloc((size_t)(OSPI_W * OSPI_H), sizeof *px);
    CHECK(px != NULL);
    session_paint(s, px, OSPI_W, OSPI_H);
    session_command(s, CMD_ACTIVITY_MONITOR);
    CHECK(s->nwin > 0 && s->win[s->nwin - 1].kind == WIN_ACTIVITY);
    Window *a = &s->win[s->nwin - 1];
    CHECK(strstr(a->text, "OS999 Activity Monitor") != NULL);
    CHECK(strstr(a->text, "Processes:") != NULL);
    char expect[64];
    snprintf(expect, sizeof expect, "Current PID: %ld", (long)getpid());
    CHECK(strstr(a->text, expect) != NULL);
    session_paint(s, px, OSPI_W, OSPI_H);
    session_command(s, CMD_DISK_UTILITY);
    CHECK(s->nwin > 0 && s->win[s->nwin - 1].kind == WIN_DISK);
    Window *d = &s->win[s->nwin - 1];
    CHECK(strstr(d->text, "OS999 Disk Utility") != NULL);
    CHECK(strstr(d->text, "Read-only volume report") != NULL);
    session_paint(s, px, OSPI_W, OSPI_H);
    session_command(s, CMD_SCRIPT_EDITOR);
    CHECK(s->nwin > 0 && s->win[s->nwin - 1].kind == WIN_TEXT);
    Window *se = &s->win[s->nwin - 1];
    CHECK(strcmp(se->rel, "Documents/Script Editor.txt") == 0);
    CHECK(strstr(se->text, "get version") != NULL);
    session_command(s, CMD_SCRIPT_RUN);
    CHECK(s->dialog == 1);
    CHECK(strstr(s->dialog_title, "Script Result") != NULL);
    CHECK(strstr(s->dialog_body, "OS999 Script 1") != NULL);
    dialog_accept(s);
    session_command(s, CMD_CLOSE_ALL);
    CHECK(s->nwin == 0);
    free(px);
    session_destroy(s);
    desktop_assets_reset();
    char cmd[200];
    snprintf(cmd, sizeof cmd, "rm -rf '%s'", root);
    CHECK(system(cmd) == 0);
    printf("profiler: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
