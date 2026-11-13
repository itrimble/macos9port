#include "mac_init.h"

#include <string.h>

/* A ROM identity for startup code that asks which machine it is on.
 *
 * Some extensions read ROMBase ($2AE) and the ROM version word at ROMBase+8 and work out the addresses of routines inside "their" ROM from tables of
 * their own, one table per ROM version they know. OS999 has no ROM and ships none. What it can do is publish an authored region so that the question
 * has an answer: a zeroed block with a version word at +8 and nothing else. The six table offsets an extension reads for that version each point at
 * a single RTS this runtime writes, so a call through one of them returns at once instead of running whatever zeros decode to.
 *
 * What this is not: it is not a ROM and does not make any ROM routine exist. A program that needs a routine to DO something at those addresses gets
 * an immediate return. The version is the Macintosh Quadra's 68040 family value $067C, a public identifier. */
enum { ROM_BYTES = 0x20000, ROM_VERSION_OFFSET = 8, ROM_BASE = 0x2ae };

void mac_rom_identity_install(MacRuntime *rt, uint16_t version, const uint32_t *routine_offsets, unsigned count) {
    if (!rt || !rt->cpu || mac_cpu_read(rt->cpu, ROM_BASE, 4)) return; /* already has one */
    uint32_t block = mac_runtime_alloc(rt, ROM_BYTES);
    if (!block) return;
    memset(mac_cpu_ram(rt->cpu) + block, 0, ROM_BYTES);
    mac_cpu_write(rt->cpu, block + ROM_VERSION_OFFSET, 2, version);
    for (unsigned i = 0; i < count; i++)
        if (routine_offsets[i] + 2 <= ROM_BYTES) mac_cpu_write(rt->cpu, block + routine_offsets[i], 2, 0x4e75);
    mac_cpu_write(rt->cpu, ROM_BASE, 4, block);
}
