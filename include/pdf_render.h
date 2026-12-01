#ifndef OS999_PDF_RENDER_H
#define OS999_PDF_RENDER_H
#include <stddef.h>
#include <stdint.h>
/* Render the first PDF page to ARGB pixels. macOS CoreGraphics; elsewhere returns -1. */
int pdf_render_first_page(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n);
#endif
