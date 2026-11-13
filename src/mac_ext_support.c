#include "mac_runtime.h"

/* Calls that startup code (extensions, patches, a Component Manager) makes and that no other service covers. One function per call, each
 * with its register or stack convention as I understand the public interface; nothing here is checked against a real system. */

/* StackSpace ($A065): D0 = the bytes between the stack pointer and the top of the application heap (ApplLimit, $130), 0 when they have met. */
static int stack_space(MacRuntime *rt) {
    MacCpu *cpu = rt->cpu;
    uint32_t sp = mac_cpu_get(cpu, MAC_A7), limit = mac_cpu_read(cpu, 0x130, 4);
    mac_cpu_set(cpu, MAC_D0, sp > limit ? sp - limit : 0);
    return 1;
}

int mac_ext_support_service(MacRuntime *rt, uint16_t opcode) {
    if (opcode != 0xa065) return 0;
    if (!rt || !rt->cpu || mac_cpu_halted(rt->cpu)) return -1;
    return stack_space(rt);
}
