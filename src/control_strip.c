#include "control_strip.h"
#include "control_panels.h"
#include "desktop_theme.h"
#include "menu.h"

#include <stdio.h>

/* OS 9-style Control Strip: a small bottom-left bar with volume/mute, the current
 * display size, network and audio shortcuts, and a collapse tab. It is drawn above
 * Finder windows but below menus and dialogs. */

enum { STRIP_H = 30, STRIP_W = 344, TAB_W = 30, TAB_H = 22 };

static void save_visible(Session *s) {
    char path[OSPI_PATH + 48];
    if (snprintf(path, sizeof path, "%s/.os999-control-strip", s->root) >= (int)sizeof path) return;
    FILE *f = fopen(path, "w");
    if (f) { fputc(s->control_strip_visible ? '1' : '0', f); fclose(f); }
}

void control_strip_init(Session *s) {
    if (!s) return;
    s->control_strip_visible = 0;
    char path[OSPI_PATH + 48];
    if (snprintf(path, sizeof path, "%s/.os999-control-strip", s->root) >= (int)sizeof path) return;
    FILE *f = fopen(path, "r");
    if (!f) return;
    int c = fgetc(f);
    fclose(f);
    if (c == '1') s->control_strip_visible = 1;
}

static Rect strip_rect(const Session *s) {
    int w = s->sw - 16 < STRIP_W ? s->sw - 16 : STRIP_W;
    if (w < 180) w = 180;
    return (Rect){8, s->sh - 68, w, STRIP_H};   /* keep the overflow footer clickable */
}
static Rect tab_rect(const Session *s) { return (Rect){8, s->sh - 28, TAB_W, TAB_H}; }
static Rect collapse_rect(Rect r) { return (Rect){r.x + 4, r.y + 3, 24, r.h - 6}; }
static Rect vol_down_rect(Rect r) { return (Rect){r.x + 32, r.y + 3, 22, r.h - 6}; }
static Rect mute_rect(Rect r) { return (Rect){r.x + 56, r.y + 3, 34, r.h - 6}; }
static Rect vol_up_rect(Rect r) { return (Rect){r.x + 92, r.y + 3, 22, r.h - 6}; }
static Rect res_rect(Rect r) { return (Rect){r.x + 120, r.y + 3, 72, r.h - 6}; }
static Rect net_rect(Rect r) { return (Rect){r.x + 196, r.y + 3, 44, r.h - 6}; }
static Rect audio_rect(Rect r) { return (Rect){r.x + 244, r.y + 3, 48, r.h - 6}; }

static void button(Fb *fb, Rect r, const char *label, int active) {
    fb_fill(fb, r.x, r.y, r.w, r.h, desktop_theme_color(active ? THEME_MENU : THEME_PANEL));
    fb_frame(fb, r.x, r.y, r.w, r.h, desktop_theme_color(THEME_FRAME));
    int tw = fb_text_width(label);
    fb_text(fb, r.x + (r.w - tw) / 2, r.y + (r.h - typeface_line_height(0)) / 2,
            desktop_theme_color(THEME_FOREGROUND), label);
}

void control_strip_draw(Session *s, Fb *fb) {
    if (!s || !fb) return;
    if (!s->control_strip_visible) {
        button(fb, tab_rect(s), ">>", 0);
        return;
    }
    Rect r = strip_rect(s);
    fb_fill(fb, r.x, r.y, r.w, r.h, desktop_theme_color(THEME_PANEL));
    fb_frame(fb, r.x, r.y, r.w, r.h, desktop_theme_color(THEME_FRAME));
    button(fb, collapse_rect(r), "<<", 0);
    button(fb, vol_down_rect(r), "-", 0);
    char vol[16]; snprintf(vol, sizeof vol, "%d", s->system_volume);
    button(fb, mute_rect(r), s->sound_muted ? "Mute" : vol, s->sound_muted);
    button(fb, vol_up_rect(r), "+", 0);
    char res[24]; snprintf(res, sizeof res, "%dx%d", s->sw, s->sh);
    button(fb, res_rect(r), res, 0);
    button(fb, net_rect(r), "Net", 0);
    button(fb, audio_rect(r), "Audio", 0);
}

static void save_volume(Session *s) {
    os999_cp_store_t *store = control_panels_store(s);
    if (store && os999_cp_store_set_int(store, "sound", "volume", s->system_volume) == 0 &&
        os999_cp_store_set_bool(store, "sound", "muted", s->sound_muted) == 0)
        (void)os999_cp_store_save(store);
}

int control_strip_down(Session *s, int x, int y, int clicks) {
    (void)clicks;
    if (!s) return 0;
    if (!s->control_strip_visible) {
        if (!rect_has(tab_rect(s), x, y)) return 0;
        s->control_strip_visible = 1;
        save_visible(s);
        return 1;
    }
    Rect r = strip_rect(s);
    if (!rect_has(r, x, y)) return 0;
    if (rect_has(collapse_rect(r), x, y)) { s->control_strip_visible = 0; save_visible(s); }
    else if (rect_has(vol_down_rect(r), x, y)) {
        if (s->system_volume > 0) s->system_volume -= 5;
        s->volume_sync_request = 1; save_volume(s);
    } else if (rect_has(vol_up_rect(r), x, y)) {
        if (s->system_volume < 100) s->system_volume += 5;
        s->volume_sync_request = 1; save_volume(s);
    } else if (rect_has(mute_rect(r), x, y)) {
        s->sound_muted = !s->sound_muted;
        s->host_sound_enabled = !s->sound_muted;
        menu_set_sound_enabled(s->host_sound_enabled);
        save_volume(s);
    } else if (rect_has(res_rect(r), x, y)) {
        if (control_panels_can_open()) control_panels_open_module(s, "monitors");
    } else if (rect_has(net_rect(r), x, y)) {
        if (control_panels_can_open()) control_panels_open_module(s, "network");
    } else if (rect_has(audio_rect(r), x, y)) {
        if (control_panels_can_open()) control_panels_open_module(s, "sound");
    }
    return 1;
}
