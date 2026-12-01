#include "pdf_render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>

static int make_pdf(const char *path) {
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault,
        (const UInt8 *)path, (CFIndex)strlen(path), false);
    if (!url) return -1;
    CGRect box = CGRectMake(0, 0, 64, 64);
    CGContextRef ctx = CGPDFContextCreateWithURL(url, &box, NULL);
    CFRelease(url);
    if (!ctx) return -1;
    CGPDFContextBeginPage(ctx, NULL);
    CGContextSetRGBFillColor(ctx, 1, 0, 0, 1);
    CGContextFillRect(ctx, box);
    CGPDFContextEndPage(ctx);
    CGPDFContextBeginPage(ctx, NULL);
    CGContextSetRGBFillColor(ctx, 0, 1, 0, 1);
    CGContextFillRect(ctx, box);
    CGPDFContextEndPage(ctx);
    CGPDFContextClose(ctx);
    CGContextRelease(ctx);
    return 0;
}
#endif

int main(void) {
#ifdef __APPLE__
    char path[] = "/tmp/os999-pdf-XXXXXX.pdf";
    int fd = mkstemps(path, 4);
    CHECK(fd >= 0);
    if (fd >= 0) close(fd);
    CHECK(make_pdf(path) == 0);
    uint32_t *px = NULL;
    int w = 0, h = 0;
    char err[200] = "";
    CHECK(pdf_page_count(path, err, sizeof err) == 2);
    CHECK(pdf_render_first_page(path, &px, &w, &h, err, sizeof err) == 0);
    CHECK(px != NULL && w > 0 && h > 0);
    if (px) CHECK(px[(h / 2) * w + w / 2] == 0xFFFF0000u);
    free(px); px = NULL;
    CHECK(pdf_render_page(path, 2, &px, &w, &h, err, sizeof err) == 0);
    if (px) CHECK(px[(h / 2) * w + w / 2] == 0xFF00FF00u);
    free(px); px = NULL;
    CHECK(pdf_render_page(path, 3, &px, &w, &h, err, sizeof err) != 0 && px == NULL);
    remove(path);
#else
    printf("pdf_render: skipped (macOS CoreGraphics only)\n");
#endif
    printf("pdf_render: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
