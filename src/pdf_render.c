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
static CGPDFDocumentRef open_doc(const char *path, char *err, size_t n) {
    if (!path) { fail(err, n, "No PDF path."); return NULL; }
    struct stat st;
    if (lstat(path, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0) {
        fail(err, n, "Not a readable PDF."); return NULL;
    }
    CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault,
        (const UInt8 *)path, (CFIndex)strlen(path), false);
    if (!url) { fail(err, n, "Could not open the PDF path."); return NULL; }
    CGPDFDocumentRef doc = CGPDFDocumentCreateWithURL(url);
    CFRelease(url);
    if (!doc) { fail(err, n, "Not a PDF document."); return NULL; }
    return doc;
}
int pdf_page_count(const char *path, char *err, size_t n) {
    if (err && n) err[0] = 0;
    CGPDFDocumentRef doc = open_doc(path, err, n);
    if (!doc) return -1;
    int pages = (int)CGPDFDocumentGetNumberOfPages(doc);
    CGPDFDocumentRelease(doc);
    if (pages < 1) { fail(err, n, "The PDF has no pages."); return -1; }
    return pages;
}
int pdf_render_page(const char *path, int page, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    if (err && n) err[0] = 0;
    if (!pixels || !w || !h || page < 1) { fail(err, n, "Bad PDF page request."); return -1; }
    *pixels = NULL; *w = *h = 0;
    CGPDFDocumentRef doc = open_doc(path, err, n);
    if (!doc) return -1;
    if (page > (int)CGPDFDocumentGetNumberOfPages(doc)) {
        CGPDFDocumentRelease(doc); fail(err, n, "The PDF page does not exist."); return -1;
    }
    CGPDFPageRef pg = CGPDFDocumentGetPage(doc, (size_t)page);
    CGRect box = pg ? CGPDFPageGetBoxRect(pg, kCGPDFMediaBox) : CGRectZero;
    if (!pg || box.size.width < 1 || box.size.height < 1) {
        CGPDFDocumentRelease(doc); fail(err, n, "The PDF page has no size."); return -1;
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
    CGAffineTransform transform = CGPDFPageGetDrawingTransform(pg, kCGPDFMediaBox,
        CGRectMake(0, 0, width, height), 0, true);
    CGContextConcatCTM(ctx, transform);
    CGContextDrawPDFPage(ctx, pg);
    CGContextRelease(ctx);
    CGPDFDocumentRelease(doc);
    *pixels = out; *w = width; *h = height;
    return 0;
}
int pdf_render_first_page(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    return pdf_render_page(path, 1, pixels, w, h, err, n);
}
#else
int pdf_page_count(const char *path, char *err, size_t n) {
    (void)path; if (err && n) snprintf(err, n, "PDF rendering is available on macOS only."); return -1;
}
int pdf_render_page(const char *path, int page, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    (void)path; (void)page; (void)pixels; (void)w; (void)h;
    if (err && n) snprintf(err, n, "PDF rendering is available on macOS only."); return -1;
}
int pdf_render_first_page(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    return pdf_render_page(path, 1, pixels, w, h, err, n);
}
#endif
