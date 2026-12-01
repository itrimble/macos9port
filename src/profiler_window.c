#include "profiler_window.h"
#include "desktop_theme.h"
#include "session_int.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/utsname.h>

#if defined(__APPLE__)
#include <sys/sysctl.h>
#endif

/* A read-only system report. It never edits host state and never claims a
 * windowed acceptance result; the numbers come from uname/sysctl. */

static void sysctl_string(const char *name, char *out, size_t cap) {
    out[0] = 0;
#if defined(__APPLE__)
    size_t len = cap;
    if (sysctlbyname(name, out, &len, NULL, 0) != 0) out[0] = 0;
    else out[cap - 1] = 0;
#else
    (void)name; (void)cap;
#endif
}

static void append(char *buf, size_t cap, size_t *used, const char *fmt, ...) {
    if (*used >= cap) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf + *used, cap - *used, fmt, ap);
    va_end(ap);
    if (n > 0) *used += (size_t)n < cap - *used ? (size_t)n : cap - *used - 1;
}

static void build_report(const Session *s, Window *w) {
    struct utsname u;
    memset(&u, 0, sizeof u);
    uname(&u);
    char model[128] = "", chip[128] = "";
    sysctl_string("hw.model", model, sizeof model);
    sysctl_string("machdep.cpu.brand_string", chip, sizeof chip);
    int cores = 0;
#if defined(__APPLE__)
    size_t clen = sizeof cores;
    if (sysctlbyname("hw.ncpu", &cores, &clen, NULL, 0) != 0) cores = 0;
#endif
    uint64_t ram = host_ram();
    double gib = ram ? (double)ram / (1024.0 * 1024.0 * 1024.0) : 0.0;
    size_t used = 0;
#ifdef OS999_BUILD_NUMBER
    int build = OS999_BUILD_NUMBER;
#else
    int build = 0;
#endif
    append(w->text, sizeof w->text, &used, "OS999 System Profiler\n");
    append(w->text, sizeof w->text, &used, "Version %s (build %d)\n\n", OS999_VERSION, build);
    append(w->text, sizeof w->text, &used, "System: %s %s\n", u.sysname[0] ? u.sysname : "unknown", u.release);
    append(w->text, sizeof w->text, &used, "Machine: %s\n", u.machine[0] ? u.machine : host_arch());
    if (model[0]) append(w->text, sizeof w->text, &used, "Model: %s\n", model);
    if (chip[0]) append(w->text, sizeof w->text, &used, "Chip: %s\n", chip);
    append(w->text, sizeof w->text, &used, "Architecture: %s\n", host_arch());
    if (cores > 0) append(w->text, sizeof w->text, &used, "Cores: %d\n", cores);
    append(w->text, sizeof w->text, &used, "Memory: %.1f GB\n", gib);
    append(w->text, sizeof w->text, &used, "Volume: %s\n", s ? s->root : "");
}

int profiler_command(Session *s, int cmd) {
    if (cmd != CMD_SYSTEM_PROFILER || !s) return 0;
    for (int i = 0; i < s->nwin; i++)
        if (s->win[i].kind == WIN_PROFILER) { bring_front(s, i); return 1; }
    if (s->nwin >= OSPI_MAX_WIN) return 1;
    Window *w = &s->win[s->nwin++];
    memset(w, 0, sizeof *w);
    w->kind = WIN_PROFILER;
    snprintf(w->title, sizeof w->title, "System Profiler");
    w->w = 560; w->h = 300;
    w->x = (s->sw - w->w) / 2; w->y = (s->sh - w->h) / 2;
    if (w->x < 8) w->x = 8;
    if (w->y < 32) w->y = 32;
    build_report(s, w);
    return 1;
}

void profiler_window_paint(Fb *fb, const Window *w) {
    if (!fb || !w || w->kind != WIN_PROFILER) return;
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
