#include "mac_init.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HOST_DATA = 256, HOST_MAP = 384, HOST_TOTAL = HOST_MAP + 62 };

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)(v >> 16)); put16(p + 2, (uint16_t)v); }

/* Authored resource fork: CODE 0 (one near jump-table entry) and CODE 1 (RTS).
 * Static because the runtime keeps referring to it. */
static const MacResourceFork *host_fork(void) {
    static uint8_t bytes[HOST_TOTAL];
    static MacResourceFork fork;
    static int ready;
    if (ready) return &fork;
    uint8_t *b = bytes;
    put32(b, HOST_DATA); put32(b + 4, HOST_MAP); put32(b + 8, 38); put32(b + 12, 62);
    put32(b + HOST_DATA, 24);
    put32(b + HOST_DATA + 4, 0x100); put32(b + HOST_DATA + 8, 0x100);
    put32(b + HOST_DATA + 12, 8); put32(b + HOST_DATA + 16, 32);
    put16(b + HOST_DATA + 20, 0); put16(b + HOST_DATA + 22, 0x3f3c);
    put16(b + HOST_DATA + 24, 1); put16(b + HOST_DATA + 26, 0xa9f0);
    put32(b + HOST_DATA + 28, 6);
    put16(b + HOST_DATA + 32, 0); put16(b + HOST_DATA + 34, 1); put16(b + HOST_DATA + 36, 0x4e75);
    put16(b + HOST_MAP + 24, 28); put16(b + HOST_MAP + 26, 62);
    put16(b + HOST_MAP + 28, 0); put32(b + HOST_MAP + 30, MAC_CODE_TYPE);
    put16(b + HOST_MAP + 34, 1); put16(b + HOST_MAP + 36, 10);
    for (unsigned i = 0; i < 2; i++) {
        put16(b + HOST_MAP + 38 + i * 12, (uint16_t)i);
        put16(b + HOST_MAP + 40 + i * 12, 0xffff);
    }
    b[HOST_MAP + 50 + 7] = 28;
    char err[96];
    if (mac_resource_open(&fork, bytes, HOST_TOTAL, err, sizeof err) != 0) return NULL;
    ready = 1;
    return &fork;
}

/* A started system already has QuickDraw and a Window Manager port. A runtime
 * that has not run InitGraf yet gets the same, so extensions that draw icons or
 * query the port behave as they would at startup. The application's own
 * InitGraf later replaces these. */
static void prepare_graphics(MacRuntime *rt) {
    if (rt->qd_globals) return;
    MacCpu *cpu = rt->cpu;
    uint32_t sp = mac_cpu_get(cpu, MAC_A7), a5 = mac_cpu_get(cpu, MAC_A5);
    if (!a5) a5 = rt->a5;
    mac_cpu_set(cpu, MAC_A5, a5);
    mac_cpu_write(cpu, sp - 4, 4, a5 - 8);
    mac_cpu_set(cpu, MAC_A7, sp - 4);
    mac_quickdraw_service(rt, 0xa86e);
    mac_cpu_set(cpu, MAC_A7, sp);
    mac_toolbox_service(rt, 0xa912);
    mac_cpu_set(cpu, MAC_A7, sp);
}

int mac_init_host_create(MacRuntime *rt, char *err, size_t n) {
    const MacResourceFork *fork = host_fork();
    if (!fork) {
        if (err && n) snprintf(err, n, "Could not build the extension host fork.");
        return -1;
    }
    int rc = mac_runtime_init(rt, fork, err, n);
    if (rc == 0) {
        /* A started system already has its display and QuickDraw globals. */
        rt->indexed_requested = 1;
    }
    return rc;
}

typedef struct {
    uint32_t traps[4096];
    uint32_t sel[MAC_GESTALT_MAX], val[MAC_GESTALT_MAX], proc[MAC_GESTALT_MAX];
    unsigned gestalt_count;
    uint32_t heap_next;
    uint32_t regs[18];
} Snapshot;

static void save(MacRuntime *rt, Snapshot *s) {
    memcpy(s->traps, rt->trap_addresses, sizeof s->traps);
    memcpy(s->sel, rt->gestalt_sel, sizeof s->sel);
    memcpy(s->val, rt->gestalt_val, sizeof s->val);
    memcpy(s->proc, rt->gestalt_proc, sizeof s->proc);
    s->gestalt_count = rt->gestalt_count;
    s->heap_next = rt->heap_next;
    for (int i = 0; i < 18; i++) s->regs[i] = mac_cpu_get(rt->cpu, (MacCpuReg)i);
}

static void restore_regs(MacRuntime *rt, const Snapshot *s) {
    for (int i = 0; i < 18; i++) mac_cpu_set(rt->cpu, (MacCpuReg)i, s->regs[i]);
}

static void rollback(MacRuntime *rt, const Snapshot *s) {
    memcpy(rt->trap_addresses, s->traps, sizeof s->traps);
    memcpy(rt->gestalt_sel, s->sel, sizeof s->sel);
    memcpy(rt->gestalt_val, s->val, sizeof s->val);
    memcpy(rt->gestalt_proc, s->proc, sizeof s->proc);
    rt->gestalt_count = s->gestalt_count;
    rt->heap_next = s->heap_next;
}

static int cmp_id(const void *a, const void *b) {
    return (int)*(const int16_t *)a - (int)*(const int16_t *)b;
}

static int fail(MacInitReport *rep, const char *message) {
    if (rep) snprintf(rep->error, sizeof rep->error, "%s", message);
    return -1;
}

int mac_init_run_file(MacRuntime *rt, const MacResourceFork *fork, const char *relpath, size_t budget, MacInitReport *rep) {
    if (!relpath) return mac_init_run(rt, fork, budget, rep);
    char old[256];
    mac_files_set_context_file(rt, relpath, old, sizeof old);
    int rc = mac_init_run(rt, fork, budget, rep);
    mac_files_set_context_file(rt, old, NULL, 0);
    return rc;
}

/* Record into `rep` which trap handlers and Gestalt selectors differ from the snapshot taken before the run. */
static void note_changes(const MacRuntime *rt, const Snapshot *s, MacInitReport *rep) {
    if (!rep) return;
    for (unsigned key = 0; key < 4096; key++) {
        if (rt->trap_addresses[key] == s->traps[key] || rep->patched_count >= 32) continue;
        rep->patched[rep->patched_count++] = (uint16_t)(key < 0x800 ? 0xa000u | key : 0xa800u | (key & 0x3ffu));
    }
    for (unsigned i = s->gestalt_count; i < rt->gestalt_count && rep->gestalt_count < 16; i++) rep->gestalt[rep->gestalt_count++] = rt->gestalt_sel[i];
}

int mac_init_run(MacRuntime *rt, const MacResourceFork *fork, size_t budget, MacInitReport *rep) {
    if (rep) memset(rep, 0, sizeof *rep);
    if (!rt || !rt->cpu || !fork || mac_cpu_halted(rt->cpu)) return fail(rep, "No usable runtime.");
    int16_t ids[256];
    size_t total = mac_resource_count(fork), n = 0;
    for (size_t i = 0; i < total && n < 256; i++) {
        MacResource r;
        if (mac_resource_at(fork, i, &r) == 0 && r.type == MAC_INIT_TYPE && r.id >= 0 && r.id <= 31) ids[n++] = r.id;
    }
    qsort(ids, n, sizeof ids[0], cmp_id);
    prepare_graphics(rt);
    {   /* an extension that asks which ROM this is gets an authored answer (mac_rom_identity.c) */
        static const uint32_t routines[6] = {0x117ea, 0x10344, 0x12ba2, 0x12ed4, 0x14474, 0x14620};
        mac_rom_identity_install(rt, 0x067c, routines, 6);
    }
    /* Low memory a started system initialises and extensions read: $28A is the word an extension that provides the Component Manager keeps its
     * globals pointer in, and -1 is its "not set up yet" value (observed: QuickTime's own Component Manager code tests for exactly that, and with
     * zero in the word it treats it as a live pointer and runs away). Set only when nothing has used the word. */
    if (mac_cpu_read(rt->cpu, 0x28a, 4) == 0) mac_cpu_write(rt->cpu, 0x28a, 4, 0xffffffffu);
    /* $6F4 is the instruction-cache flush vector. It holds the unimplemented-trap address (a program compares for that and skips the call), but
     * startup code that moves code about calls it unconditionally. A flush has nothing to do on this CPU model, so give it a routine that returns. */
    if (mac_cpu_read(rt->cpu, 0x6f4, 4) == mac_native_stub(0x89f)) {
        uint32_t flush = mac_runtime_alloc(rt, 4);
        if (flush) { mac_cpu_write(rt->cpu, flush, 2, 0x4e75); mac_cpu_write(rt->cpu, 0x6f4, 4, flush); }
    }
    /* MMU32Bit ($CB2): code that must work in either addressing mode reads this byte to choose between handle flags in the master pointer's top byte
     * (24-bit) and the Memory Manager traps (32-bit). It is only ever set by SwapMMUMode here, so a 32-bit runtime still said "24-bit" and such code
     * wrote lock bits into master pointers. Report what the CPU is actually doing. */
    if (mac_cpu_addr_mode(rt->cpu) == MAC_ADDR_32 && !mac_cpu_read(rt->cpu, 0xcb2, 1)) mac_cpu_write(rt->cpu, 0xcb2, 1, 1);
    static Snapshot snap; /* single execution thread, see mac_cpu.h */
    save(rt, &snap);
    rt->init_guard = 1;
    rt->file_async_now = 1;
    rt->init_violation = 0;
    /* GetResource and friends must see the extension's own resources. */
    MacResourceFork host = rt->fork;
    rt->fork = *fork;
    int result = 0;
    for (size_t k = 0; k < n && result == 0; k++) {
        MacResource r;
        if (mac_resource_find(fork, MAC_INIT_TYPE, ids[k], &r) != 0 || r.size < 2 || r.size > 0x100000) {
            result = fail(rep, "INIT resource is empty or too large.");
            break;
        }
        if (r.size >= 2 && r.data[0] == 0xaa && r.data[1] == 0xfe) { /* MixedModeMagic routine descriptor */
            if (rep) snprintf(rep->error, sizeof rep->error, "%s", "PowerPC code: needs the PEF/CFM runtime.");
            result = -3;
            break;
        }
        uint32_t code = mac_runtime_alloc(rt, (uint32_t)r.size + 8);
        if (!code) { result = fail(rep, "Out of guest memory for INIT."); break; }
        uint32_t sentinel = code + (((uint32_t)r.size + 3) & ~3u);
        memcpy(mac_cpu_ram(rt->cpu) + code, r.data, r.size);
        mac_cpu_write(rt->cpu, sentinel, 2, 0x4e71);
        uint32_t sp = rt->stack_base - 64;
        mac_cpu_write(rt->cpu, sp - 4, 4, sentinel);
        mac_cpu_set(rt->cpu, MAC_A7, sp - 4);
        mac_cpu_set(rt->cpu, MAC_A5, rt->a5);
        mac_cpu_set(rt->cpu, MAC_D0, 0);
        mac_cpu_set(rt->cpu, MAC_SR, 0);
        mac_cpu_set(rt->cpu, MAC_PC, code);
        size_t used = 0;
        while (used < budget && !mac_cpu_halted(rt->cpu) && mac_cpu_get(rt->cpu, MAC_PC) != sentinel) {
            size_t ran = mac_cpu_run(rt->cpu, 1);
            if (!ran) break;
            used += ran;
        }
        if (mac_cpu_halted(rt->cpu)) {
            note_changes(rt, &snap, rep);
            if (rep) snprintf(rep->error, sizeof rep->error, "%s",
                              mac_cpu_error(rt->cpu) ? mac_cpu_error(rt->cpu) : "halted");
            rt->init_guard = 0;
            rt->fork = host;
            return -2;
        }
        if (rt->init_violation) result = fail(rep, "INIT tried to patch a protected trap.");
        else if (mac_cpu_get(rt->cpu, MAC_PC) != sentinel) {
            char why[96];
            snprintf(why, sizeof why, "INIT did not return within its instruction budget (pc=%08x).", mac_cpu_get(rt->cpu, MAC_PC));
            result = fail(rep, why);
            if (getenv("OSPI_EXT_DUMP")) {
                uint32_t a7 = mac_cpu_get(rt->cpu, MAC_A7);
                fprintf(stderr, "init-stop a7=%08x a6=%08x a0=%08x a1=%08x d0=%08x stack:", a7, mac_cpu_get(rt->cpu, MAC_A6),
                        mac_cpu_get(rt->cpu, MAC_A0), mac_cpu_get(rt->cpu, MAC_A1), mac_cpu_get(rt->cpu, MAC_D0));
                for (unsigned i = 0; i < 8; i++) fprintf(stderr, " %08x", mac_cpu_read(rt->cpu, a7 + i * 4, 4));
                fputc('\n', stderr);
            }
            const char *dump = getenv("OSPI_EXT_DUMP");   /* diagnosis only: the guest's RAM where it was stopped */
            FILE *df = dump ? fopen(dump, "wb") : NULL;
            if (df) { fwrite(mac_cpu_ram(rt->cpu), 1, mac_cpu_ram_size(rt->cpu), df); fclose(df); }
        }
        else if (mac_cpu_get(rt->cpu, MAC_A7) != sp) /* a correct INIT pops exactly what it pushed */
            result = fail(rep, "INIT returned with an unbalanced stack (a host call used the wrong argument size).");
        else if (rep) rep->count++;
    }
    rt->init_guard = 0;
    rt->fork = host;
    /* Resources loaded from the extension's fork stay in memory but are no
     * longer cached against file 0, so the next extension cannot be handed them. */
    for (size_t i = 0; i < rt->handle_count; i++)
        if (rt->handles[i].resource && rt->handles[i].resource_owner == 0 && !rt->handles[i].loaded_code)
            rt->handles[i].resource = 0;
    note_changes(rt, &snap, rep);
    if (result != 0) rollback(rt, &snap);
    restore_regs(rt, &snap);
    return result;
}
