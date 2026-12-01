/* RelString ($A050) ordering and CmpString ($A03C) equality. */
#include "mac_runtime.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); fails++; } } while (0)

static int32_t call(MacRuntime *rt, uint16_t op, const char *a, const char *b) {
    size_t na = strlen(a), nb = strlen(b);
    memcpy(mac_cpu_ram(rt->cpu) + 0x1000, a, na);
    memcpy(mac_cpu_ram(rt->cpu) + 0x1100, b, nb);
    mac_cpu_set(rt->cpu, MAC_A0, 0x1000);
    mac_cpu_set(rt->cpu, MAC_A1, 0x1100);
    mac_cpu_set(rt->cpu, MAC_D0, (uint32_t)(na << 16 | nb));
    CHECK(mac_cmpstring_service(rt, op) == 1);
    return (int16_t)mac_cpu_get(rt->cpu, MAC_D0);
}

int main(void) {
    MacRuntime rt = {0};
    rt.cpu = mac_cpu_create(65536);
    CHECK(rt.cpu != NULL);
    if (!rt.cpu) return 1;
    CHECK(call(&rt, 0xa050, "abc", "abc") == 0);
    CHECK(call(&rt, 0xa050, "abc", "abd") < 0);
    CHECK(call(&rt, 0xa050, "abd", "abc") > 0);
    CHECK(call(&rt, 0xa050, "abc", "ab") > 0);
    CHECK(call(&rt, 0xa050, "ABC", "abc") == 0);   /* bit 9 clear: case-insensitive */
    CHECK(call(&rt, 0xa03c, "abc", "abd") == 1);   /* CmpString remains a boolean */
    CHECK(call(&rt, 0xa03c, "abc", "abc") == 0);
    mac_runtime_destroy(&rt);
    puts(fails ? "compare checks FAILED" : "compare checks ok");
    return fails ? 1 : 0;
}
