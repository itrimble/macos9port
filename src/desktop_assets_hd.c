#include "desktop_assets.h"
#include "ospi_icon_hd.h"

#include <stdio.h>
#include <string.h>

/* The smooth 64 px (@2x) and 128 px (@4x) icon sets that sit beside the 1x
 * pixel set. They are read the first time a HiDPI buffer draws an icon. This
 * file indexes device pixels itself so that it links without draw.c. */
static OspiHdIconSet sets[2];
static int tried[2];
static char base[4096];

void desktop_assets_hd_reset(const char *icl8_path) {
    for (int i = 0; i < 2; i++) {
        ospi_hd_icon_set_free(&sets[i]);
        tried[i] = 0;
    }
    base[0] = 0;
    const char *suffix = ".icl8";
    size_t n = icl8_path ? strlen(icl8_path) : 0, m = strlen(suffix);
    if (n > m && n - m < sizeof base && !strcmp(icl8_path + n - m, suffix)) {
        memcpy(base, icl8_path, n - m);
        base[n - m] = 0;
    }
}

static const OspiHdIconSet *set_at(int index) {
    if (!tried[index]) {
        char path[4200];
        tried[index] = 1;
        int n = snprintf(path, sizeof path, "%s%s", base, index ? "@4x.rgba" : "@2x.rgba");
        if (base[0] && n > 0 && (size_t)n < sizeof path) (void)ospi_hd_icon_set_load(&sets[index], path);
    }
    return sets[index].count ? &sets[index] : NULL;
}

int desktop_asset_draw_hd(Fb *fb, int x, int y, const char *name) {
    int scale = fb_scale(fb);
    if (scale < 2 || !name) return 0;
    /* 2x takes the 64 px set as it is; 3x and 4x take the 128 px set, averaged
     * down when it is larger than the icon. The other set is the fallback. */
    int first = scale == 2 ? 0 : 1;
    const OspiHdIconSet *set = set_at(first);
    const uint8_t *rgba = set ? ospi_hd_icon_find(set, name) : NULL;
    if (!rgba) {
        set = set_at(!first);
        rgba = set ? ospi_hd_icon_find(set, name) : NULL;
    }
    if (!rgba) return 0;
    int x0, y0, x1, y1;
    if (!fb_device_rect(fb, x, y, 32, 32, &x0, &y0, &x1, &y1)) return 1;
    int size = set->size, target = 32 * scale;
    int ox = x * scale, oy = y * scale;
    size_t stride = (size_t)fb->w * (size_t)scale;
    for (int dy = y0; dy < y1; dy++) {
        int sy0 = (dy - oy) * size / target, sy1 = (dy - oy + 1) * size / target;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        uint32_t *row = fb->px + (size_t)dy * stride;
        for (int dx = x0; dx < x1; dx++) {
            int sx0 = (dx - ox) * size / target, sx1 = (dx - ox + 1) * size / target;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            unsigned a = 0, r = 0, g = 0, b = 0, count = 0;
            for (int sy = sy0; sy < sy1; sy++) {
                for (int sx = sx0; sx < sx1; sx++) {
                    const uint8_t *p = rgba + ((size_t)sy * (size_t)size + (size_t)sx) * 4;
                    a += p[3];
                    r += (unsigned)p[0] * p[3];
                    g += (unsigned)p[1] * p[3];
                    b += (unsigned)p[2] * p[3];
                    count++;
                }
            }
            if (!a) continue;
            unsigned cover = (a + count / 2) / count, inv = 255 - cover;
            uint32_t dst = row[dx];
            r = (r / a * cover + ((dst >> 16) & 255) * inv + 127) / 255;
            g = (g / a * cover + ((dst >> 8) & 255) * inv + 127) / 255;
            b = (b / a * cover + (dst & 255) * inv + 127) / 255;
            row[dx] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
    return 1;
}
