#include "mac_runtime.h"
#include <stdio.h>
#include <stdlib.h>

/* Calls that startup code (extensions, patches, a Component Manager) makes and that no other service covers. One function per call, each
 * with its register or stack convention as I understand the public interface; nothing here is checked against a real system. */

/* StackSpace ($A065): D0 = the bytes between the stack pointer and the top of the application heap (ApplLimit, $130), 0 when they have met. */
static int stack_space(MacRuntime *rt) {
    MacCpu *cpu = rt->cpu;
    uint32_t sp = mac_cpu_get(cpu, MAC_A7), limit = mac_cpu_read(cpu, 0x130, 4);
    uint32_t free_bytes = sp > limit ? sp - limit : 0;
    mac_cpu_set(cpu, MAC_D0, free_bytes);
    if (getenv("OSPI_STACK_TRACE"))
        fprintf(stderr, "stack-space pc=%08x sp=%08x applLimit=%08x result=%08x a5=%08x stack_base=%08x d1=%08x d2=%08x a0=%08x\n",
                (unsigned)rt->last_trap_pc, (unsigned)sp, (unsigned)limit, (unsigned)free_bytes,
                (unsigned)rt->a5, (unsigned)rt->stack_base, (unsigned)mac_cpu_get(cpu, MAC_D1),
                (unsigned)mac_cpu_get(cpu, MAC_D2), (unsigned)mac_cpu_get(cpu, MAC_A0));
    return 1;
}

int mac_ext_support_service(MacRuntime *rt, uint16_t opcode) {
    if (opcode != 0xa065) return 0;
    if (!rt || !rt->cpu || mac_cpu_halted(rt->cpu)) return -1;
    return stack_space(rt);
}
