#ifndef OS999_PICTURE_HOST_H
#define OS999_PICTURE_HOST_H
#include <stddef.h>
#include <stdint.h>
/* Decode one still image to RGBA pixels. The caller owns the returned malloc buffer. */
typedef struct {
    int (*open)(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n);
    int (*open_page)(const char *path, int page, uint32_t **pixels, int *w, int *h, char *err, size_t n);
    int (*page_count)(const char *path);
} PictureHostBackend;
void picture_host_install(const PictureHostBackend *backend);
const PictureHostBackend *picture_host_backend(void);
#endif
