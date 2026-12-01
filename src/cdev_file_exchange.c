#include "os999_cdev.h"
#include "cdev_ui.h"
#include "control_panels.h"
#include "desktop_theme.h"
#include "file_exchange.h"

#include <stdio.h>
#include <string.h>

static const char *const k_exts[] = {"txt", "text", "html", "htm", "mp4", "mov", "qt", "m4v"};
enum { EXT_COUNT = (int)(sizeof k_exts / sizeof k_exts[0]) };

static Rect row_rect(Rect c, int i) { return (Rect){c.x + 12, c.y + 54 + i * 28, c.w - 24, 26}; }

static int fx_event(os999_cdev_t *self, const os999_cdev_host_t *host,
                    const os999_cdev_event_t *ev, Rect c) {
    (void)self; (void)host;
    if (!ev || ev->type != OS999_CDEV_EV_DOWN) return 0;
    for (int i = 0; i < EXT_COUNT; i++)
        if (rect_has(row_rect(c, i), ev->x, ev->y)) {
            Session *s = host ? host->session : NULL;
            if (s) (void)file_exchange_cycle(s, k_exts[i]);
            return 1;
        }
    return 0;
}

static void fx_render(os999_cdev_t *self, const os999_cdev_host_t *host, Fb *fb, Rect c) {
    (void)self;
    uint32_t fg = desktop_theme_color(THEME_FOREGROUND);
    uint32_t dim = desktop_theme_color(THEME_DISABLED);
    cdev_ui_group(fb, (Rect){c.x, c.y + 2, c.w, c.h - 4}, "Open documents with");
    fb_text(fb, c.x + 14, c.y + 28, dim, "Click a row to cycle Automatic / Text Editor / Movie Player.");
    for (int i = 0; i < EXT_COUNT; i++) {
        Rect r = row_rect(c, i);
        int h = host && host->session ? file_exchange_handler(host->session, k_exts[i]) : FILE_EXCHANGE_AUTO;
        fb_fill(fb, r.x, r.y, r.w, r.h, desktop_theme_color(i & 1 ? THEME_PANEL : THEME_MENU));
        char label[64];
        snprintf(label, sizeof label, ".%s", k_exts[i]);
        fb_text(fb, r.x + 10, r.y + 5, fg, label);
        const char *name = file_exchange_handler_name(h);
        int tw = fb_text_width(name);
        fb_text(fb, r.x + r.w - tw - 10, r.y + 5, h ? fg : dim, name);
    }
    fb_text(fb, c.x + 14, c.y + 54 + EXT_COUNT * 28 + 8, dim,
            "Automatic keeps the current Finder behaviour for other extensions.");
}

static const os999_cdev_t k_fx_cdev = {
    .api_version = OS999_CDEV_API_VERSION,
    .id = "file_exchange",
    .title = "File Exchange",
    .summary = "Extension-to-handler mapping for Text and Movie Player",
    .icon_name = "settings",
    .category = OS999_CDEV_CAT_SYSTEM,
    .handle_event = fx_event,
    .render = fx_render,
};

const os999_cdev_t *os999_cdev_file_exchange_module(void) { return &k_fx_cdev; }
