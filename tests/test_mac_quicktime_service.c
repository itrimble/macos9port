#include "mac_runtime.h"
#include "mac_quicktime.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void) {
    MacRuntime rt;
    memset(&rt, 0, sizeof rt);
    rt.cpu = mac_cpu_create(65536);
    CHECK(rt.cpu != NULL);
    if (!rt.cpu) return 1;
    mac_cpu_set(rt.cpu, MAC_D0, 0x82d4u);
    CHECK(mac_quicktime_service(&rt, 0xaaaa) == 1 && mac_cpu_get(rt.cpu, MAC_D0) == 0);
    mac_cpu_set(rt.cpu, MAC_D0, 0x82d3u);
    CHECK(mac_quicktime_service(&rt, 0xaaaa) == 1 && mac_cpu_get(rt.cpu, MAC_D0) == 0);
    mac_cpu_set(rt.cpu, MAC_D0, 0x0005u);
    CHECK(mac_quicktime_service(&rt, 0xaaaa) == 0 && mac_cpu_get(rt.cpu, MAC_D0) == 0x0005u);
    CHECK(mac_quicktime_service(&rt, 0xa000) == 0);
    mac_cpu_set(rt.cpu, MAC_A7, 0x9000u);
    mac_cpu_write(rt.cpu, 0x9000, 4, 0);
    mac_cpu_write(rt.cpu, 0x9004, 4, 0);
    mac_cpu_write(rt.cpu, 0x9008, 2, 0x1234);
    mac_cpu_set(rt.cpu, MAC_D0, 0x02d4u);
    CHECK(mac_quicktime_service(&rt, 0xaaaa) == 1);
    CHECK(mac_cpu_get(rt.cpu, MAC_A7) == 0x9008u && (int16_t)mac_cpu_read(rt.cpu, 0x9008, 2) == -4);
    mac_cpu_set(rt.cpu, MAC_A7, 0x9000u);
    mac_cpu_write(rt.cpu, 0x9000, 2, 0x1234);
    mac_cpu_set(rt.cpu, MAC_D0, 0x02e2u);
    CHECK(mac_quicktime_service(&rt, 0xaaaa) == 1 && mac_cpu_read(rt.cpu, 0x9000, 1) == 0);
    mac_cpu_set(rt.cpu, MAC_D0, 0x7174696du);
    int cr = mac_system_service(&rt, 0xa1ad);
    CHECK(cr == 1 && (int16_t)mac_cpu_get(rt.cpu, MAC_D0) == -5551);
    rt.file_async_now = 1;
    mac_cpu_set(rt.cpu, MAC_D0, 0x7174696du);
    CHECK(mac_system_service(&rt, 0xa1ad) == 1 && mac_cpu_get(rt.cpu, MAC_D0) == 0 &&
          mac_cpu_get(rt.cpu, MAC_A0) == 0x04030000u);
    mac_cpu_destroy(rt.cpu);
    printf("mac_quicktime_service: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
