#include "mac_handles.h"

#include <stdlib.h>
#include <string.h>

/* Munger ($A9E0), the Toolbox Utilities search, replace, insert and delete on a handle's bytes.
 *   FUNCTION Munger(h: Handle; offset: LONGINT; ptr1: Ptr; len1: LONGINT; ptr2: Ptr; len2: LONGINT): LONGINT
 * Pascal order: len2 is on top of the stack and the result slot sits above the 24 argument bytes. From my reading of the public interface, not
 * checked against a real system:
 *  - ptr1 is NIL: len1 bytes at offset are replaced by len2 bytes at ptr2 (len1 0 inserts; a negative len1 means "to the end of the block").
 *  - ptr1 is not NIL: the block is searched from offset for len1 bytes equal to ptr1's; if found, that match is replaced the same way; if not
 *    found the block is unchanged and the result is -1.
 *  - ptr2 NIL deletes (the replacement is empty). The result is the offset of the first byte after the replacement (offset itself for a delete),
 *    -1 when nothing was found, and also -1 for an offset outside the block. This result convention is the part I am least sure of. */
static int ok(const MacRuntime *rt, uint32_t p, size_t n) { size_t z = mac_cpu_ram_size(rt->cpu); return p >= 0x400 && p <= z && n <= z - p; }

int mac_munger_service(MacRuntime *rt, uint16_t opcode) {
    if (opcode != 0xa9e0) return 0;
    if (!rt || !rt->cpu || mac_cpu_halted(rt->cpu)) return -1;
    MacCpu *cpu = rt->cpu;
    uint32_t sp = mac_cpu_get(cpu, MAC_A7);
    uint32_t len2 = mac_cpu_read(cpu, sp, 4), ptr2 = mac_cpu_read(cpu, sp + 4, 4), ptr1 = mac_cpu_read(cpu, sp + 8 + 4, 4);
    int32_t len1 = (int32_t)mac_cpu_read(cpu, sp + 8, 4), offset = (int32_t)mac_cpu_read(cpu, sp + 16, 4);
    uint32_t h = mac_cpu_read(cpu, sp + 20, 4), block, size;
    int32_t answer = -1;
    mac_cpu_set(cpu, MAC_A7, sp + 24);
    if (!mac_handle_block(rt, h, &block, &size) || offset < 0 || (uint32_t)offset > size || (ptr2 && len2 && !ok(rt, ptr2, len2)) ||
        len2 > 0x1000000u || (ptr1 && (len1 < 0 || !ok(rt, ptr1, (size_t)len1)))) { mac_cpu_write(cpu, sp + 24, 4, (uint32_t)answer); return 1; }
    uint32_t at = (uint32_t)offset, cut = 0;
    int found = 1;
    if (ptr1) {
        cut = (uint32_t)len1;
        found = 0;
        for (uint32_t i = at; i + cut <= size && !found; i++)
            if (!cut || !memcmp(mac_cpu_ram(cpu) + block + i, mac_cpu_ram(cpu) + ptr1, cut)) { at = i; found = 1; }
    } else cut = len1 < 0 || (uint32_t)len1 > size - at ? size - at : (uint32_t)len1;
    if (found) {
        uint32_t put = ptr2 ? len2 : 0, tail = size - at - cut, new_size = at + put + tail;
        uint8_t *keep = malloc((size_t)put + tail + 1);
        if (!keep) { mac_cpu_write(cpu, sp + 24, 4, (uint32_t)answer); return 1; }
        if (put) memcpy(keep, mac_cpu_ram(cpu) + ptr2, put);
        if (tail) memcpy(keep + put, mac_cpu_ram(cpu) + block + at + cut, tail);
        uint32_t a0 = mac_cpu_get(cpu, MAC_A0), d0 = mac_cpu_get(cpu, MAC_D0);
        mac_cpu_set(cpu, MAC_A0, h); mac_cpu_set(cpu, MAC_D0, new_size);
        mac_memory_service(rt, 0xa024);                                    /* SetHandleSize */
        int16_t err = (int16_t)mac_cpu_read(cpu, 0x220, 2);
        uint32_t moved = mac_cpu_read(cpu, h, 4);
        if (!err && moved && ok(rt, moved, new_size)) {
            memcpy(mac_cpu_ram(cpu) + moved + at, keep, (size_t)put + tail);
            answer = (int32_t)(at + put);
        }
        free(keep);
        mac_cpu_set(cpu, MAC_A0, a0); mac_cpu_set(cpu, MAC_D0, d0);
    }
    mac_cpu_write(cpu, sp + 24, 4, (uint32_t)answer);
    return 1;
}
