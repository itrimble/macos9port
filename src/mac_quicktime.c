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
    if (selector == 0x82d3 || selector == 0x82d4) {
        mac_cpu_set(rt->cpu, MAC_D0, 0);
        return 1;
    }
    if (selector == 0x02e2) {
        /* Registration-status probe: one byte result. Not registered. */
        uint32_t sp = mac_cpu_get(rt->cpu, MAC_A7);
        if (mac_cpu_write(rt->cpu, sp, 1, 0)) return -1;
        return 1;
    }
    if (selector == 0x02d4) {
        /* Private registration probe: two long arguments and a word result.
         * Report unimpErr rather than success; Player's caller treats any
         * nonzero result as "skip registration" and returns normally. */
        uint32_t sp = mac_cpu_get(rt->cpu, MAC_A7);
        if (mac_cpu_write(rt->cpu, sp + 8, 2, (uint16_t)-4)) return -1;
        mac_cpu_set(rt->cpu, MAC_A7, sp + 8);
        return 1;
    }
    return 0;
}
