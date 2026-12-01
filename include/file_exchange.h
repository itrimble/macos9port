#ifndef OS999_FILE_EXCHANGE_H
#define OS999_FILE_EXCHANGE_H
#include "ospi.h"
enum { FILE_EXCHANGE_AUTO = 0, FILE_EXCHANGE_TEXT = 1, FILE_EXCHANGE_MOVIE = 2 };
/* Handler for a file name's extension, or AUTO. */
int file_exchange_handler(Session *s, const char *name);
const char *file_exchange_handler_name(int handler);
/* Cycle AUTO -> TEXT -> MOVIE -> AUTO for a lower-case extension. */
int file_exchange_cycle(Session *s, const char *ext);
#endif
