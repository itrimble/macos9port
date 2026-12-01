#include "quicktime_movie.h"
#include "movie_host.h"
#include "picture_host.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "quicktime_decode.h"
#include "picture_decode.h"
#include "pdf_render.h"

static void *open_host(const char *path, char *error, size_t n) {
    QuickTimeMovie *m = NULL; (void)NewMovieFromFile(&m, path, error, n); return m;
}
static void close_host(void *m) { DisposeMovie(m); }
static void play_host(void *m) { StartMovie(m); }
static void pause_host(void *m) { StopMovie(m); }
static int seek_host(void *m, uint32_t t) { return SetMovieTime(m, t); }
static int tick_host(void *m, uint32_t t) { return MoviesTask(m, t); }
static int state_host(const void *m) { return GetMovieState(m); }
static uint32_t time_host(const void *m) { return GetMovieTime(m); }
static uint32_t duration_host(const void *m) { return GetMovieDuration(m); }
static const uint32_t *pixels_host(const void *m, int *w, int *h) { return GetMoviePixels(m, w, h); }
static void volume_host(void *m, float v) { SetMovieVolume(m, v); }
static float get_volume_host(const void *m) { return GetMovieVolume(m); }
static int picture_open_host(const char *path, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    return picture_decode_open(path, pixels, w, h, err, n);
}
static int picture_open_page_host(const char *path, int page, uint32_t **pixels, int *w, int *h, char *err, size_t n) {
    return picture_decode_open_page(path, page, pixels, w, h, err, n);
}
static int picture_pages_host(const char *path) {
    const char *dot = path ? strrchr(path, '.') : NULL;
    if (!dot || strcasecmp(dot, ".pdf")) return 1;
    return pdf_page_count(path, NULL, 0);
}
void quicktime_install_backend(void) {
    static const PictureHostBackend picture = {picture_open_host, picture_open_page_host, picture_pages_host};
    picture_host_install(&picture);
    static const MovieHostBackend backend = {open_host, close_host, play_host, pause_host,
        seek_host, tick_host, state_host, time_host, duration_host, pixels_host, volume_host, get_volume_host};
    movie_host_install(&backend);
}
