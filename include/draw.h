#ifndef OSPI_DRAW_H
#define OSPI_DRAW_H

#include <limits.h>
#include <stdint.h>

enum {
    C_BLACK = 0xFF000000u,
    C_WHITE = 0xFFFFFFFFu,
    C_MENU = 0xFFEEEEEE,
    C_DESK = 0xFF5B71A2u,
    C_DESK2 = 0xFF56709Cu,
    C_FOLDER = 0xFF9A98EEu,
    C_FOLDER_EDGE = 0xFF2A2858u,
    C_FOLDER_TAB = 0xFFC4C2FFu,
    C_GRAY = 0xFFB0B0B0u,
    C_TRACK = 0xFFD2D2D2u,
    C_DISABLED = 0xFF8A8A8Au,
    C_STRIPE_A = 0xFFBEBEBEu,
    C_STRIPE_B = 0xFFA3A3A3u
};

typedef struct Fb {
    uint32_t *px;
    int w, h;
    int clip;
    int cx, cy, cw, ch;
    int scale;   /* device pixels per logical point; 0 and 1 both mean 1 */
} Fb;

/* w, h, the clip and every fb_* coordinate are logical points. The buffer holds
 * (w * scale) x (h * scale) device pixels, so only code that indexes px itself
 * has to know the scale; it should use the fb_device_* helpers below. */
enum { FB_MAX_SCALE = 4, FB_MAX_DEVICE = 4096, FB_BLIT_ALPHA = 1, FB_BLIT_SMOOTH = 2 };

/* The three helpers below are inline so that code linked without draw.c can use them. */
static inline int fb_scale(const Fb *fb) { return fb && fb->scale > 1 ? fb->scale : 1; }

/* Device rectangle of a logical one after the buffer edge and the clip; 0 when
 * empty. It clips in logical points first, so the multiply cannot overflow. */
static inline int fb_device_rect(const Fb *fb, int x, int y, int w, int h, int *x0, int *y0, int *x1, int *y1) {
    if (!fb || !fb->px || w <= 0 || h <= 0) return 0;
    int s = fb_scale(fb);
    if (s > FB_MAX_SCALE || fb->w > INT_MAX / s || fb->h > INT_MAX / s) return 0;
    int64_t ax = x, ay = y, bx = (int64_t)x + w, by = (int64_t)y + h;
    if (ax < 0) ax = 0;
    if (ay < 0) ay = 0;
    if (bx > fb->w) bx = fb->w;
    if (by > fb->h) by = fb->h;
    if (fb->clip) {
        if (ax < fb->cx) ax = fb->cx;
        if (ay < fb->cy) ay = fb->cy;
        if (bx > (int64_t)fb->cx + fb->cw) bx = (int64_t)fb->cx + fb->cw;
        if (by > (int64_t)fb->cy + fb->ch) by = (int64_t)fb->cy + fb->ch;
    }
    if (ax >= bx || ay >= by) return 0;
    *x0 = ax * s;
    *y0 = ay * s;
    *x1 = bx * s;
    *y1 = by * s;
    return 1;
}

/* One device pixel, or NULL when it is outside the buffer or the clip. */
static inline uint32_t *fb_device_px(Fb *fb, int dx, int dy) {
    if (!fb || !fb->px || dx < 0 || dy < 0) return 0;
    int s = fb_scale(fb), x = dx / s, y = dy / s;
    if (s > FB_MAX_SCALE || fb->w > INT_MAX / s || fb->h > INT_MAX / s || x >= fb->w || y >= fb->h) return 0;
    if (fb->clip && (x < fb->cx || y < fb->cy || (int64_t)x >= (int64_t)fb->cx + fb->cw ||
                     (int64_t)y >= (int64_t)fb->cy + fb->ch)) return 0;
    return fb->px + (unsigned long)dy * ((unsigned long)fb->w * (unsigned long)s) + (unsigned long)dx;
}

int font_next(const char *s, int *advance, const uint8_t **rows);

void fb_init(Fb *fb, uint32_t *px, int w, int h);                       /* scale 1 */
void fb_init_scaled(Fb *fb, uint32_t *px, int w, int h, int scale);
void fb_init_screen(Fb *fb, uint32_t *px, int w, int h);                /* the screen render scale */
/* The render scale of screen-sized buffers: 1 unless the host (or a test) raises it. */
void fb_set_screen_scale(int scale);
int fb_screen_scale(void);
/* Scale an ARGB image into a logical rectangle at device resolution. Nearest by
 * default (identical to the old 1x loops at scale 1); FB_BLIT_SMOOTH averages when
 * shrinking and interpolates when enlarging; FB_BLIT_ALPHA blends by source alpha. */
void fb_blit(Fb *fb, int x, int y, int w, int h, const uint32_t *src, int sw, int sh, int flags);
/* Copy a logical rectangle between two screen buffers of logical width lw. */
void fb_screen_copy(uint32_t *dst, const uint32_t *src, int lw, int lh, int x, int y, int w, int h);
void fb_clip(Fb *fb, int x, int y, int w, int h);
void fb_unclip(Fb *fb);
void fb_fill(Fb *fb, int x, int y, int w, int h, uint32_t c);
void fb_frame(Fb *fb, int x, int y, int w, int h, uint32_t c);
void fb_invert(Fb *fb, int x, int y, int w, int h);
void fb_hline(Fb *fb, int x, int y, int w, uint32_t c);
void fb_text(Fb *fb, int x, int y, uint32_t c, const char *s);
void fb_text_n(Fb *fb, int x, int y, uint32_t c, const char *s, int nbytes);
int fb_text_width(const char *s);
int fb_text_width_n(const char *s, int nbytes);
void fb_desktop(Fb *fb);

int typeface_init(const char *root);
int typeface_reload(const char *root);
void typeface_set_path_filter(int (*filter)(const char *path, void *context), void *context);
int typeface_ready(void);
int typeface_startup_ready(void);
const char *typeface_label(void);
int typeface_line_height(int body);
int typeface_next(int body, const char *s, int *byte_adv, int *px);
int typeface_width(int body, const char *s, int nbytes);
void typeface_draw(void *fb, int body, int x, int y, uint32_t color, const char *s, int nbytes);
int typeface_probe(const char *path);

#endif
