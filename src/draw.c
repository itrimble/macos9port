#include "draw.h"

#include <string.h>

static int screen_scale = 1;

void fb_set_screen_scale(int scale) {
    screen_scale = scale < 1 ? 1 : scale > FB_MAX_SCALE ? FB_MAX_SCALE : scale;
}

int fb_screen_scale(void) { return screen_scale; }

void fb_init_scaled(Fb *fb, uint32_t *px, int w, int h, int scale) {
    memset(fb, 0, sizeof *fb);
    fb->px = px;
    fb->w = w;
    fb->h = h;
    fb->scale = scale < 1 ? 1 : scale > FB_MAX_SCALE ? FB_MAX_SCALE : scale;
}

void fb_init(Fb *fb, uint32_t *px, int w, int h) { fb_init_scaled(fb, px, w, h, 1); }

void fb_init_screen(Fb *fb, uint32_t *px, int w, int h) { fb_init_scaled(fb, px, w, h, screen_scale); }

void fb_clip(Fb *fb, int x, int y, int w, int h) {
    if (w < 0) {
        w = 0;
    }
    if (h < 0) {
        h = 0;
    }
    fb->clip = 1;
    fb->cx = x;
    fb->cy = y;
    fb->cw = w;
    fb->ch = h;
}

void fb_unclip(Fb *fb) { fb->clip = 0; }

void fb_fill(Fb *fb, int x, int y, int w, int h, uint32_t c) {
    int x0, y0, x1, y1;
    if (!fb_device_rect(fb, x, y, w, h, &x0, &y0, &x1, &y1)) {
        return;
    }
    size_t stride = (size_t)fb->w * (size_t)fb_scale(fb);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = fb->px + (size_t)yy * stride;
        for (int xx = x0; xx < x1; xx++) {
            row[xx] = c;
        }
    }
}

void fb_hline(Fb *fb, int x, int y, int w, uint32_t c) { fb_fill(fb, x, y, w, 1, c); }

void fb_frame(Fb *fb, int x, int y, int w, int h, uint32_t c) {
    if (w <= 0 || h <= 0) {
        return;
    }
    fb_hline(fb, x, y, w, c);
    fb_hline(fb, x, y + h - 1, w, c);
    fb_fill(fb, x, y, 1, h, c);
    fb_fill(fb, x + w - 1, y, 1, h, c);
}

void fb_invert(Fb *fb, int x, int y, int w, int h) {
    int x0, y0, x1, y1;
    if (!fb_device_rect(fb, x, y, w, h, &x0, &y0, &x1, &y1)) {
        return;
    }
    size_t stride = (size_t)fb->w * (size_t)fb_scale(fb);
    for (int yy = y0; yy < y1; yy++) {
        uint32_t *row = fb->px + (size_t)yy * stride;
        for (int xx = x0; xx < x1; xx++) {
            row[xx] = (row[xx] ^ 0x00FFFFFFu) | 0xFF000000u;
        }
    }
}

int fb_text_width_n(const char *s, int nbytes) { return typeface_width(0, s, nbytes); }

int fb_text_width(const char *s) { return fb_text_width_n(s, -1); }

void fb_text_n(Fb *fb, int x, int y, uint32_t c, const char *s, int nbytes) {
    typeface_draw(fb, 0, x, y, c, s, nbytes);
}

void fb_text(Fb *fb, int x, int y, uint32_t c, const char *s) { fb_text_n(fb, x, y, c, s, -1); }

/* The classic dither is a pattern of logical points, so it keeps its grain at 2x. */
void fb_desktop(Fb *fb) {
    static const uint8_t pat[8] = {0x88, 0x00, 0x22, 0x00, 0x88, 0x00, 0x22, 0x00};
    int s = fb_scale(fb);
    int dw = fb->w * s, dh = fb->h * s;
    for (int y = 0; y < dh; y++) {
        uint32_t *row = fb->px + (size_t)y * (size_t)dw;
        uint8_t bits = pat[(y / s) & 7];
        for (int x = 0; x < dw; x++) {
            int on = (bits >> (7 - ((x / s) & 7))) & 1;
            row[x] = on ? C_DESK2 : C_DESK;
        }
    }
}

static uint32_t over(uint32_t dst, uint32_t src) {
    unsigned a = src >> 24;
    if (a == 255) {
        return src;
    }
    unsigned inv = 255 - a;
    unsigned r = (((src >> 16) & 255) * a + ((dst >> 16) & 255) * inv + 127) / 255;
    unsigned g = (((src >> 8) & 255) * a + ((dst >> 8) & 255) * inv + 127) / 255;
    unsigned b = ((src & 255) * a + (dst & 255) * inv + 127) / 255;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

/* Alpha-weighted mean of the source block [x0,x1) x [y0,y1). */
static uint32_t box(const uint32_t *src, int sw, int x0, int y0, int x1, int y1) {
    uint64_t a = 0, r = 0, g = 0, b = 0;
    for (int y = y0; y < y1; y++) {
        const uint32_t *row = src + (size_t)y * (size_t)sw;
        for (int x = x0; x < x1; x++) {
            uint32_t p = row[x];
            unsigned pa = p >> 24;
            a += pa;
            r += ((p >> 16) & 255) * pa;
            g += ((p >> 8) & 255) * pa;
            b += (p & 255) * pa;
        }
    }
    uint64_t n = (uint64_t)(x1 - x0) * (uint64_t)(y1 - y0);
    if (!a || !n) {
        return 0;
    }
    return (uint32_t)((a + n / 2) / n) << 24 | (uint32_t)(r / a) << 16 | (uint32_t)(g / a) << 8 | (uint32_t)(b / a);
}

/* Bilinear sample at 16.16 source coordinates of the destination pixel centre. */
static uint32_t lerp(const uint32_t *src, int sw, int sh, int64_t fx, int64_t fy) {
    fx -= 32768;
    fy -= 32768;
    if (fx < 0) fx = 0;
    if (fy < 0) fy = 0;
    int x0 = (int)(fx >> 16), y0 = (int)(fy >> 16);
    if (x0 > sw - 1) x0 = sw - 1;
    if (y0 > sh - 1) y0 = sh - 1;
    int x1 = x0 + 1 < sw ? x0 + 1 : x0, y1 = y0 + 1 < sh ? y0 + 1 : y0;
    unsigned wx = (unsigned)(fx & 0xFFFF) >> 8, wy = (unsigned)(fy & 0xFFFF) >> 8;
    uint32_t p[4] = {src[(size_t)y0 * sw + x0], src[(size_t)y0 * sw + x1],
                     src[(size_t)y1 * sw + x0], src[(size_t)y1 * sw + x1]};
    unsigned w[4] = {(256 - wx) * (256 - wy), wx * (256 - wy), (256 - wx) * wy, wx * wy};
    uint64_t a = 0, r = 0, g = 0, b = 0;
    for (int i = 0; i < 4; i++) {
        uint64_t pa = (uint64_t)(p[i] >> 24) * w[i];
        a += pa;
        r += ((p[i] >> 16) & 255) * pa;
        g += ((p[i] >> 8) & 255) * pa;
        b += (p[i] & 255) * pa;
    }
    if (!a) {
        return 0;
    }
    return (uint32_t)((a + 32768) >> 16) << 24 | (uint32_t)(r / a) << 16 | (uint32_t)(g / a) << 8 | (uint32_t)(b / a);
}

void fb_blit(Fb *fb, int x, int y, int w, int h, const uint32_t *src, int sw, int sh, int flags) {
    int x0, y0, x1, y1;
    if (!src || sw < 1 || sh < 1 || !fb_device_rect(fb, x, y, w, h, &x0, &y0, &x1, &y1)) {
        return;
    }
    int s = fb_scale(fb);
    int64_t ox = (int64_t)x * s, oy = (int64_t)y * s, dw = (int64_t)w * s, dh = (int64_t)h * s;
    size_t stride = (size_t)fb->w * (size_t)s;
    int smooth = (flags & FB_BLIT_SMOOTH) && (sw != dw || sh != dh);
    int shrink = smooth && sw >= dw && sh >= dh;
    for (int dy = y0; dy < y1; dy++) {
        uint32_t *row = fb->px + (size_t)dy * stride;
        int64_t ry = dy - oy;
        int sy = (int)(ry * sh / dh);
        for (int dx = x0; dx < x1; dx++) {
            int64_t rx = dx - ox;
            int sx = (int)(rx * sw / dw);
            uint32_t p;
            if (shrink) {
                int ex = (int)((rx + 1) * sw / dw), ey = (int)((ry + 1) * sh / dh);
                p = box(src, sw, sx, sy, ex > sx ? ex : sx + 1, ey > sy ? ey : sy + 1);
            } else if (smooth) {
                p = lerp(src, sw, sh, (rx * 2 + 1) * sw * 32768 / dw, (ry * 2 + 1) * sh * 32768 / dh);
            } else {
                p = src[(size_t)sy * (size_t)sw + (size_t)sx];
            }
            if (!(flags & FB_BLIT_ALPHA)) {
                row[dx] = p;
            } else if (p >> 24) {
                row[dx] = over(row[dx], p);
            }
        }
    }
}

void fb_screen_copy(uint32_t *dst, const uint32_t *src, int lw, int lh, int x, int y, int w, int h) {
    if (!dst || !src) {
        return;
    }
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > lw) w = lw - x;
    if (y + h > lh) h = lh - y;
    if (w <= 0 || h <= 0) {
        return;
    }
    size_t s = (size_t)screen_scale, stride = (size_t)lw * s;
    for (size_t row = (size_t)y * s; row < (size_t)(y + h) * s; row++) {
        memcpy(dst + row * stride + (size_t)x * s, src + row * stride + (size_t)x * s, (size_t)w * s * sizeof *dst);
    }
}
