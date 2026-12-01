#include "mac_quicktime.h"
#include "mac_cpu.h"

#include <stdio.h>

/* QuickTime 4.0.3's startup extension calls Movie Toolbox selectors 0x82D3 and
 * 0x82D4 before it registers. They are private configuration probes; reporting
 * noErr with D0=0 lets the extension load, and the Player then reaches its idle
 * loop. Other Movie Toolbox selectors remain unhandled so a missing routine is
 * still visible instead of silently succeeding. */

int mac_quicktime_service(MacRuntime *rt, uint16_t opcode) {
    if (!rt || !rt->cpu || opcode != 0xaaaa) return 0;
    uint16_t selector = (uint16_t)(mac_cpu_get(rt->cpu, MAC_D0) & 0xffff);
    if (selector != 0x82d3 && selector != 0x82d4) return 0;
    mac_cpu_set(rt->cpu, MAC_D0, 0);
    return 1;
}
