#include "desktop_wallpaper.h"
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#include "desktop_wallpaper_catalog.h"

enum { MAX_FILE_BYTES = 32 * 1024 * 1024, MAX_DIMENSION = 4096 };
static char resource_dir[4096], preference[4096];
/* image is the 1x picture. hd is the optional high-resolution copy of the same
 * picture (hd/NN.bmp), read the first time a HiDPI buffer asks for it. scaled is
 * the cover fit for the last buffer, in device pixels. */
static uint32_t *image, *scaled, *hd;
static int image_w, image_h, scaled_w, scaled_h, hd_w, hd_h, hd_tried, scaled_hd, selected = -1;

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static unsigned le16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }

static void clear_picture(void) {
    free(image); free(scaled); free(hd);
    image = scaled = hd = NULL;
    image_w = image_h = scaled_w = scaled_h = hd_w = hd_h = hd_tried = scaled_hd = 0;
}

static int decode_bmp(const char *path, uint32_t **out, int *out_w, int *out_h) {
    /* The resource pack uses regular uncompressed BMPs. Reject symlinks/devices. */
    int fd = open(path, O_RDONLY | O_NOFOLLOW);
    if (fd < 0) return 0;
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 54 || st.st_size > MAX_FILE_BYTES) {
        close(fd); return 0;
    }
    size_t n = (size_t)st.st_size;
    uint8_t *b = malloc(n);
    FILE *f = fdopen(fd, "rb");
    if (!f) { free(b); close(fd); return 0; }
    int ok = b && fread(b, 1, n, f) == n;
    fclose(f);
    if (!ok) { free(b); return 0; }
    uint32_t offset = le32(b + 10), dib = le32(b + 14), bw = le32(b + 18), bh = le32(b + 22);
    unsigned bits = le16(b + 28);
    int top_down = !!(bh & UINT32_C(0x80000000));
    uint32_t height = top_down ? ~bh + 1u : bh;
    if (b[0] != 'B' || b[1] != 'M' || le32(b + 2) != n ||
        dib < 40 || dib > 124 || 14u + dib > n || offset < 14u + dib || offset > n ||
        !bw || bw > MAX_DIMENSION || !height || height > MAX_DIMENSION ||
        le16(b + 26) != 1 || (bits != 24 && bits != 32) || le32(b + 30) != 0) {
        free(b); return 0;
    }
    size_t stride = (((size_t)bw * bits + 31) / 32) * 4;
    if ((size_t)height > (n - offset) / stride) { free(b); return 0; }
    uint32_t *pixels = malloc((size_t)bw * height * sizeof *pixels);
    if (!pixels) { free(b); return 0; }
    for (uint32_t y = 0; y < height; y++) {
        const uint8_t *row = b + offset + (top_down ? y : height - 1 - y) * stride;
        for (uint32_t x = 0; x < bw; x++) {
            const uint8_t *p = row + x * (bits / 8);
            pixels[(size_t)y * bw + x] = 0xff000000u | (uint32_t)p[2] << 16 |
                                        (uint32_t)p[1] << 8 | p[0];
        }
    }
    free(b);
    *out = pixels; *out_w = (int)bw; *out_h = (int)height;
    return 1;
}

int desktop_wallpaper_count(void) { return (int)(sizeof catalog / sizeof *catalog); }
const char *desktop_wallpaper_name(int index) {
    if (index == -1) return "Plain Desktop";
    return index >= 0 && index < desktop_wallpaper_count() ? catalog[index].title : "";
}
int desktop_wallpaper_current(void) { return selected; }

static int load_selection(int index) {
    clear_picture();
    selected = index;
    if (index < 0 || !resource_dir[0]) return 0;
    char path[4096];
    int n = snprintf(path, sizeof path, "%s/%s", resource_dir, catalog[index].file);
    return n > 0 && (size_t)n < sizeof path ? decode_bmp(path, &image, &image_w, &image_h) : 0;
}

/* Once per selection, and only for a buffer above 1x. Pattern wallpapers ship
 * no hd copy: their 1x pixels are replicated, which keeps them crisp. */
static void load_hd(void) {
    char path[4096];
    hd_tried = 1;
    if (selected < 0 || !resource_dir[0]) return;
    int n = snprintf(path, sizeof path, "%s/hd/%s", resource_dir, catalog[selected].file);
    if (n > 0 && (size_t)n < sizeof path) (void)decode_bmp(path, &hd, &hd_w, &hd_h);
}

/* One destination pixel from the source span [x0,x1) x [y0,y1) in 16.16: the
 * mean of the covered pixels when shrinking, bilinear when enlarging. */
static uint32_t sample(const uint32_t *src, int sw, int sh, int64_t x0, int64_t y0, int64_t x1, int64_t y1) {
    uint64_t r = 0, g = 0, b = 0, total = 0;
    if (x1 - x0 <= 65536 && y1 - y0 <= 65536) {
        int64_t fx = (x0 + x1) / 2 - 32768, fy = (y0 + y1) / 2 - 32768;
        if (fx < 0) fx = 0;
        if (fy < 0) fy = 0;
        int ax = (int)(fx >> 16), ay = (int)(fy >> 16);
        if (ax > sw - 1) ax = sw - 1;
        if (ay > sh - 1) ay = sh - 1;
        int bx = ax + 1 < sw ? ax + 1 : ax, by = ay + 1 < sh ? ay + 1 : ay;
        unsigned wx = (unsigned)(fx & 0xFFFF) >> 8, wy = (unsigned)(fy & 0xFFFF) >> 8;
        const uint32_t p[4] = {src[(size_t)ay * sw + ax], src[(size_t)ay * sw + bx],
                               src[(size_t)by * sw + ax], src[(size_t)by * sw + bx]};
        const unsigned w[4] = {(256 - wx) * (256 - wy), wx * (256 - wy), (256 - wx) * wy, wx * wy};
        for (int i = 0; i < 4; i++) {
            r += ((p[i] >> 16) & 255) * w[i]; g += ((p[i] >> 8) & 255) * w[i]; b += (p[i] & 255) * w[i];
        }
        total = 65536;
    } else {
        int ax = (int)(x0 >> 16), ay = (int)(y0 >> 16), bx = (int)((x1 + 65535) >> 16), by = (int)((y1 + 65535) >> 16);
        if (bx > sw) bx = sw;
        if (by > sh) by = sh;
        if (bx <= ax) bx = ax + 1;
        if (by <= ay) by = ay + 1;
        for (int y = ay; y < by; y++) for (int x = ax; x < bx; x++) {
            uint32_t p = src[(size_t)y * sw + x];
            r += (p >> 16) & 255; g += (p >> 8) & 255; b += p & 255; total++;
        }
    }
    return 0xff000000u | (uint32_t)((r + total / 2) / total) << 16 |
           (uint32_t)((g + total / 2) / total) << 8 | (uint32_t)((b + total / 2) / total);
}

void desktop_wallpaper_shutdown(void) {
    clear_picture(); resource_dir[0] = preference[0] = 0; selected = -1;
}

static void default_directory(void) {
    char executable[4096];
#ifdef __APPLE__
    uint32_t size = sizeof executable;
    int found = _NSGetExecutablePath(executable, &size) == 0;
#else
    ssize_t size = readlink("/proc/self/exe", executable, sizeof executable - 1);
    int found = size > 0 && (size_t)size < sizeof executable - 1;
    if (found) executable[size] = 0;
#endif
    if (found) {
        char *slash = strrchr(executable, '/');
        if (slash) {
            *slash = 0;
            const char *suffix[] = {"/../Resources/wallpapers", "/wallpapers"};
            for (unsigned i = 0; i < sizeof suffix / sizeof *suffix; i++) {
                int n = snprintf(resource_dir, sizeof resource_dir, "%s%s", executable, suffix[i]);
                struct stat st;
                if (n > 0 && (size_t)n < sizeof resource_dir &&
                    !stat(resource_dir, &st) && S_ISDIR(st.st_mode)) return;
            }
        }
    }
    snprintf(resource_dir, sizeof resource_dir, "build/wallpapers");
}

int desktop_wallpaper_init(const char *directory, const char *preference_file) {
    desktop_wallpaper_shutdown();
    if ((directory && strlen(directory) >= sizeof resource_dir) ||
        (preference_file && strlen(preference_file) >= sizeof preference)) return -1;
    if (directory) strcpy(resource_dir, directory);
    else default_directory();
    if (preference_file) strcpy(preference, preference_file);
    int index = -1;
    if (preference[0]) {
        FILE *f = fopen(preference, "r");
        if (f) {
            char id[16] = {0};
            if (fgets(id, sizeof id, f)) {
                id[strcspn(id, "\r\n")] = 0;
                for (int i = 0; i < desktop_wallpaper_count(); i++)
                    if (!strcmp(id, catalog[i].id)) index = i;
            }
            fclose(f);
        }
    }
    return load_selection(index);
}

int desktop_wallpaper_select(int index) {
    if (index < -1 || index >= desktop_wallpaper_count()) return -1;
    if (preference[0]) {
        char temp[4096];
        int n = snprintf(temp, sizeof temp, "%s.XXXXXX", preference);
        if (n <= 0 || (size_t)n >= sizeof temp) return -1;
        int fd = mkstemp(temp);
        if (fd < 0) return -1;
        const char *id = index < 0 ? "plain" : catalog[index].id;
        size_t len = strlen(id);
        int ok = write(fd, id, len) == (ssize_t)len && write(fd, "\n", 1) == 1 && fsync(fd) == 0;
        if (close(fd)) ok = 0;
        if (ok && rename(temp, preference)) ok = 0;
        if (!ok) { unlink(temp); return -1; }
    }
    return load_selection(index);
}

int desktop_wallpaper_draw(Fb *fb) {
    if (!image || !fb || !fb->px || fb->w < 1 || fb->h < 1) return 0;
    int ds = fb_scale(fb);
    if (fb->w > MAX_DIMENSION / ds || fb->h > MAX_DIMENSION / ds) return 0;
    int dw = fb->w * ds, dh = fb->h * ds;   /* the buffer in device pixels */
    if (ds > 1 && !hd_tried) load_hd();
    int use_hd = ds > 1 && hd;
    if (!scaled || scaled_w != dw || scaled_h != dh || scaled_hd != use_hd) {
        uint32_t *next = malloc((size_t)dw * dh * sizeof *next);
        if (!next) return 0;
        const uint32_t *src = use_hd ? hd : image;
        int src_w = use_hd ? hd_w : image_w, src_h = use_hd ? hd_h : image_h;
        int crop_w = src_w, crop_h = src_h;
        if ((int64_t)src_w * fb->h > (int64_t)src_h * fb->w)
            crop_w = (int)((int64_t)src_h * fb->w / fb->h);
        else crop_h = (int)((int64_t)src_w * fb->h / fb->w);
        if (crop_w < 1) crop_w = 1;
        if (crop_h < 1) crop_h = 1;
        int left = (src_w - crop_w) / 2, top = (src_h - crop_h) / 2;
        for (int y = 0; y < dh; y++) {
            /* The 1x picture is fitted in logical points and replicated, exactly
             * the old frame at scale 1. The hd picture is resampled per device pixel. */
            int sy = top + (int)((int64_t)(y / ds) * crop_h / fb->h);
            int64_t y0 = ((int64_t)top << 16) + (int64_t)y * crop_h * 65536 / dh;
            int64_t y1 = ((int64_t)top << 16) + (int64_t)(y + 1) * crop_h * 65536 / dh;
            for (int x = 0; x < dw; x++) {
                if (!use_hd) {
                    int sx = left + (int)((int64_t)(x / ds) * crop_w / fb->w);
                    next[(size_t)y * dw + x] = src[(size_t)sy * src_w + sx];
                    continue;
                }
                int64_t x0 = ((int64_t)left << 16) + (int64_t)x * crop_w * 65536 / dw;
                int64_t x1 = ((int64_t)left << 16) + (int64_t)(x + 1) * crop_w * 65536 / dw;
                next[(size_t)y * dw + x] = sample(src, src_w, src_h, x0, y0, x1, y1);
            }
        }
        free(scaled); scaled = next; scaled_w = dw; scaled_h = dh; scaled_hd = use_hd;
    }
    int x0, y0, x1, y1;
    if (!fb_device_rect(fb, 0, 0, fb->w, fb->h, &x0, &y0, &x1, &y1)) return 1;
    for (int y = y0; y < y1; y++)
        memcpy(fb->px + (size_t)y * dw + x0, scaled + (size_t)y * dw + x0, (size_t)(x1 - x0) * sizeof *scaled);
    return 1;
}
