#include "term.h"
#include "term_font.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#ifdef OSPI_FREETYPE
#include <ft2build.h>
#include FT_FREETYPE_H

typedef struct {
    uint32_t cp;
    int valid, bold;
    unsigned char alpha[TERM_CELL_H][TERM_CELL_W];
} Glyph;
static FT_Library library;
static FT_Face faces[2];
static Glyph cache[512];
static int initialized;

static int load_face(const char *dir, int bold) {
    char path[PATH_MAX];
    int n = snprintf(path, sizeof path, "%s/MesloLGSNerdFontMono-%s.ttf", dir,
                     bold ? "Bold" : "Regular");
    if (n < 0 || n >= (int)sizeof path || FT_New_Face(library, path, 0, &faces[bold])) return 0;
    if (FT_Set_Pixel_Sizes(faces[bold], 0, 15)) {
        FT_Done_Face(faces[bold]); faces[bold] = NULL; return 0;
    }
    return 1;
}

static void init_font(void) {
    if (initialized) return;
    initialized = 1;
    if (FT_Init_FreeType(&library)) return;
    char exe[PATH_MAX], dir[PATH_MAX];
    int have_exe = 0;
#ifdef __APPLE__
    uint32_t size = sizeof exe;
    have_exe = _NSGetExecutablePath(exe, &size) == 0;
#else
    ssize_t size = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (size >= 0) { exe[size] = 0; have_exe = 1; }
#endif
    if (have_exe) {
        char *end = strrchr(exe, '/');
        if (end) {
            *end = 0;
            const char *paths[] = {"/../Resources/Fonts/Terminal", "/../fonts/terminal"};
            for (size_t i = 0; i < sizeof paths / sizeof paths[0] && !faces[0]; i++) {
                int n = snprintf(dir, sizeof dir, "%s%s", exe, paths[i]);
                if (n > 0 && n < (int)sizeof dir && load_face(dir, 0)) load_face(dir, 1);
            }
        }
    }
    if (!faces[0] && load_face("fonts/terminal", 0)) load_face("fonts/terminal", 1);
}

int term_font_has_glyph(uint32_t cp) {
    init_font();
    return faces[0] && FT_Get_Char_Index(faces[0], cp) != 0;
}

/* Rasterise one character into a cell of (TERM_CELL_W * scale) x (TERM_CELL_H * scale). */
static int raster_cell(uint32_t cp, int bold, int scale, unsigned char *alpha) {
    FT_Face face = faces[bold] ? faces[bold] : faces[0];
    int cw = TERM_CELL_W * scale, ch = TERM_CELL_H * scale;
    if (scale > 1 && FT_Set_Pixel_Sizes(face, 0, (FT_UInt)(15 * scale))) {
        FT_Set_Pixel_Sizes(face, 0, 15);
        return 0;
    }
    int failed = FT_Load_Char(face, cp, FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL);
    if (scale > 1) FT_Set_Pixel_Sizes(face, 0, 15);
    if (failed) return 0;
    FT_GlyphSlot slot = face->glyph;
    FT_Bitmap *bmp = &slot->bitmap;
    int advance = (int)(slot->advance.x >> 6);
    int left = (cw - advance) / 2 + slot->bitmap_left;
    int top = 15 * scale - slot->bitmap_top;
    for (unsigned y = 0; y < bmp->rows; y++) {
        int dy = top + (int)y;
        if (dy < 0 || dy >= ch) continue;
        const unsigned char *row = bmp->buffer + (bmp->pitch >= 0 ? y : bmp->rows - 1 - y) * abs(bmp->pitch);
        for (unsigned x = 0; x < bmp->width; x++) {
            int dx = left + (int)x;
            if (dx < 0 || dx >= cw) continue;
            alpha[dy * cw + dx] = bmp->pixel_mode == FT_PIXEL_MODE_MONO ?
                ((row[x / 8] & (0x80 >> (x % 8))) ? 255 : 0) : row[x];
        }
    }
    return 1;
}

static Glyph *get_glyph(uint32_t cp, int bold) {
    init_font();
    if (!faces[0]) return NULL;
    bold = !!bold;
    Glyph *g = &cache[(cp * 33u + (unsigned)bold) % 512];
    if (g->valid && g->cp == cp && g->bold == bold) return g;
    memset(g, 0, sizeof *g); g->cp = cp; g->bold = bold;
    if (!raster_cell(cp, bold, 1, &g->alpha[0][0])) return NULL;
    g->valid = 1;
    return g;
}

/* The same cells at the render scale of a HiDPI buffer; one scale is cached at a time. */
typedef struct { uint32_t cp; int valid, bold; unsigned char *alpha; } HiGlyph;
static HiGlyph hi_cache[512];
static int hi_scale;

static const unsigned char *get_hi_glyph(uint32_t cp, int bold, int scale) {
    bold = !!bold;
    if (hi_scale != scale) {
        for (int i = 0; i < 512; i++) { free(hi_cache[i].alpha); hi_cache[i] = (HiGlyph){0}; }
        hi_scale = scale;
    }
    HiGlyph *g = &hi_cache[(cp * 33u + (unsigned)bold) % 512];
    if (g->valid && g->cp == cp && g->bold == bold) return g->alpha;
    size_t bytes = (size_t)TERM_CELL_W * TERM_CELL_H * (size_t)scale * (size_t)scale;
    if (!g->alpha) g->alpha = malloc(bytes);
    g->valid = 0;
    if (!g->alpha) return NULL;
    memset(g->alpha, 0, bytes);
    if (!raster_cell(cp, bold, scale, g->alpha)) return NULL;
    g->cp = cp; g->bold = bold; g->valid = 1;
    return g->alpha;
}
#else
int term_font_has_glyph(uint32_t cp) { (void)cp; return 0; }
#endif

void term_font_draw(Fb *fb, int x, int y, uint32_t cp, uint32_t color, int bold) {
    if (!fb || !fb->px) return;
#ifdef OSPI_FREETYPE
    Glyph *g = get_glyph(cp, bold);
    if (g) {
        /* Device pixels: the cell rasterised at the render scale, or the 1x cell replicated. */
        int s = fb_scale(fb), cw = TERM_CELL_W * s, ch = TERM_CELL_H * s;
        const unsigned char *hi = s > 1 ? get_hi_glyph(cp, bold, s) : NULL;
        for (int gy = 0; gy < ch; gy++) for (int gx = 0; gx < cw; gx++) {
            unsigned a = hi ? hi[gy * cw + gx] : g->alpha[gy / s][gx / s];
            uint32_t *at = a ? fb_device_px(fb, x * s + gx, y * s + gy) : NULL;
            if (!at) continue;
            uint32_t bg = *at, result = 0xff000000u;
            for (int shift = 0; shift <= 16; shift += 8) {
                unsigned v = (((color >> shift) & 255) * a + ((bg >> shift) & 255) * (255 - a) + 127) / 255;
                result |= v << shift;
            }
            *at = result;
        }
        return;
    }
#else
    (void)bold;
#endif
    /* Builds without FreeType remain usable, but do not claim Nerd Font support. */
    char text[2] = {(char)(cp < 128 ? cp : '?'), 0};
    const uint8_t *rows = NULL; int advance = 0;
    if (!font_next(text, &advance, &rows) || !rows) return;
    for (int gy = 0; gy < 8; gy++) for (int gx = 0; gx < 8; gx++)
        if ((rows[gy] >> gx) & 1) fb_fill(fb, x + gx, y + gy + 4, 1, 1, color);
}
