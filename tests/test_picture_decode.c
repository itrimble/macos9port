#include "picture_decode.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
char *mkdtemp(char *);
int mkstemps(char *, int);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void) {
    char path[] = "/tmp/os999-picture-decode-XXXXXX.ppm";
    int fd = mkstemps(path, 4);
    CHECK(fd >= 0);
    if (fd < 0) return 1;
    FILE *f = fdopen(fd, "wb");
    CHECK(f != NULL);
    if (!f) return 1;
    fputs("P6\n2 2\n255\n", f);
    const unsigned char rgb[12] = {255,0,0, 0,255,0, 0,0,255, 255,255,255};
    CHECK(fwrite(rgb, 1, sizeof rgb, f) == sizeof rgb);
    fclose(f);
    char err[240] = "";
    uint32_t *px = NULL;
    int w = 0, h = 0;
    CHECK(picture_decode_open(path, &px, &w, &h, err, sizeof err) == 0);
    CHECK(px != NULL && w == 2 && h == 2);
    if (px && w == 2 && h == 2) {
        CHECK(px[0] == 0xFFFF0000u);
        CHECK(px[1] == 0xFF00FF00u);
        CHECK(px[2] == 0xFF0000FFu);
    }
    free(px);
    remove(path);
    printf("picture_decode: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
