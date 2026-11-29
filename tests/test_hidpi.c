/* HiDPI rendering: the frame buffer holds render-scale times
 * the logical size, layout stays in logical points. Scenes are painted at
 * scales 1, 2 and 3 between guard regions and compared with the 1x frame.
 * Headless: nothing here opens a window. */
#include "display_modes.h"
#include "session_int.h"
#include "control_panels.h"
#include "desktop_assets.h"
#include "desktop_guest.h"
#include "desktop_wallpaper.h"
#include "runtime_bridge.h"
#include "draw.h"
#include "archive_fs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(c) do { if (!(c)) { failures++; fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); } } while (0)

enum { GUARD = 8192 };
static const uint32_t SENTINEL = 0x00C0FFEEu;   /* alpha 0: never a painted pixel */

typedef struct { uint32_t *base, *px; int w, h, scale; size_t pixels; } Frame;

static Frame frame_new(int w, int h, int scale, uint32_t fill) {
    Frame f = {.w = w, .h = h, .scale = scale, .pixels = (size_t)w * h * scale * scale};
    f.base = malloc((f.pixels + 2 * GUARD) * sizeof *f.base);
    CHECK(f.base);
    if (!f.base) exit(1);
    for (size_t i = 0; i < f.pixels + 2 * GUARD; i++) f.base[i] = i < GUARD || i >= GUARD + f.pixels ? SENTINEL : fill;
    f.px = f.base + GUARD;
    return f;
}

static uint32_t at(const Frame *f, int dx, int dy) { return f->px[(size_t)dy * ((size_t)f->w * f->scale) + dx]; }

/* Guards intact and, when asked, every device pixel painted. */
static void frame_check(const Frame *f, int covered, const char *what) {
    size_t damaged = 0, unpainted = 0;
    for (size_t i = 0; i < GUARD; i++) damaged += f->base[i] != SENTINEL || f->base[GUARD + f->pixels + i] != SENTINEL;
    for (size_t i = 0; covered && i < f->pixels; i++) unpainted += f->px[i] == SENTINEL;
    if (damaged || unpainted)
        fprintf(stderr, "  %dx%d at %dx %s: %zu guard words damaged, %zu pixels unpainted\n",
                f->w, f->h, f->scale, what, damaged, unpainted);
    CHECK(damaged == 0);
    CHECK(unpainted == 0);
}

/* Compare a scaled frame with the 1x frame of the same scene. Returns how many
 * logical points have a device block that is not the 1x pixel replicated (the
 * places that became sharper). *solid_bad counts points in flat areas (a
 * uniform 5x5 neighbourhood at 1x) whose block is not exactly that colour. */
static size_t compare(const Frame *one, const Frame *hi, size_t *solid_bad) {
    size_t differ = 0, bad = 0;
    int s = hi->scale;
    for (int y = 0; y < one->h; y++) for (int x = 0; x < one->w; x++) {
        uint32_t c = at(one, x, y);
        int same = 1, solid = x >= 2 && y >= 2 && x < one->w - 2 && y < one->h - 2;
        for (int j = 0; same && j < s; j++) for (int i = 0; i < s; i++) if (at(hi, x * s + i, y * s + j) != c) { same = 0; break; }
        if (same) continue;
        differ++;
        for (int j = -2; solid && j <= 2; j++) for (int i = -2; i <= 2; i++) if (at(one, x + i, y + j) != c) { solid = 0; break; }
        bad += solid;
    }
    if (solid_bad) *solid_bad = bad;
    return differ;
}

static void paint(Session *s, Frame *f) {
    fb_set_screen_scale(f->scale);
    session_paint(s, f->px, f->w, f->h);
    fb_set_screen_scale(1);
}

/* OS999_HIDPI_DUMP=DIR writes frames there as PPM, to look at off-screen renders. */
static void dump(const Frame *f, const char *name) {
    const char *dir = getenv("OS999_HIDPI_DUMP");
    char path[700];
    if (!dir || snprintf(path, sizeof path, "%s/%s-%dx%d@%dx.ppm", dir, name, f->w, f->h, f->scale) >= (int)sizeof path) return;
    FILE *out = fopen(path, "wb");
    if (!out) return;
    fprintf(out, "P6\n%d %d\n255\n", f->w * f->scale, f->h * f->scale);
    for (size_t i = 0; i < f->pixels; i++) fputc((int)(f->px[i] >> 16) & 255, out), fputc((int)(f->px[i] >> 8) & 255, out), fputc((int)f->px[i] & 255, out);
    fclose(out);
}

static void test_scale_selection(void) {
    static const struct { int w, h, dw, dh, forced, max, want; } rows[] = {
        {1024, 768, 1024, 768, 0, 0, 1},     /* 100% on a 1x display */
        {1024, 768, 2048, 1536, 0, 0, 2},    /* 100% on a Retina display */
        {1024, 768, 768, 576, 0, 0, 1},      /* 75% on 1x: rendered at 1x, shown smaller */
        {1024, 768, 1536, 1152, 0, 0, 2},    /* 75% on Retina, or 150% on 1x */
        {1024, 768, 1280, 960, 0, 0, 2},     /* 125% on 1x: rendered at 2x, averaged down */
        {1024, 768, 3072, 2304, 0, 0, 3},    /* 150% on Retina */
        {1024, 768, 4096, 3072, 0, 0, 4},    /* 200% on Retina: exactly the 4096 limit */
        {1024, 768, 8192, 6144, 0, 0, 4},    /* never above FB_MAX_SCALE */
        {1024, 768, 2047, 1535, 0, 0, 2},    /* a rounded drawable still counts as 2x */
        {1024, 768, 2060, 1545, 0, 0, 2},    /* under 1/32 short of the next step */
        {1024, 768, 2100, 1575, 0, 0, 3},
        {1920, 1200, 3840, 2400, 0, 0, 2},   /* the largest mode at 2x */
        {1920, 1200, 7680, 4800, 0, 0, 2},   /* 3x would be 5760 wide: held at 2x */
        {1200, 1920, 2400, 3840, 0, 0, 2},   /* portrait: the long side decides */
        {1280, 960, 5120, 3840, 0, 0, 3},    /* 4x would be 5120 wide */
        {480, 854, 960, 1708, 0, 0, 2},
        {480, 854, 1920, 3416, 0, 0, 4},
        {1024, 768, 2048, 1536, 1, 0, 1},    /* OSPI_RENDER_SCALE=1 forces the old path */
        {1024, 768, 1024, 768, 3, 0, 3},     /* forced up on a 1x display */
        {1920, 1200, 1920, 1200, 4, 0, 2},   /* a forced scale keeps the size limit */
        {1024, 768, 4096, 3072, 0, 2048, 2}, /* a renderer with 2048 textures */
        {1024, 768, 2048, 1536, 0, 1024, 1},
        {1024, 768, 0, 0, 0, 0, 1},          /* no drawable known */
        {0, 0, 2048, 1536, 0, 0, 1},
    };
    for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
        int got = display_render_scale(rows[i].w, rows[i].h, rows[i].dw, rows[i].dh, rows[i].forced, rows[i].max);
        if (got != rows[i].want) fprintf(stderr, "  scale row %zu: got %d, want %d\n", i, got, rows[i].want);
        CHECK(got == rows[i].want);
        CHECK(got >= 1 && got <= FB_MAX_SCALE && (rows[i].w < 1 || rows[i].w * got <= FB_MAX_DEVICE || got == 1));
    }
    for (int i = 0; i < DISPLAY_MODE_COUNT; i++) {   /* every mode on a 2x display stays inside the limit */
        int w, h;
        display_mode_size(i, &w, &h);
        int got = display_render_scale(w, h, w * 2, h * 2, 0, 0);
        CHECK(got == 2 && w * got <= FB_MAX_DEVICE && h * got <= FB_MAX_DEVICE);
    }
    fb_set_screen_scale(0); CHECK(fb_screen_scale() == 1);
    fb_set_screen_scale(9); CHECK(fb_screen_scale() == FB_MAX_SCALE);
    fb_set_screen_scale(1);
}

/* Fills, frames, lines, inversion and clipping are the 1x result replicated. */
static void test_primitives(void) {
    Frame one = frame_new(40, 30, 1, 0xFF101010u);
    for (int scale = 1; scale <= FB_MAX_SCALE; scale++) {
        Frame f = frame_new(40, 30, scale, 0xFF101010u);
        Frame *targets[2] = {&one, &f};
        for (int t = scale == 1 ? 0 : 1; t < 2; t++) {
            Fb fb;
            fb_init_scaled(&fb, targets[t]->px, 40, 30, targets[t]->scale);
            CHECK(fb_scale(&fb) == targets[t]->scale && fb.w == 40 && fb.h == 30);
            fb_fill(&fb, -5, -5, 20, 12, 0xFFAA0000u);
            fb_frame(&fb, 3, 4, 30, 20, 0xFF00AA00u);
            fb_hline(&fb, 0, 29, 400, 0xFF0000AAu);
            fb_clip(&fb, 10, 10, 12, 9);
            fb_fill(&fb, 0, 0, 40, 30, 0xFFFFFFFFu);
            fb_invert(&fb, 12, 12, 100, 3);
            fb_unclip(&fb);
            fb_fill(&fb, 39, 0, 5, 40, 0xFF123456u);
            fb_fill(&fb, 2147483000, 5, 100, 5, 0xFFFF00FFu);   /* far outside: nothing */
            int x0, y0, x1, y1;
            CHECK(!fb_device_rect(&fb, INT_MAX - 1, 0, 10, 1, &x0, &y0, &x1, &y1));
            fb_clip(&fb, INT_MAX - 1, 0, 10, 1);
            CHECK(!fb_device_px(&fb, 0, 0));
            fb_unclip(&fb);
        }
        frame_check(&f, 1, "primitives");
        size_t bad = 0;
        CHECK(compare(&one, &f, &bad) == 0);
        /* a 1-point frame line is `scale` device pixels thick */
        CHECK(at(&f, 3 * scale, 15 * scale) == 0xFF00AA00u && at(&f, 4 * scale - 1, 15 * scale) == 0xFF00AA00u);
        CHECK(at(&f, 4 * scale, 15 * scale) != 0xFF00AA00u);
        free(f.base);
    }
    /* fb_blit: nearest lands in the device rectangle and obeys the clip */
    static const uint32_t src[4] = {0xFF000001u, 0xFF000002u, 0xFF000003u, 0xFF000004u};
    for (int scale = 1; scale <= 3; scale++) {
        Frame f = frame_new(10, 10, scale, 0xFF777777u);
        Fb fb;
        fb_init_scaled(&fb, f.px, 10, 10, scale);
        fb_blit(&fb, 2, 3, 4, 4, src, 2, 2, 0);
        CHECK(at(&f, 2 * scale, 3 * scale) == src[0] && at(&f, 6 * scale - 1, 3 * scale) == src[1]);
        CHECK(at(&f, 2 * scale, 7 * scale - 1) == src[2] && at(&f, 6 * scale - 1, 7 * scale - 1) == src[3]);
        CHECK(at(&f, 2 * scale - 1, 3 * scale) == 0xFF777777u && at(&f, 6 * scale, 5 * scale) == 0xFF777777u);
        CHECK(at(&f, 4 * scale - 1, 5 * scale - 1) == src[0] && at(&f, 4 * scale, 5 * scale) == src[3]);
        fb_clip(&fb, 0, 0, 3, 10);
        fb_blit(&fb, -4, -4, 20, 20, src + 3, 1, 1, FB_BLIT_SMOOTH | FB_BLIT_ALPHA);
        CHECK(at(&f, 3 * scale - 1, 9 * scale) == src[3] && at(&f, 3 * scale, 9 * scale) == 0xFF777777u);
        frame_check(&f, 1, "blit");
        free(f.base);
    }
    free(one.base);
}

/* Text: metrics never change; the pixels are rasterised at the device size. */
static void test_text(void) {
    static const char *lines[4] = {"File Edit View Special", "The quick brown fox, 0123456789", "OS999", "Starting up"};
    int width[4], height[4];
    for (int body = 0; body < 4; body++) { width[body] = typeface_width(body, lines[body], -1); height[body] = typeface_line_height(body); }
    Frame one = frame_new(700, 150, 1, C_WHITE);
    for (int scale = 1; scale <= 3; scale++) {
        Frame f = scale == 1 ? one : frame_new(700, 150, scale, C_WHITE);
        Fb fb;
        fb_init_scaled(&fb, f.px, 700, 150, scale);
        int y = 4;
        for (int body = 0; body < 4; body++) {
            CHECK(typeface_width(body, lines[body], -1) == width[body] && typeface_line_height(body) == height[body]);
            typeface_draw(&fb, body, 10, y, C_BLACK, lines[body], -1);
            y += height[body] + 6;
        }
        fb_clip(&fb, 400, 100, 30, 6);
        fb_text(&fb, 380, 98, 0xFFFF0000u, "clipped clipped clipped");
        fb_unclip(&fb);
        frame_check(&f, 1, "text");
        dump(&f, "text");
        size_t ink = 0, outside = 0, red_outside = 0;
        for (int dy = 0; dy < 150 * scale; dy++) for (int dx = 0; dx < 700 * scale; dx++) {
            uint32_t c = at(&f, dx, dy);
            if (c == C_WHITE) continue;
            int x = dx / scale, yy = dy / scale, red = ((c >> 16) & 255) > (c & 255);
            ink++;
            if (red) red_outside += x < 400 || x >= 430 || yy < 100 || yy >= 106;
            else outside += x < 8 || x > 10 + width[2] + 40 + 300 || yy < 2 || yy > y + 2;
        }
        CHECK(ink > 200u * (unsigned)scale && outside == 0 && red_outside == 0);
        if (scale > 1) {
            size_t bad = 0, differ = compare(&one, &f, &bad);
            /* With outline fonts the 2x glyphs are new shapes, not doubled pixels. */
            if (typeface_ready()) CHECK(differ > 300);
            else CHECK(differ == 0);
            CHECK(bad == 0);
            free(f.base);
        }
    }
    free(one.base);
}

static const uint32_t PAPER = 0xFFFE01FDu;   /* a colour no icon uses */

static size_t ink_count(const Frame *f, uint32_t paper) {
    size_t n = 0;
    for (size_t i = 0; i < f->pixels; i++) n += f->px[i] != paper;
    return n;
}

/* Icons: the HD sets above 1x, the pixel set replicated when they are missing. */
static void test_icons(const char *icl8, const char *plain_copy) {
    static const char *names[] = {"folder", "trash_empty", "hard_disk", "document", "application"};
    for (int pass = 0; pass < 2; pass++) {   /* 0: HD sets beside the file, 1: a copy with none */
        CHECK(desktop_assets_load(pass ? plain_copy : icl8));
        for (size_t n = 0; n < sizeof names / sizeof *names; n++) {
            Frame one = frame_new(48, 48, 1, PAPER);
            Fb fb;
            fb_init(&fb, one.px, 48, 48);
            CHECK(desktop_asset_draw(&fb, 8, 8, names[n]));
            size_t base = ink_count(&one, PAPER);
            CHECK(base > 100);
            for (int scale = 2; scale <= FB_MAX_SCALE; scale++) {
                Frame f = frame_new(48, 48, scale, PAPER);
                fb_init_scaled(&fb, f.px, 48, 48, scale);
                CHECK(desktop_asset_draw(&fb, 8, 8, names[n]));
                frame_check(&f, 1, names[n]);
                if (!pass) dump(&f, names[n]);
                size_t stray = 0, differ = compare(&one, &f, NULL), ink = ink_count(&f, PAPER);
                for (int dy = 0; dy < 48 * scale; dy++) for (int dx = 0; dx < 48 * scale; dx++)
                    if (at(&f, dx, dy) != PAPER && (dx < 8 * scale || dy < 8 * scale || dx >= 40 * scale || dy >= 40 * scale)) stray++;
                CHECK(stray == 0);
                if (pass) CHECK(differ == 0);   /* pixel art stays pixel art */
                else {
                    CHECK(differ > 40);         /* smooth art, not doubled pixels */
                    CHECK(ink > base * (size_t)scale * scale * 6 / 10 && ink < base * (size_t)scale * scale * 16 / 10);
                }
                free(f.base);
            }
            free(one.base);
        }
        Frame f = frame_new(48, 48, 2, PAPER);   /* an unknown name draws nothing at any scale */
        Fb fb;
        fb_init_scaled(&fb, f.px, 48, 48, 2);
        CHECK(!desktop_asset_draw(&fb, 8, 8, "not-an-icon") && ink_count(&f, PAPER) == 0);
        free(f.base);
    }
}

typedef struct { Layout lay; Rect icon[2], hit[2], menu[16], item[8]; int menus, clicked_menu, desk_sel, windows, tw, th; } Geometry;

/* Everything that places or hit-tests, taken after a paint at the given scale. */
static void geometry(Session *s, Geometry *g) {
    memset(g, 0, sizeof *g);
    if (s->nwin) window_layout(&s->win[s->nwin - 1], &g->lay);
    for (int i = 0; i < 2; i++) session_desktop_icon_rect(s, i, &g->icon[i], &g->hit[i]);
    menu_update(s);
    g->menus = menu_count();
    for (int m = 0; m < g->menus && m < 16; m++) menu_title_rect(m, &g->menu[m]);
    for (int row = 0; row < menu_nitems(1) && row < 8; row++) menu_item_rect(1, row, &g->item[row]);
    g->tw = fb_text_width("Monitors & Display") + typeface_width(1, "Body text", -1);
    g->th = typeface_line_height(0) * 100 + typeface_line_height(1);
    int saved_menu = s->menu, saved_sel = s->desk_sel, saved_dialog = s->dialog;
    s->menu = s->menu_hot = -1;
    if (!saved_dialog && !control_panels_active()) {
        session_down(s, g->menu[1].x + g->menu[1].w / 2, g->menu[1].y + g->menu[1].h / 2, 1);
        g->clicked_menu = s->menu;
        session_up(s, g->menu[1].x + g->menu[1].w / 2, g->menu[1].y + g->menu[1].h / 2);
        s->menu = s->menu_hot = -1; s->down = s->drag = 0;
        session_down(s, g->hit[1].x + g->hit[1].w / 2, g->hit[1].y + g->hit[1].h / 2, 1);
        session_up(s, g->hit[1].x + g->hit[1].w / 2, g->hit[1].y + g->hit[1].h / 2);
        g->desk_sel = s->desk_sel;
    }
    g->windows = s->nwin;
    s->menu = saved_menu; s->menu_hot = saved_menu >= 0 ? 0 : -1; s->desk_sel = saved_sel; s->down = s->drag = 0;
}

enum { SCENE_DESKTOP, SCENE_MENU, SCENE_PANEL, SCENE_DIALOG, SCENES };
static const char *scene_name[SCENES] = {"desktop and folder window", "open menu", "control panel", "dialog"};

static void scene(Session *s, int which) {
    control_panels_close();
    s->dialog = 0; s->menu = s->menu_hot = -1; s->desk_sel = -1;
    if (which == SCENE_MENU) { menu_update(s); s->menu = 1; s->menu_hot = 0; }
    if (which == SCENE_PANEL) session_command(s, CMD_CP_MONITORS);
    if (which == SCENE_DIALOG) dialog_info(s, "About This Test", "A dialog with body text, painted at every render scale.");
}

/* hd_icons 0: the icon pack has no HD sets, so text is the only thing that may differ. */
static void test_scenes(Session *s, int hd_icons) {
    static const int modes[4][2] = {{1024, 768}, {640, 480}, {480, 854}, {1920, 1200}};
    for (int m = 0; m < 4; m++) {
        int w = modes[m][0], h = modes[m][1];
        scene(s, SCENE_DESKTOP);
        CHECK(display_mode_apply(s, w, h) == 0);
        int cap = display_render_scale(w, h, w * 8, h * 8, 0, 0);
        for (int which = 0; which < SCENES; which++) {
            scene(s, which);
            Frame one = frame_new(w, h, 1, SENTINEL);
            paint(s, &one);
            frame_check(&one, 1, scene_name[which]);
            if (hd_icons) dump(&one, scene_name[which]);
            Geometry base, now;
            geometry(s, &base);
            for (int scale = 2; scale <= 3 && scale <= cap; scale++) {
                Frame f = frame_new(w, h, scale, SENTINEL);
                paint(s, &f);
                frame_check(&f, 1, scene_name[which]);
                CHECK(s->sw == w && s->sh == h && OSPI_W == w && OSPI_H == h);
                fb_set_screen_scale(scale);
                geometry(s, &now);
                fb_set_screen_scale(1);
                CHECK(memcmp(&base, &now, sizeof base) == 0);   /* layout, hit tests and metrics */
                size_t bad = 0, differ = compare(&one, &f, &bad);
                if (bad || (typeface_ready() && !differ))
                    fprintf(stderr, "  %dx%d at %dx %s (hd icons %d): %zu points differ, %zu in flat areas\n",
                            w, h, scale, scene_name[which], hd_icons, differ, bad);
                if (!hd_icons) CHECK(bad == 0);                 /* flat areas and chrome: exactly the 1x pixels */
                if (typeface_ready()) CHECK(differ > 100);      /* text is not the 1x frame doubled */
                CHECK(differ < (size_t)w * h / 4);              /* and most of the frame is unchanged */
                if (hd_icons) dump(&f, scene_name[which]);
                free(f.base);
            }
            free(one.base);
        }
    }
    scene(s, SCENE_DESKTOP);
    CHECK(display_mode_apply(s, 1024, 768) == 0);
}

/* Colour depth, brightness, gamma: per device pixel. Scanlines: per logical line. */
static void test_display_effects(Session *s) {
    scene(s, SCENE_DESKTOP);
    for (int scale = 1; scale <= 3; scale++) {
        Frame plain = frame_new(1024, 768, scale, SENTINEL), fx = frame_new(1024, 768, scale, SENTINEL);
        paint(s, &plain);
        s->display_scanlines = 1;
        paint(s, &fx);
        size_t wrong = 0;
        for (int dy = 0; dy < 768 * scale; dy++) for (int dx = 0; dx < 1024 * scale; dx++) {
            uint32_t p = at(&plain, dx, dy), want = p;
            if ((dy / scale) & 1) want = 0xFF000000u | (((p >> 16) & 255) * 86 / 100) << 16 | (((p >> 8) & 255) * 86 / 100) << 8 | ((p & 255) * 86 / 100);
            wrong += at(&fx, dx, dy) != want;
        }
        CHECK(wrong == 0);
        s->display_scanlines = 0;
        s->display_color_mode = 2;   /* six levels per channel */
        paint(s, &fx);
        for (size_t i = 0; i < fx.pixels; i++)
            wrong += ((fx.px[i] >> 16) & 255) % 51 || ((fx.px[i] >> 8) & 255) % 51 || (fx.px[i] & 255) % 51;
        CHECK(wrong == 0);
        s->display_color_mode = 0;
        frame_check(&fx, 1, "display effects");
        free(plain.base); free(fx.base);
    }
}

/* A classic application's frame lands in its image rectangle in device pixels. */
static void test_guest_frame(void) {
    static uint32_t guest[64 * 48];
    for (int i = 0; i < 64 * 48; i++) guest[i] = 0xFF2468ACu;
    GuestWindow gw = {0};
    guest_window_layout(&gw, 64, 48, 1, 0, 0);
    for (int scale = 1; scale <= 3; scale++) {
        Frame f = frame_new(OSPI_W, OSPI_H, scale, 0xFF000000u);
        fb_set_screen_scale(scale);
        draw_guest_window(f.px, &gw, guest, 64, 48, RUNTIME_BRIDGE_READY, "Game", "");
        fb_set_screen_scale(1);
        size_t inside = 0, outside = 0;
        for (int dy = 0; dy < OSPI_H * scale; dy++) for (int dx = 0; dx < OSPI_W * scale; dx++) {
            int in = dx >= gw.image_x * scale && dx < (gw.image_x + gw.image_w) * scale &&
                     dy >= gw.image_y * scale && dy < (gw.image_y + gw.image_h) * scale;
            if (at(&f, dx, dy) == 0xFF2468ACu) { if (in) inside++; else outside++; }
        }
        CHECK(inside == (size_t)gw.image_w * gw.image_h * scale * scale && outside == 0);
        frame_check(&f, 1, "guest window");
        free(f.base);
    }
}

static void bmp(const char *path, int side, unsigned char r, unsigned char g, unsigned char b) {
    int stride = (side * 3 + 3) & ~3, size = 54 + stride * side;
    unsigned char *d = calloc(1, (size_t)size);
    CHECK(d);
    if (!d) return;
    d[0] = 'B'; d[1] = 'M'; d[2] = (unsigned char)size; d[3] = (unsigned char)(size >> 8); d[10] = 54; d[14] = 40;
    d[18] = (unsigned char)side; d[22] = (unsigned char)side; d[26] = 1; d[28] = 24;
    for (int y = 0; y < side; y++) for (int x = 0; x < side; x++) {
        unsigned char *p = d + 54 + y * stride + x * 3;
        p[0] = b; p[1] = g; p[2] = r;
    }
    FILE *f = fopen(path, "wb");
    CHECK(f && fwrite(d, 1, (size_t)size, f) == (size_t)size);
    if (f) fclose(f);
    free(d);
}

/* The hd/ copy is used above 1x; without one the 1x picture is replicated. */
static void test_wallpaper(const char *dir) {
    char one[600], hd_dir[600], hd[600];
    snprintf(one, sizeof one, "%s/01.bmp", dir);
    snprintf(hd_dir, sizeof hd_dir, "%s/hd", dir);
    snprintf(hd, sizeof hd, "%s/hd/01.bmp", dir);
    CHECK(mkdir(hd_dir, 0700) == 0);
    bmp(one, 4, 255, 0, 0);
    bmp(hd, 16, 0, 0, 255);
    for (int with_hd = 1; with_hd >= 0; with_hd--) {
        if (!with_hd) unlink(hd);
        CHECK(desktop_wallpaper_init(dir, NULL) == 0 && desktop_wallpaper_select(0) == 1);
        for (int scale = 1; scale <= 3; scale++) {
            Frame f = frame_new(8, 6, scale, SENTINEL);
            Fb fb;
            fb_init_scaled(&fb, f.px, 8, 6, scale);
            CHECK(desktop_wallpaper_draw(&fb));
            frame_check(&f, 1, "wallpaper");
            uint32_t want = scale > 1 && with_hd ? 0xFF0000FFu : 0xFFFF0000u;
            size_t wrong = 0;
            for (size_t i = 0; i < f.pixels; i++) wrong += f.px[i] != want;
            CHECK(wrong == 0);
            free(f.base);
        }
    }
    desktop_wallpaper_shutdown();
    unlink(one); rmdir(hd_dir);
}

static int copy_file(const char *from, const char *to) {
    FILE *in = fopen(from, "rb"), *out = in ? fopen(to, "wb") : NULL;
    char block[65536];
    size_t n;
    int ok = in && out;
    while (ok && (n = fread(block, 1, sizeof block, in)) > 0) ok = fwrite(block, 1, n, out) == n;
    if (in) fclose(in);
    if (out) ok = fclose(out) == 0 && ok;
    return ok;
}

int main(int argc, char **argv) {
    const char *icl8 = argc > 1 ? argv[1] : "assets/icons/ospi-icons.icl8";
    char root[] = "/tmp/os999-hidpi-XXXXXX", scratch[] = "/tmp/os999-hidpi-files-XXXXXX", plain[600];
    CHECK(mkdtemp(root) && mkdtemp(scratch));
    snprintf(plain, sizeof plain, "%s/plain.icl8", scratch);
    CHECK(copy_file(icl8, plain));
    CHECK(!volume_seed(root));
    test_scale_selection();
    test_primitives();
    Session *s = session_create(root);
    CHECK(s);
    if (!s) return 1;
    test_text();
    test_icons(icl8, plain);
    CHECK(open_folder(s, "") == 0 || s->nwin > 0);
    CHECK(desktop_assets_load(plain));
    test_scenes(s, 0);
    CHECK(desktop_assets_load(icl8));
    test_scenes(s, 1);
    test_display_effects(s);
    test_guest_frame();
    control_panels_close();
    session_destroy(s);
    test_wallpaper(scratch);
    desktop_assets_reset();
    unlink(plain);
    CHECK(rmdir(scratch) == 0);
    CHECK(!archive_remove_tree(root));
    printf("HiDPI (%s text): %d failures\n", typeface_ready() ? "outline" : "bitmap", failures);
    return !!failures;
}
