#include "quicktime_movie.h"
#include "movie_host.h"
#include "picture_host.h"
#include <stdlib.h>
#include <string.h>
#include "quicktime_decode.h"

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
    QtDecoder *d = qt_decode_open(path, err, n);
    if (!d) return -1;
    double pts = 0;
    const uint32_t *frame = NULL;
    int width = 0, height = 0;
    int ok = qt_decode_next(d, &pts) > 0 && (frame = qt_decode_pixels(d, &width, &height)) && width > 0 && height > 0;
    uint32_t *copy = ok ? malloc((size_t)width * (size_t)height * sizeof *copy) : NULL;
    if (copy) memcpy(copy, frame, (size_t)width * (size_t)height * sizeof *copy);
    qt_decode_close(d);
    if (!copy) return -1;
    *pixels = copy; *w = width; *h = height;
    return 0;
}
void quicktime_install_backend(void) {
    static const PictureHostBackend picture = {picture_open_host};
    picture_host_install(&picture);
    static const MovieHostBackend backend = {open_host, close_host, play_host, pause_host,
        seek_host, tick_host, state_host, time_host, duration_host, pixels_host, volume_host, get_volume_host};
    movie_host_install(&backend);
}
