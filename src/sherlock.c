#include "sherlock.h"
#include "desktop_theme.h"
#include "native_apps.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Sherlock 999: a Cmd-Space launcher over the native application catalog. fzy-style
 * subsequence scoring, a head-start for prefixes/word starts, and frecency from
 * <volume>/.os999-sherlock. No mouse handling yet; the keyboard is the launcher. */

typedef struct { const char *name; int app; } LaunchApp;
static const LaunchApp k_apps[] = {
    {"Terminal", NATIVE_TERMINAL}, {"Tailscale", NATIVE_TAILSCALE}, {"Console", NATIVE_CONSOLE},
    {"Web Browser", NATIVE_BROWSER}, {"OS999 Amp", NATIVE_MUSIC}, {"Movie Player", NATIVE_MOVIE},
    {"Notes", NATIVE_NOTES}, {"Control Panels", NATIVE_CONTROLS}, {"Quake III Arena", NATIVE_QUAKE},
};
enum { APP_COUNT = (int)(sizeof k_apps / sizeof k_apps[0]), MAX_RESULTS = 8 };

typedef struct { int app; int score; } Result;
static Result g_results[APP_COUNT];
static int g_count;
static int g_freq[APP_COUNT + 1];

static int fold(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static int fuzzy(const char *text, const char *query) {
    if (!query[0]) return 1;
    int score = 0, run = 0, word = 1;
    const char *t = text;
    for (const char *q = query; *q; q++) {
        int want = fold((unsigned char)*q), found = 0;
        while (*t) {
            int c = fold((unsigned char)*t++);
            if (c == want) {
                found = 1;
                score += 8 + (word ? 12 : 0) + (run ? 6 : 0);
                run++; word = 0;
                break;
            }
            run = 0; word = (*t == ' ' || *t == '-' || *t == '_');
        }
        if (!found) return 0;
    }
    return score + (int)strlen(query) * 2;
}

static void load_freq(Session *s) {
    memset(g_freq, 0, sizeof g_freq);
    char path[OSPI_PATH + 32];
    if (snprintf(path, sizeof path, "%s/.os999-sherlock", s->root) >= (int)sizeof path) return;
    FILE *f = fopen(path, "r");
    if (!f) return;
    int app, n;
    while (fscanf(f, "%d %d", &app, &n) == 2 && app > 0 && app <= APP_COUNT && n >= 0 && n < 100000)
        g_freq[app] = n;
    fclose(f);
}
static void save_freq(Session *s) {
    char path[OSPI_PATH + 40];
    if (snprintf(path, sizeof path, "%s/.os999-sherlock", s->root) >= (int)sizeof path) return;
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 1; i <= APP_COUNT; i++) if (g_freq[i]) fprintf(f, "%d %d\n", i, g_freq[i]);
    fclose(f);
}

static void refresh(Session *s) {
    g_count = 0;
    for (int i = 0; i < APP_COUNT; i++) {
        int score = fuzzy(k_apps[i].name, s->sherlock_query);
        if (!score) continue;
        g_results[g_count++] = (Result){i, score + g_freq[i + 1] * 20};
    }
    for (int i = 0; i < g_count; i++)
        for (int j = i + 1; j < g_count; j++)
            if (g_results[j].score > g_results[i].score) { Result t = g_results[i]; g_results[i] = g_results[j]; g_results[j] = t; }
    if (s->sherlock_sel >= g_count) s->sherlock_sel = g_count ? g_count - 1 : 0;
}

void sherlock_close(Session *s) {
    if (!s) return;
    s->sherlock_open = 0;
    s->sherlock_query[0] = 0;
    s->sherlock_sel = 0;
}

static void open_launcher(Session *s) {
    s->sherlock_open = 1;
    s->sherlock_query[0] = 0;
    s->sherlock_sel = 0;
    load_freq(s);
    refresh(s);
}

static void launch(Session *s) {
    if (!g_count) return;
    int app = k_apps[g_results[s->sherlock_sel].app].app;
    if (app > 0 && app <= APP_COUNT) { g_freq[app]++; save_freq(s); }
    sherlock_close(s);
    (void)native_app_open(s, app);
}

int sherlock_key(Session *s, int key, int mods) {
    if (!s) return 0;
    if (key == ' ' && (mods & MOD_CMD)) {
        if (s->sherlock_open) sherlock_close(s); else open_launcher(s);
        return 1;
    }
    if (!s->sherlock_open) return 0;
    if (key == 27) { sherlock_close(s); return 1; }
    if (key == '\r' || key == '\n') { launch(s); return 1; }
    if (key == 127 || key == 8) {
        size_t n = strlen(s->sherlock_query);
        if (n) s->sherlock_query[n - 1] = 0;
        s->sherlock_sel = 0; refresh(s); return 1;
    }
    if (key == 30 || key == 31) {   /* up/down */
        if (g_count) s->sherlock_sel = (s->sherlock_sel + (key == 31 ? 1 : g_count - 1)) % g_count;
        return 1;
    }
    if (key >= 32 && key < 127 && !(mods & MOD_CMD)) {
        size_t n = strlen(s->sherlock_query);
        if (n + 1 < sizeof s->sherlock_query) { s->sherlock_query[n] = (char)key; s->sherlock_query[n + 1] = 0; }
        s->sherlock_sel = 0; refresh(s); return 1;
    }
    return 1;
}

void sherlock_paint(Session *s, Fb *fb) {
    if (!s || !fb || !s->sherlock_open) return;
    int w = s->sw < 560 ? s->sw - 40 : 520;
    int h = 92 + MAX_RESULTS * 26;
    if (h > s->sh - 60) h = s->sh - 60;
    int x = (s->sw - w) / 2, y = (s->sh - h) / 2;
    fb_fill(fb, x + 3, y + 3, w, h, 0x66000000u);
    fb_fill(fb, x, y, w, h, desktop_theme_color(THEME_PANEL));
    fb_frame(fb, x, y, w, h, desktop_theme_color(THEME_FRAME));
    fb_text(fb, x + 16, y + 10, desktop_theme_color(THEME_FOREGROUND), "Sherlock 999");
    fb_text(fb, x + w - 150, y + 10, desktop_theme_color(THEME_DISABLED), "Cmd-Space  Esc");
    fb_fill(fb, x + 12, y + 36, w - 24, 26, desktop_theme_color(THEME_MENU));
    fb_frame(fb, x + 12, y + 36, w - 24, 26, desktop_theme_color(THEME_FRAME));
    fb_text(fb, x + 20, y + 41, desktop_theme_color(THEME_FOREGROUND),
            s->sherlock_query[0] ? s->sherlock_query : "Type an application name");
    for (int i = 0; i < g_count && i < MAX_RESULTS; i++) {
        int row_y = y + 72 + i * 26;
        if (row_y + 24 > y + h) break;
        int selected = i == s->sherlock_sel;
        if (selected) fb_fill(fb, x + 12, row_y, w - 24, 24, desktop_theme_color(THEME_MENU));
        fb_text(fb, x + 22, row_y + 5, desktop_theme_color(THEME_FOREGROUND), k_apps[g_results[i].app].name);
    }
    if (!g_count) fb_text(fb, x + 22, y + 78, desktop_theme_color(THEME_DISABLED), "No matching application");
}
