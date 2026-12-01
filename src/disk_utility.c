#include "disk_utility.h"
#include "desktop_theme.h"
#include "session_int.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#if defined(__APPLE__)
#include <sys/mount.h>
#include <sys/param.h>
#endif

/* Read-only volume report. Mounting, ejecting and quota changes are not
 * implemented here and the window never writes to a host volume. */

static void append(char *buf, size_t cap, size_t *used, const char *fmt, ...) {
    if (*used >= cap) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + *used, cap - *used, fmt, ap);
    va_end(ap);
    if (n > 0) *used += (size_t)n < cap - *used ? (size_t)n : cap - *used - 1;
}

static void fill_report(Window *w) {
    size_t used = 0;
    append(w->text, sizeof w->text, &used, "OS999 Disk Utility\n");
    append(w->text, sizeof w->text, &used, "Read-only volume report; mounting and ejecting are not implemented.\n\n");
#if defined(__APPLE__)
    struct statfs *mnt = NULL;
    int n = getmntinfo(&mnt, MNT_WAIT);
    if (n <= 0 || !mnt) {
        append(w->text, sizeof w->text, &used, "No mounted volumes were reported.\n");
        return;
    }
    append(w->text, sizeof w->text, &used, "Volumes: %d\n\n", n);
    for (int i = 0; i < n && i < 12; i++) {
        double total = (double)mnt[i].f_blocks * (double)mnt[i].f_bsize / (1024.0 * 1024.0 * 1024.0);
        double freegb = (double)mnt[i].f_bavail * (double)mnt[i].f_bsize / (1024.0 * 1024.0 * 1024.0);
        append(w->text, sizeof w->text, &used, "%s\n", mnt[i].f_mntonname);
        append(w->text, sizeof w->text, &used, "  %s on %s, %.1f GB free of %.1f GB\n",
               mnt[i].f_fstypename, mnt[i].f_mntfromname, freegb, total);
        if (i == 11 && n > 12) { append(w->text, sizeof w->text, &used, "  ... %d more\n", n - 12); break; }
    }
#else
    append(w->text, sizeof w->text, &used, "Volume listing is unavailable on this host.\n");
#endif
}

int disk_utility_command(Session *s, int cmd) {
    if (cmd != CMD_DISK_UTILITY || !s) return 0;
    for (int i = 0; i < s->nwin; i++)
        if (s->win[i].kind == WIN_DISK) { bring_front(s, i); return 1; }
    if (s->nwin >= OSPI_MAX_WIN) return 1;
    Window *w = &s->win[s->nwin++];
    memset(w, 0, sizeof *w);
    w->kind = WIN_DISK;
    snprintf(w->title, sizeof w->title, "Disk Utility");
    w->w = 620; w->h = 320;
    w->x = (s->sw - w->w) / 2; w->y = (s->sh - w->h) / 2;
    if (w->x < 8) w->x = 8;
    if (w->y < 32) w->y = 32;
    fill_report(w);
    return 1;
}

void disk_utility_paint(Fb *fb, const Window *w) {
    if (!fb || !w || w->kind != WIN_DISK) return;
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
