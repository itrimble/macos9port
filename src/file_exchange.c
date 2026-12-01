#include "file_exchange.h"
#include "control_panels.h"
#include "control_panel_store.h"

#include <ctype.h>
#include <string.h>

static void extension_of(const char *name, char out[16]) {
    out[0] = 0;
    const char *dot = name ? strrchr(name, '.') : NULL;
    if (!dot || !dot[1]) return;
    size_t n = strlen(dot + 1);
    if (n >= 16) return;
    for (size_t i = 0; i < n; i++) out[i] = (char)tolower((unsigned char)dot[1 + i]);
    out[n] = 0;
}

int file_exchange_handler(Session *s, const char *name) {
    char ext[16];
    extension_of(name, ext);
    os999_cp_store_t *store = control_panels_store(s);
    if (!ext[0] || !store) return FILE_EXCHANGE_AUTO;
    int h = os999_cp_store_get_int(store, "file_exchange", ext, FILE_EXCHANGE_AUTO);
    return h == FILE_EXCHANGE_TEXT || h == FILE_EXCHANGE_MOVIE ? h : FILE_EXCHANGE_AUTO;
}

const char *file_exchange_handler_name(int handler) {
    return handler == FILE_EXCHANGE_TEXT ? "Text Editor" : handler == FILE_EXCHANGE_MOVIE ? "Movie Player" : "Automatic";
}

int file_exchange_cycle(Session *s, const char *ext) {
    os999_cp_store_t *store = control_panels_store(s);
    if (!store || !ext || !ext[0]) return -1;
    int h = os999_cp_store_get_int(store, "file_exchange", ext, FILE_EXCHANGE_AUTO);
    h = h == FILE_EXCHANGE_AUTO ? FILE_EXCHANGE_TEXT : h == FILE_EXCHANGE_TEXT ? FILE_EXCHANGE_MOVIE : FILE_EXCHANGE_AUTO;
    if (os999_cp_store_set_int(store, "file_exchange", ext, h) != 0) return -1;
    return os999_cp_store_save(store) == 0 ? h : -1;
}
