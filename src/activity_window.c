#include "activity_window.h"
#include "desktop_theme.h"
#include "session_int.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <libproc.h>
#endif

/* Read-only snapshot of host processes. It does not signal, kill or change
 * anything; the listing is a point-in-time view ordered by resident size. */

typedef struct { int pid; double mb; char name[64]; } ProcRow;


static void append_report(char *buf, size_t cap, size_t *used, const char *fmt, ...) {
    if (*used >= cap) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + *used, cap - *used, fmt, ap);
    va_end(ap);
    if (n > 0) *used += (size_t)n < cap - *used ? (size_t)n : cap - *used - 1;
}

static int by_rss(const void *a, const void *b) {
    const ProcRow *x = a, *y = b;
    return (x->mb < y->mb) - (x->mb > y->mb);
}

static void fill_report(Window *w) {
    size_t used = 0;
    double total = host_ram() ? (double)host_ram() / (1024.0 * 1024.0 * 1024.0) : 0.0;
    append_report(w->text, sizeof w->text, &used, "OS999 Activity Monitor\n");
    append_report(w->text, sizeof w->text, &used, "Current PID: %ld\n", (long)getpid());
#if defined(__APPLE__)
    pid_t pids[2048];
    int n = proc_listallpids(pids, (int)sizeof pids);
    ProcRow rows[512];
    int count = 0;
    for (int i = 0; i < n && i < (int)(sizeof pids / sizeof pids[0]); i++) {
        if (pids[i] <= 0) continue;
        struct rusage_info_v2 ri;
        double mb = 0;
        if (proc_pid_rusage(pids[i], RUSAGE_INFO_V2, (rusage_info_t *)&ri) == 0)
            mb = (double)ri.ri_resident_size / (1024.0 * 1024.0);
        if (count < (int)(sizeof rows / sizeof rows[0])) {
            rows[count].pid = pids[i];
            rows[count].mb = mb;
            if (proc_name(pids[i], rows[count].name, sizeof rows[count].name) <= 0)
                snprintf(rows[count].name, sizeof rows[count].name, "(unknown)");
            count++;
        }
    }
    qsort(rows, (size_t)count, sizeof rows[0], by_rss);
    append_report(w->text, sizeof w->text, &used, "Processes: %d  Memory: %.1f GB\n\n", n, total);
    append_report(w->text, sizeof w->text, &used, "   PID   RSS(MB)  NAME\n");
    int shown = count < 24 ? count : 24;
    for (int i = 0; i < shown; i++)
        append_report(w->text, sizeof w->text, &used, "%6d %9.1f  %s\n", rows[i].pid, rows[i].mb, rows[i].name);
#else
    append_report(w->text, sizeof w->text, &used, "Processes: unavailable on this host\n");
    append_report(w->text, sizeof w->text, &used, "Memory: %.1f GB\n", total);
#endif
}

int activity_command(Session *s, int cmd) {
    if (cmd != CMD_ACTIVITY_MONITOR || !s) return 0;
    for (int i = 0; i < s->nwin; i++)
        if (s->win[i].kind == WIN_ACTIVITY) { bring_front(s, i); return 1; }
    if (s->nwin >= OSPI_MAX_WIN) return 1;
    Window *w = &s->win[s->nwin++];
    memset(w, 0, sizeof *w);
    w->kind = WIN_ACTIVITY;
    snprintf(w->title, sizeof w->title, "Activity Monitor");
    w->w = 600; w->h = 360;
    w->x = (s->sw - w->w) / 2; w->y = (s->sh - w->h) / 2;
    if (w->x < 8) w->x = 8;
    if (w->y < 32) w->y = 32;
    fill_report(w);
    return 1;
}

void activity_window_paint(Fb *fb, const Window *w) {
    if (!fb || !w || w->kind != WIN_ACTIVITY) return;
    Layout lay;
    window_layout(w, &lay);
    fb_fill(fb, lay.content.x, lay.content.y, lay.content.w, lay.content.h, desktop_theme_color(THEME_MENU));
    uint32_t fg = desktop_theme_color(THEME_FOREGROUND);
    int line = typeface_line_height(0) + 3;
    int y = lay.content.y + 8 - w->scroll;
    const char *p = w->text;
    while (*p && y < lay.content.y + lay.content.h) {
        const char *nl = strchr(p, '\n');
        size_t n = nl ? (size_t)(nl - p) : strlen(p);
        char row[256];
        if (n >= sizeof row) n = sizeof row - 1;
        memcpy(row, p, n); row[n] = 0;
        fb_text(fb, lay.content.x + 10, y, fg, row);
        y += line;
        if (!nl) break;
        p = nl + 1;
    }
}
