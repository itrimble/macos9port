#include "menu_clock.h"
#include "desktop_theme.h"

#include <time.h>

static int text_y(int box_y, int box_h) {
    int lh = typeface_line_height(0);
    int y = box_y + (box_h - lh) / 2;
    return y < box_y ? box_y : y;
}

void menu_clock_draw(const Session *s, Fb *fb, int menus_right) {
    if (!s || !fb) return;
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    char clock[32];
    const char *fmt = s->clock_24h ? (s->clock_seconds ? "%a %H:%M:%S" : "%a %H:%M")
                                   : (s->clock_seconds ? "%a %l:%M:%S %p" : "%a %l:%M %p");
    strftime(clock, sizeof clock, fmt, &tm);
    const char *clk = clock[0] == ' ' ? clock + 1 : clock;
    int finder_w = fb_text_width(menu_title(7));
    int clock_w = fb_text_width(clk);
    int my = text_y(0, 19);
    if (s->sw - finder_w - 12 < menus_right + 8) finder_w = -16;   /* no room: drop the label */
    /* Narrow desktops (phone cover screens): shorten the clock, then drop it,
     * rather than drawing it over the menu titles. */
    if (s->sw - finder_w - 28 - clock_w < menus_right + 8) {
        strftime(clock, sizeof clock, s->clock_24h ? "%H:%M" : "%l:%M", &tm);
        clk = clock[0] == ' ' ? clock + 1 : clock;
        clock_w = fb_text_width(clk);
    }
    if (s->sw - finder_w - 28 - clock_w >= menus_right + 8)
        fb_text(fb, s->sw - finder_w - 28 - clock_w, my, desktop_theme_color(THEME_FOREGROUND), clk);
}
