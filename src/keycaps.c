#include "keycaps.h"
#include "desktop_theme.h"
#include "session_int.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static const char *const rows[4] = {
    "1234567890-=",
    "QWERTYUIOP[]",
    "ASDFGHJKL;'",
    "ZXCVBNM,./",
};
static const int widths[4] = {12, 12, 11, 10};

int keycaps_command(Session *s, int cmd) {
    if (cmd != CMD_KEYCAPS || !s) return 0;
    for (int i = 0; i < s->nwin; i++)
        if (s->win[i].kind == WIN_KEYCAPS) { bring_front(s, i); return 1; }
    if (s->nwin >= OSPI_MAX_WIN) return 1;
    Window *w = &s->win[s->nwin++];
    memset(w, 0, sizeof *w);
    w->kind = WIN_KEYCAPS;
    snprintf(w->title, sizeof w->title, "Key Caps");
    w->w = 560; w->h = 250;
    w->x = (s->sw - w->w) / 2; w->y = (s->sh - w->h) / 2;
    if (w->x < 8) w->x = 8;
    if (w->y < 32) w->y = 32;
    return 1;
}

int keycaps_key(Session *s, int key, int mods) {
    (void)mods;
    if (!s || s->nwin < 1) return 0;
    Window *w = &s->win[s->nwin - 1];
    if (w->kind != WIN_KEYCAPS) return 0;
    if (key >= 32 && key < 127) w->keycaps_last = toupper((unsigned char)key);
    return 0;   /* Key Caps observes; it never consumes the key. */
}

void keycaps_paint(Fb *fb, const Window *w) {
    if (!fb || !w || w->kind != WIN_KEYCAPS) return;
    Layout lay;
    window_layout(w, &lay);
    uint32_t fg = desktop_theme_color(THEME_FOREGROUND);
    fb_fill(fb, lay.content.x, lay.content.y, lay.content.w, lay.content.h, desktop_theme_color(THEME_MENU));
    int kw = (lay.content.w - 24) / 12;
    if (kw < 18) kw = 18;
    int kh = 34, gap = 5;
    int top = lay.content.y + 12;
    for (int r = 0; r < 4; r++) {
        int y = top + r * (kh + gap);
        int x = lay.content.x + 12 + (r == 0 ? 0 : r == 2 ? kw / 2 : kw / 4);
        for (int k = 0; k < widths[r]; k++) {
            char label[2] = {rows[r][k], 0};
            int pressed = w->keycaps_last && (char)w->keycaps_last == rows[r][k];
            Rect key = {x + k * (kw + gap), y, kw, kh};
            fb_fill(fb, key.x, key.y, key.w, key.h,
                    desktop_theme_color(pressed ? THEME_ACCENT : THEME_PANEL));
            fb_frame(fb, key.x, key.y, key.w, key.h, desktop_theme_color(THEME_FRAME));
            int tw = fb_text_width(label), th = typeface_line_height(0);
            fb_text(fb, key.x + (key.w - tw) / 2, key.y + (key.h - th) / 2, fg, label);
        }
    }
    int y = top + 4 * (kh + gap);
    Rect space = {lay.content.x + 12 + 2 * (kw + gap), y, (kw + gap) * 7 - gap, kh};
    fb_fill(fb, space.x, space.y, space.w, space.h, desktop_theme_color(THEME_PANEL));
    fb_frame(fb, space.x, space.y, space.w, space.h, desktop_theme_color(THEME_FRAME));
    const char *hint = "Press a key";
    fb_text(fb, lay.content.x + 12, y + 6, desktop_theme_color(THEME_DISABLED), hint);
}
