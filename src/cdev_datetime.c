#include "os999_cdev.h"
#include "cdev_ui.h"
#include "control_panels.h"
#include "desktop_theme.h"

#include <stdio.h>
#include <time.h>

/* Date & Time shows the host clock and controls the menu-bar clock format. OS999 does not set the
 * host clock and does not run an NTP client; that remains the host's job, stated plainly below. */

typedef struct { int use24, seconds; } DateTimeState;
static DateTimeState g_dt;

static void sync_session(const DateTimeState *st, const os999_cdev_host_t *host) {
    if (!host || !host->session) return;
    host->session->clock_24h = st->use24 ? 1 : 0;
    host->session->clock_seconds = st->seconds ? 1 : 0;
}

static int dt_load(os999_cdev_t *self, const os999_cdev_host_t *host) {
    (void)self;
    if (host && host->store) {
        if (host->get_bool) {
            g_dt.use24 = host->get_bool(host->store, "date_time", "use_24_hour", 0);
            g_dt.seconds = host->get_bool(host->store, "date_time", "show_seconds", 0);
        }
    }
    sync_session(&g_dt, host);
    return 0;
}

static int dt_init(os999_cdev_t *self, const os999_cdev_host_t *host) {
    self->priv = &g_dt;
    g_dt = (DateTimeState){0, 0};
    return dt_load(self, host);
}

static void dt_shutdown(os999_cdev_t *self) { self->priv = NULL; }

static int dt_save(os999_cdev_t *self, const os999_cdev_host_t *host) {
    (void)self;
    if (!host || !host->store || !host->flush_store) return -1;
    if (host->set_bool) {
        host->set_bool(host->store, "date_time", "use_24_hour", g_dt.use24);
        host->set_bool(host->store, "date_time", "show_seconds", g_dt.seconds);
    }
    return host->flush_store(host->store);
}

static Rect use24_chk(Rect c) { return (Rect){c.x + 16, c.y + 30, 300, 24}; }
static Rect sec_chk(Rect c) { return (Rect){c.x + 16, c.y + 58, 300, 24}; }

static int dt_event(os999_cdev_t *self, const os999_cdev_host_t *host,
                    const os999_cdev_event_t *ev, Rect c) {
    if (!ev) return 0;
    if (ev->type == OS999_CDEV_EV_KEY && !(ev->mods & MOD_CMD)) {
        if (ev->key == '2') { g_dt.use24 = !g_dt.use24; }
        else if (ev->key == 's') { g_dt.seconds = !g_dt.seconds; }
        else return 0;
        sync_session(&g_dt, host); dt_save(self, host);
        return 1;
    }
    if (ev->type != OS999_CDEV_EV_DOWN) return 0;
    if (rect_has(use24_chk(c), ev->x, ev->y)) g_dt.use24 = !g_dt.use24;
    else if (rect_has(sec_chk(c), ev->x, ev->y)) g_dt.seconds = !g_dt.seconds;
    else return 0;
    sync_session(&g_dt, host);
    dt_save(self, host);
    return 1;
}

static void dt_render(os999_cdev_t *self, const os999_cdev_host_t *host, Fb *fb, Rect c) {
    (void)self;
    uint32_t fg = desktop_theme_color(THEME_FOREGROUND);
    uint32_t dim = desktop_theme_color(THEME_DISABLED);
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char date[64] = "unknown", zone[32] = "unknown", preview[32] = "";
    strftime(date, sizeof date, "%A, %B %d, %Y", &tm);
    strftime(zone, sizeof zone, "%Z", &tm);
    strftime(preview, sizeof preview, g_dt.use24 ? (g_dt.seconds ? "%H:%M:%S" : "%H:%M")
                                                  : (g_dt.seconds ? "%I:%M:%S %p" : "%I:%M %p"), &tm);

    cdev_ui_group(fb, (Rect){c.x, c.y + 2, c.w, 96}, "Menu Bar Clock");
    cdev_ui_icon(fb, c.x + 16, c.y + 28, "clock");
    cdev_ui_checkbox(fb, use24_chk(c), "Use 24-hour time", g_dt.use24);
    cdev_ui_checkbox(fb, sec_chk(c), "Show seconds", g_dt.seconds);
    fb_text(fb, c.x + 16, c.y + 88, dim, "The menu bar redraws with the new format immediately.");

    cdev_ui_group(fb, (Rect){c.x, c.y + 112, c.w, 150}, "Host Date & Time");
    fb_text(fb, c.x + 16, c.y + 138, fg, date);
    char line[96];
    snprintf(line, sizeof line, "%s  (%s)", preview, zone);
    fb_text(fb, c.x + 16, c.y + 162, fg, line);
    fb_text(fb, c.x + 16, c.y + 190, dim,
            "OS999 reads the host clock and time zone. It does not set the host clock and does not run an");
    fb_text(fb, c.x + 16, c.y + 208, dim,
            "NTP client; network time remains managed by macOS. This panel only changes the displayed format.");
    (void)host;
}

static const os999_cdev_t k_dt_cdev = {
    .api_version = OS999_CDEV_API_VERSION,
    .id = "date_time",
    .title = "Date & Time",
    .summary = "Host clock display and menu-bar time format",
    .icon_name = "clock",
    .category = OS999_CDEV_CAT_SYSTEM,
    .init = dt_init,
    .shutdown = dt_shutdown,
    .load_state = dt_load,
    .save_state = dt_save,
    .handle_event = dt_event,
    .render = dt_render,
};

const os999_cdev_t *os999_cdev_datetime_module(void) { return &k_dt_cdev; }
