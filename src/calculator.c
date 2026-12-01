#include "calculator.h"
#include "desktop_theme.h"
#include "session_int.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char display[32]; double acc; char op; int fresh; int error; } CalcState;

enum { CALC_W = 224, CALC_H = 300, COLS = 4, ROWS = 5 };
static const char *const k_keys[ROWS][COLS] = {
    {"C", "+/-", "%", "/"},
    {"7", "8", "9", "*"},
    {"4", "5", "6", "-"},
    {"1", "2", "3", "+"},
    {"0", ".", "=", ""},
};

static CalcState *state_of(const Window *w) {
    return w && w->kind == WIN_CALC ? w->calculator : NULL;
}
const char *calculator_display(const Window *w) {
    CalcState *st = state_of(w);
    return st ? st->display : "";
}

static void set_display(CalcState *st, double value) {
    if (!isfinite(value)) { snprintf(st->display, sizeof st->display, "Error"); st->error = 1; return; }
    st->error = 0;
    snprintf(st->display, sizeof st->display, "%.10g", value);
}
static double value_of(const CalcState *st) { return st->error ? 0 : atof(st->display); }
static double apply(double a, double b, char op) {
    if (op == '+') return a + b;
    if (op == '-') return a - b;
    if (op == '*') return a * b;
    if (op == '/') return b == 0 ? NAN : a / b;
    return b;
}

static void press(CalcState *st, char key) {
    if (key == 'C') {
        st->acc = 0; st->op = 0; st->fresh = 1; st->error = 0;
        snprintf(st->display, sizeof st->display, "0"); return;
    }
    if (key == '=') {
        if (st->op) { set_display(st, apply(st->acc, value_of(st), st->op)); st->op = 0; st->fresh = 1; }
        return;
    }
    if (key == '+' || key == '-' || key == '*' || key == '/') {
        if (st->op && !st->fresh) set_display(st, apply(st->acc, value_of(st), st->op));
        st->acc = value_of(st); st->op = key; st->fresh = 1; return;
    }
    if (key == '%') { set_display(st, value_of(st) / 100.0); st->fresh = 1; return; }
    if (key == 'n') { set_display(st, -value_of(st)); return; }
    if (key == 8) {
        if (!st->fresh) {
            size_t n = strlen(st->display);
            if (n > 0) st->display[n - 1] = 0;
            if (!st->display[0] || !strcmp(st->display, "-")) strcpy(st->display, "0");
        }
        return;
    }
    if ((key >= '0' && key <= '9') || key == '.') {
        if (st->fresh || st->error) { st->display[0] = 0; st->fresh = 0; st->error = 0; }
        if (key == '.' && strchr(st->display, '.')) return;
        size_t n = strlen(st->display);
        if (n + 1 < sizeof st->display) { st->display[n] = key; st->display[n + 1] = 0; }
    }
}

int calculator_open(Session *s) {
    if (!s) return 0;
    for (int i = 0; i < s->nwin; i++)
        if (s->win[i].kind == WIN_CALC) { bring_front(s, i); return 0; }
    if (s->nwin >= OSPI_MAX_WIN) return -1;
    CalcState *st = calloc(1, sizeof *st);
    if (!st) return -1;
    st->fresh = 1;
    snprintf(st->display, sizeof st->display, "0");
    Window *w = &s->win[s->nwin++];
    memset(w, 0, sizeof *w);
    w->kind = WIN_CALC;
    snprintf(w->title, sizeof w->title, "Calculator");
    w->calculator = st;
    w->w = CALC_W; w->h = CALC_H;
    w->x = (s->sw - w->w) / 2; w->y = (s->sh - w->h) / 2;
    if (w->x < 8) w->x = 8;
    if (w->y < 32) w->y = 32;
    return 1;
}

int calculator_command(Session *s, int cmd) {
    if (cmd != CMD_CALCULATOR) return 0;
    (void)calculator_open(s);
    return 1;
}

static Rect button_rect(const Layout *lay, int i) {
    int col = i % COLS, row = i / COLS;
    int gap = 4, bw = (lay->content.w - gap * (COLS + 1)) / COLS;
    int bh = (lay->content.h - 48 - gap * (ROWS + 1)) / ROWS;
    if (bw < 10) bw = 10;
    if (bh < 10) bh = 10;
    return (Rect){lay->content.x + gap + col * (bw + gap), lay->content.y + 44 + gap + row * (bh + gap), bw, bh};
}

void calculator_paint(Fb *fb, const Window *w) {
    CalcState *st = state_of(w);
    if (!fb || !st) return;
    Layout lay;
    window_layout(w, &lay);
    uint32_t fg = desktop_theme_color(THEME_FOREGROUND);
    fb_fill(fb, lay.content.x + 6, lay.content.y + 6, lay.content.w - 12, 30, desktop_theme_color(THEME_MENU));
    fb_frame(fb, lay.content.x + 6, lay.content.y + 6, lay.content.w - 12, 30, desktop_theme_color(THEME_FRAME));
    int tw = fb_text_width(st->display);
    fb_text(fb, lay.content.x + 6 + lay.content.w - 12 - tw - 6, lay.content.y + 13, fg, st->display);
    for (int i = 0; i < ROWS * COLS; i++) {
        const char *label = k_keys[i / COLS][i % COLS];
        if (!label[0]) continue;
        Rect r = button_rect(&lay, i);
        fb_fill(fb, r.x, r.y, r.w, r.h, desktop_theme_color(THEME_PANEL));
        fb_frame(fb, r.x, r.y, r.w, r.h, desktop_theme_color(THEME_FRAME));
        int lw = fb_text_width(label);
        fb_text(fb, r.x + (r.w - lw) / 2, r.y + (r.h - typeface_line_height(0)) / 2, fg, label);
    }
}

int calculator_click(Session *s, int x, int y, int clicks) {
    (void)clicks;
    if (!s || s->nwin < 1) return 0;
    Window *w = &s->win[s->nwin - 1];
    if (w->kind != WIN_CALC) return 0;
    Layout lay;
    window_layout(w, &lay);
    if (!rect_has(lay.content, x, y)) return 0;
    for (int i = 0; i < ROWS * COLS; i++) {
        const char *label = k_keys[i / COLS][i % COLS];
        if (!label[0] || !rect_has(button_rect(&lay, i), x, y)) continue;
        char key = label[0];
        if (!strcmp(label, "+/-")) key = 'n';
        press(state_of(w), key);
        return 1;
    }
    return 1;
}

int calculator_key(Session *s, int key, int mods) {
    if (!s || s->nwin < 1 || (mods & MOD_CMD)) return 0;
    Window *w = &s->win[s->nwin - 1];
    if (w->kind != WIN_CALC) return 0;
    if (key == '\r' || key == '\n') key = '=';
    if (key == 27) { close_index(s, s->nwin - 1); return 1; }
    if ((key >= '0' && key <= '9') || key == '.' || key == '+' || key == '-' || key == '*' || key == '/' ||
        key == '=' || key == 'c' || key == 'C' || key == 8 || key == 127) {
        press(state_of(w), key == 'c' ? 'C' : key == 127 ? 8 : (char)key);
        return 1;
    }
    return 0;
}

void calculator_release(Window *w) {
    if (!w || w->kind != WIN_CALC || !w->calculator) return;
    free(w->calculator);
    w->calculator = NULL;
}
