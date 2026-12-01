#include "picture_window.h"
#include "picture_host.h"
#include "session_int.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* PictureViewer: show a still image in a normal OS999 window. The desktop installs a
 * host backend (FFmpeg); tests install a fake so the core stays AV-free. */

static const PictureHostBackend *host;
void picture_host_install(const PictureHostBackend *backend) { host = backend; }
const PictureHostBackend *picture_host_backend(void) { return host; }

int picture_is_name(const char *name) {
    const char *dot = name ? strrchr(name, '.') : NULL;
    if (!dot) return 0;
    return !strcasecmp(dot, ".png") || !strcasecmp(dot, ".jpg") || !strcasecmp(dot, ".jpeg") ||
           !strcasecmp(dot, ".gif") || !strcasecmp(dot, ".webp") || !strcasecmp(dot, ".pict") ||
           !strcasecmp(dot, ".pct") || !strcasecmp(dot, ".ppm") || !strcasecmp(dot, ".pdf");
}

void picture_window_release(Window *w) {
    if (!w || w->kind != WIN_PICTURE || !w->picture) return;
    free(w->picture);
    w->picture = NULL;
    w->picture_w = w->picture_h = 0;
}

int picture_window_open(Session *s, const char *title, const char *rel) {
    if (!s || !rel) return 0;
    for (int i = 0; i < s->nwin; i++)
        if (s->win[i].kind == WIN_PICTURE && !strcmp(s->win[i].rel, rel)) {
            bring_front(s, i); return 0;
        }
    char full[OSPI_PATH], err[240] = "";
    if (volume_join(full, sizeof full, s->root, rel) != 0) return 0;
    if (!host || !host->open) return 0;
    int w = 0, h = 0;
    uint32_t *copy = NULL;
    if (host->open(full, &copy, &w, &h, err, sizeof err) != 0 || !copy || w < 1 || h < 1) {
        free(copy); return 0;
    }
    if ((long long)w * h > 64LL * 1024 * 1024) { free(copy); return 0; }
    if (s->nwin >= OSPI_MAX_WIN) { free(copy); return -1; }
    Window *win = &s->win[s->nwin++];
    memset(win, 0, sizeof *win);
    win->kind = WIN_PICTURE;
    snprintf(win->title, sizeof win->title, "%s", title ? title : "Picture");
    snprintf(win->rel, sizeof win->rel, "%s", rel);
    win->picture = copy;
    win->picture_w = w;
    win->picture_h = h;
    int vw = w > 720 ? 720 : w, vh = h > 560 ? 560 : h;
    win->w = vw + 2;
    win->h = vh + TITLE_H + 2;
    if (win->w < 180) win->w = 180;
    if (win->h < 120) win->h = 120;
    win->x = (s->sw - win->w) / 2;
    win->y = (s->sh - win->h) / 2;
    if (win->x < 8) win->x = 8;
    if (win->y < 32) win->y = 32;
    return 1;
}

void picture_window_paint(Fb *fb, const Window *w) {
    if (!fb || !w || w->kind != WIN_PICTURE || !w->picture) return;
    Layout lay;
    window_layout(w, &lay);
    int cw = lay.content.w, ch = lay.content.h;
    if (cw < 1 || ch < 1 || w->picture_w < 1 || w->picture_h < 1) return;
    int dw, dh;
    if ((long long)cw * w->picture_h <= (long long)ch * w->picture_w) {
        dw = cw; dh = (int)((long long)cw * w->picture_h / w->picture_w);
    } else {
        dh = ch; dw = (int)((long long)ch * w->picture_w / w->picture_h);
    }
    if (dw < 1 || dh < 1) return;
    int dx = lay.content.x + (cw - dw) / 2, dy = lay.content.y + (ch - dh) / 2;
    fb_fill(fb, lay.content.x, lay.content.y, cw, ch, 0xFF000000u);
    for (int y = 0; y < dh; y++) {
        int sy = (int)((long long)y * w->picture_h / dh);
        for (int x = 0; x < dw; x++) {
            int sx = (int)((long long)x * w->picture_w / dw);
            fb->px[(size_t)(dy + y) * (size_t)fb->w + (size_t)(dx + x)] =
                ((uint32_t *)w->picture)[(size_t)sy * (size_t)w->picture_w + (size_t)sx] | 0xFF000000u;
        }
    }
}
