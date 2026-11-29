#ifndef OS999_DESKTOP_DISPLAY_H
#define OS999_DESKTOP_DISPLAY_H

#include "ospi.h"
#include <SDL.h>

/* The host window, renderer, streaming texture and the two desktop-sized
 * buffers. They follow the logical desktop size (OSPI_W x OSPI_H) and the
 * Screen size percent chosen in Monitors & Display. The buffers and the
 * texture hold (w * render) x (h * render) device pixels; `render` follows the
 * window's real pixel density and is also the screen scale of
 * draw.h, so everything painted through fb_init_screen() agrees with it. */
typedef struct {
    SDL_Window *win;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    uint32_t *frame;      /* what is presented */
    uint32_t *backdrop;   /* the desktop behind the startup animation */
    int w, h, scale;      /* what the buffers and the window were made for */
    int render;           /* device pixels per logical point in frame, backdrop and tex */
    int refused;          /* a render scale whose buffers could not be made; not retried */
    int nearest;          /* the Crisp Nearest-Neighbor Scaling choice */
} DesktopDisplay;

/* Restore the saved mode for `volume`, then open the window at that size.
 * Returns 0, or -1 after printing why and releasing everything. */
int desktop_display_open(DesktopDisplay *d, const char *volume);
void desktop_display_close(DesktopDisplay *d);
/* Follow a mode, Screen size or pixel-density change (the window moved to
 * another display). Returns nonzero when frame, backdrop and tex were replaced
 * and the caller must re-read them: 1 when the desktop size changed (host-drawn
 * surfaces are re-placed), 2 when only the render scale did. If the new buffers
 * cannot be made the old mode, or the old render scale, is kept. */
int desktop_display_sync(DesktopDisplay *d, Session *s);
/* Upload d->frame and present it stretched over the whole window. */
void desktop_display_present(DesktopDisplay *d);
/* Device pixels in frame and in backdrop. */
size_t desktop_display_pixels(const DesktopDisplay *d);
void desktop_display_point(SDL_Window *win, int x, int y, int *out_x, int *out_y);

#endif
