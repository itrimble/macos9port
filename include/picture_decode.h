#ifndef OS999_PICTURE_DECODE_H
#define OS999_PICTURE_DECODE_H
#include <stddef.h>
#include <stdint.h>
/* Decode the first frame of a still image to RGBA. Caller frees *pixels. */
int picture_decode_open(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n);
int picture_decode_open_page(const char *path, int page, uint32_t **pixels, int *w, int *h, char *err, size_t n);
#endif
