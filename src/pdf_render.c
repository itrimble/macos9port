#include "pdf_render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <math.h>

static void fail(char *err, size_t n, const char *message) {
    if (err && n) snprintf(err, n, "%s", message);
}

int pdf_render_first_page(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    if (err && n) err[0] = 0;
    if (!path || !pixels || !w || !h) return -1;
    *pixels = NULL; *w = *h = 0;
    struct stat st;
    if (lstat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0) {
        fail(err, n, "Not a readable PDF."); return -1;
    }
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault,
                                                           (const UInt8 *)path, (CFIndex)strlen(path), false);
    if (!url) { fail(err, n, "Could not open the PDF path."); return -1; }
    CGPDFDocumentRef doc = CGPDFDocumentCreateWithURL(url);
    CFRelease(url);
    if (!doc) { fail(err, n, "Not a PDF document."); return -1; }
    if (CGPDFDocumentGetNumberOfPages(doc) < 1) {
        CGPDFDocumentRelease(doc); fail(err, n, "The PDF has no pages."); return -1;
    }
    CGPDFPageRef page = CGPDFDocumentGetPage(doc, 1);
    CGRect box = page ? CGPDFPageGetBoxRect(page, kCGPDFMediaBox) : CGRectZero;
    if (!page || box.size.width < 1 || box.size.height < 1) {
        CGPDFDocumentRelease(doc); fail(err, n, "The first PDF page has no size."); return -1;
    }
    double scale = 1.5;
    if (box.size.width * scale > 1600) scale = 1600 / box.size.width;
    if (box.size.height * scale > 1600) scale = 1600 / box.size.height;
    if (scale < 0.25) scale = 0.25;
    int width = (int)ceil(box.size.width * scale), height = (int)ceil(box.size.height * scale);
    if (width < 1 || height < 1) { CGPDFDocumentRelease(doc); fail(err, n, "Bad page size."); return -1; }
    uint32_t *out = calloc((size_t)width * (size_t)height, sizeof *out);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = space ? CGBitmapContextCreate(out, (size_t)width, (size_t)height, 8,
            (size_t)width * 4, space, kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little) : NULL;
    if (space) CGColorSpaceRelease(space);
    if (!ctx) { free(out); CGPDFDocumentRelease(doc); fail(err, n, "Could not allocate the PDF page."); return -1; }
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextFillRect(ctx, CGRectMake(0, 0, width, height));
    CGAffineTransform transform = CGPDFPageGetDrawingTransform(page, kCGPDFMediaBox,
        CGRectMake(0, 0, width, height), 0, true);
    CGContextConcatCTM(ctx, transform);
    CGContextDrawPDFPage(ctx, page);
    CGContextRelease(ctx);
    CGPDFDocumentRelease(doc);
    *pixels = out; *w = width; *h = height;
    return 0;
}
#else
int pdf_render_first_page(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    (void)path; (void)pixels; (void)w; (void)h;
    if (err && n) snprintf(err, n, "PDF rendering is available on macOS only.");
    if (pixels) *pixels = NULL;
    if (w) *w = 0;
    if (h) *h = 0;
    return -1;
}
#endif
