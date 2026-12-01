#ifndef OS999_MAC_QUICKTIME_H
#define OS999_MAC_QUICKTIME_H
#include "mac_runtime.h"
#include <stdint.h>
/* Movie Toolbox ($AAAA) compatibility selectors. Returns 1 handled, 0 not ours, -1 halt. */
int mac_quicktime_service(MacRuntime *rt, uint16_t opcode);
#endif
