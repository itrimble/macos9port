#include "ext_init.h"
#include "mac_init.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { EXT_FORK_MAX = 16 * 1024 * 1024 };

static void set_error(ExtEntry *e, const char *message) {
    e->status = EXT_FAILED;
    snprintf(e->error, sizeof e->error, "%s", message);
}

/* 0 ok (report filled), -1 unusable fork, -2 runtime halted. */
static int run_entry(MacRuntime *rt, ExtEntry *e, MacInitReport *rep) {
    memset(rep, 0, sizeof *rep);
    FILE *f = fopen(e->fork_path, "rb");
    if (!f) { snprintf(rep->error, sizeof rep->error, "cannot read extension file"); return -1; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *bytes = size > 0 && size <= EXT_FORK_MAX ? malloc((size_t)size) : NULL;
    if (!bytes || fread(bytes, 1, (size_t)size, f) != (size_t)size) {
        free(bytes);
        fclose(f);
        snprintf(rep->error, sizeof rep->error, "extension file is empty or too large");
        return -1;
    }
    fclose(f);
    MacResourceFork fork;
    char err[96];
    int rc = -1;
    if (mac_resource_open_container(&fork, bytes, (size_t)size, err, sizeof err) != 0)
        snprintf(rep->error, sizeof rep->error, "no readable resource fork");
    else {
        char rel[256];
        snprintf(rel, sizeof rel, "System Folder/Extensions/%s", e->name);
        rc = mac_init_run_file(rt, &fork, rel, MAC_INIT_BUDGET, rep);
        if (rc == 0 && rep->count == 0) {
            snprintf(rep->error, sizeof rep->error, "no startup INIT (IDs 0-31)");
            rc = -4; /* a patch or support file, not startup code */
        }
    }
    free(bytes); /* INIT code was copied into guest RAM */
    if (getenv("OSPI_EXT_REPORT")) { /* what the extension did to the system, one line each (diagnosis and docs) */
        fprintf(stderr, "Extension %s: %d INIT(s) ran, rc=%d%s%s; handlers changed for", e->name, rep->count, rc, rep->error[0] ? ", " : "", rep->error);
        for (unsigned i = 0; i < rep->patched_count; i++) fprintf(stderr, " $%04X", rep->patched[i]);
        fprintf(stderr, "%s; Gestalt selectors registered:", rep->patched_count ? "" : " (none)");
        for (unsigned i = 0; i < rep->gestalt_count; i++) fprintf(stderr, " '%c%c%c%c'", rep->gestalt[i] >> 24, (rep->gestalt[i] >> 16) & 255, (rep->gestalt[i] >> 8) & 255, rep->gestalt[i] & 255);
        fprintf(stderr, "%s\n", rep->gestalt_count ? "" : " (none)");
    }
    return rc;
}

/* A host the extensions run on: bare guest, with the guest volume (read-only) behind the File Manager so an INIT can find itself and its folder. */
static int make_host(MacRuntime *rt, const ExtList *list, char *err, size_t n) {
    if (mac_init_host_create(rt, err, n) != 0) return -1;
    if (list->root[0] && mac_files_root(rt, list->root) != 0 && err && n) snprintf(err, n, "no volume");
    return 0;
}

int ext_init_load_all(ExtList *list) {
    if (!list) return -1;
    MacRuntime *rt = calloc(1, sizeof *rt);
    char err[160];
    if (!rt || make_host(rt, list, err, sizeof err) != 0) {
        for (int k = 0; k < list->load_count; k++) set_error(&list->items[list->load[k]], "extension host unavailable");
        free(rt);
        return 0;
    }
    rt->trace = getenv("OSPI_EXT_TRACE") != NULL;
    int loaded[EXT_MAX], loaded_count = 0;
    for (int k = 0; k < list->load_count; k++) {
        ExtEntry *e = &list->items[list->load[k]];
        MacInitReport rep;
        int rc = run_entry(rt, e, &rep);
        if (rc == 0) {
            e->status = EXT_LOADED;
            loaded[loaded_count++] = list->load[k];
            continue;
        }
        set_error(e, rep.error[0] ? rep.error : "failed");
        if (rc == -3) e->status = EXT_UNSUPPORTED;
        if (rc == -4) e->status = EXT_NO_INIT;
        if (rc == -2) { /* host is dead: rebuild and replay what loaded */
            const char *dump = getenv("OSPI_EXT_DUMP");   /* diagnosis: the guest's RAM where the extension stopped */
            FILE *df = dump ? fopen(dump, "wb") : NULL;
            if (df) {
                fwrite(mac_cpu_ram(rt->cpu), 1, mac_cpu_ram_size(rt->cpu), df);
                fclose(df);
                uint32_t a7 = mac_cpu_get(rt->cpu, MAC_A7);
                fprintf(stderr, "Extension %s: halted at pc=%08x, RAM written to %s\n", e->name, mac_cpu_get(rt->cpu, MAC_PC), dump);
                fprintf(stderr, "  a7=%08x a6=%08x a0=%08x d0=%08x stack:", a7, mac_cpu_get(rt->cpu, MAC_A6), mac_cpu_get(rt->cpu, MAC_A0), mac_cpu_get(rt->cpu, MAC_D0));
                for (unsigned i = 0; i < 8; i++) fprintf(stderr, " %08x", mac_cpu_read(rt->cpu, a7 + i * 4, 4));
                fputc('\n', stderr);
                fprintf(stderr, "  d1=%08x d2=%08x d3=%08x d4=%08x d5=%08x d6=%08x d7=%08x a1=%08x a2=%08x a3=%08x a4=%08x a5=%08x\n", mac_cpu_get(rt->cpu, MAC_D1), mac_cpu_get(rt->cpu, MAC_D2), mac_cpu_get(rt->cpu, MAC_D3), mac_cpu_get(rt->cpu, MAC_D4), mac_cpu_get(rt->cpu, MAC_D5), mac_cpu_get(rt->cpu, MAC_D6), mac_cpu_get(rt->cpu, MAC_D7), mac_cpu_get(rt->cpu, MAC_A1), mac_cpu_get(rt->cpu, MAC_A2), mac_cpu_get(rt->cpu, MAC_A3), mac_cpu_get(rt->cpu, MAC_A4), mac_cpu_get(rt->cpu, MAC_A5));
            }
            mac_runtime_destroy(rt);
            if (make_host(rt, list, err, sizeof err) != 0) { free(rt); return loaded_count; }
            for (int i = 0; i < loaded_count; i++) run_entry(rt, &list->items[loaded[i]], &rep);
        }
    }
    mac_runtime_destroy(rt);
    free(rt);
    return loaded_count;
}

int ext_init_apply(ExtList *list, MacRuntime *rt, char *err, size_t n) {
    int applied = 0;
    for (int k = 0; list && rt && k < list->load_count; k++) {
        ExtEntry *e = &list->items[list->load[k]];
        if (e->status != EXT_LOADED) continue;
        MacInitReport rep;
        if (run_entry(rt, e, &rep) != 0) {
            if (err && n) snprintf(err, n, "%s: %s", e->name, rep.error);
            return -1;
        }
        applied++;
    }
    return applied;
}
