/* What startup code (extensions) needs from the runtime and the runtime did not give: Munger, StackSpace, an authored ROM identity, the low-memory
 * words an extension reads, a File Manager answer about the extension's own file, and asynchronous File Manager calls while extensions load.
 * All code here is authored for the test; no Apple bytes. */
#include "mac_handles.h"
#include "mac_init.h"
#include "mac_runtime.h"
#include "ext_fixture.h"

#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static uint32_t rd(MacRuntime *rt, uint32_t a, unsigned n) { return mac_cpu_read(rt->cpu, a, n); }
static void wr(MacRuntime *rt, uint32_t a, unsigned n, uint32_t v) { mac_cpu_write(rt->cpu, a, n, v); }

static int host(MacRuntime *rt) {
    char err[160];
    return mac_init_host_create(rt, err, sizeof err);
}

static int run_code(MacRuntime *rt, const char *file, const uint8_t *code, size_t n) {
    uint8_t buf[1024];
    MacResourceFork fork;
    char err[96];
    MacInitReport rep;
    size_t size = fx_fork(buf, sizeof buf, code, n);
    CHECK(size && mac_resource_open(&fork, buf, size, err, sizeof err) == 0);
    return mac_init_run_file(rt, &fork, file, 100000, &rep);
}

/* Munger(h, offset, ptr1, len1, ptr2, len2): len2 on top, the result slot above 24 argument bytes. */
static int32_t munger(MacRuntime *rt, uint32_t h, int32_t offset, uint32_t p1, int32_t l1, uint32_t p2, uint32_t l2) {
    uint32_t sp = 0x7f0000;
    wr(rt, sp, 4, l2); wr(rt, sp + 4, 4, p2); wr(rt, sp + 8, 4, (uint32_t)l1); wr(rt, sp + 12, 4, p1);
    wr(rt, sp + 16, 4, (uint32_t)offset); wr(rt, sp + 20, 4, h); wr(rt, sp + 24, 4, 0xdeadbeef);
    mac_cpu_set(rt->cpu, MAC_A7, sp);
    CHECK(mac_munger_service(rt, 0xa9e0) == 1 && mac_cpu_get(rt->cpu, MAC_A7) == sp + 24);
    return (int32_t)rd(rt, sp + 24, 4);
}

static void put_text(MacRuntime *rt, uint32_t at, const char *s) { for (size_t i = 0; s[i]; i++) wr(rt, at + (uint32_t)i, 1, (uint8_t)s[i]); }
static int handle_is(MacRuntime *rt, uint32_t h, const char *want) {
    uint32_t p, n;
    return mac_handle_block(rt, h, &p, &n) && n == strlen(want) && !memcmp(mac_cpu_ram(rt->cpu) + p, want, n);
}

static void test_munger(void) {
    static MacRuntime rt;
    CHECK(host(&rt) == 0);
    uint32_t h = mac_handle_new(&rt, 11), p, n, a = 0x7e0000, b = 0x7e0100;
    CHECK(h && mac_handle_block(&rt, h, &p, &n) && n == 11);
    memcpy(mac_cpu_ram(rt.cpu) + p, "hello world", 11);

    put_text(&rt, a, "world"); put_text(&rt, b, "there");
    CHECK(munger(&rt, h, 0, a, 5, b, 5) == 11 && handle_is(&rt, h, "hello there"));          /* search and replace, same length */
    put_text(&rt, a, "there"); put_text(&rt, b, "Mac OS");
    CHECK(munger(&rt, h, 0, a, 5, b, 6) == 12 && handle_is(&rt, h, "hello Mac OS"));         /* the block grows */
    put_text(&rt, a, "Mac ");
    CHECK(munger(&rt, h, 0, a, 4, 0, 0) == 6 && handle_is(&rt, h, "hello OS"));              /* ptr2 nil deletes the match */
    put_text(&rt, a, "zzz");
    CHECK(munger(&rt, h, 0, a, 3, b, 5) == -1 && handle_is(&rt, h, "hello OS"));             /* not found: unchanged */
    put_text(&rt, b, ", ");
    CHECK(munger(&rt, h, 5, 0, 0, b, 2) == 7 && handle_is(&rt, h, "hello,  OS"));            /* ptr1 nil, len1 0: insert at offset */
    CHECK(munger(&rt, h, 5, 0, -1, 0, 0) == 5 && handle_is(&rt, h, "hello"));                /* negative len1: everything from offset */
    CHECK(munger(&rt, h, 99, 0, 0, b, 2) == -1 && handle_is(&rt, h, "hello"));               /* offset past the end */
    CHECK(munger(&rt, 0x12345, 0, 0, 0, b, 2) == -1);                                          /* not a handle of ours */
    CHECK(mac_munger_service(&rt, 0xa9e1) == 0);
    mac_runtime_destroy(&rt);
}

static void test_stack_space_and_low_memory(void) {
    static MacRuntime rt;
    CHECK(host(&rt) == 0);
    CHECK(mac_ext_support_service(&rt, 0xa065) == 1);
    uint32_t sp = mac_cpu_get(rt.cpu, MAC_A7), limit = rd(&rt, 0x130, 4);
    CHECK(mac_cpu_get(rt.cpu, MAC_D0) == (sp > limit ? sp - limit : 0) && mac_cpu_get(rt.cpu, MAC_D0) > 0);
    mac_cpu_set(rt.cpu, MAC_A7, limit > 8 ? limit - 8 : 0);
    CHECK(mac_ext_support_service(&rt, 0xa065) == 1 && mac_cpu_get(rt.cpu, MAC_D0) == 0);
    CHECK(mac_ext_support_service(&rt, 0xa066) == 0);

    /* Before any extension runs the words stay as they were; the first INIT run publishes them. */
    CHECK(rd(&rt, 0x2ae, 4) == 0 && rd(&rt, 0x28a, 4) == 0);
    uint32_t old_flush = rd(&rt, 0x6f4, 4);
    CHECK(run_code(&rt, NULL, FX_OK, sizeof FX_OK) == 0);
    uint32_t rom = rd(&rt, 0x2ae, 4);
    CHECK(rom && rd(&rt, rom + 8, 2) == 0x067c);                       /* an identity with a version word, nothing else */
    CHECK(rd(&rt, rom, 4) == 0 && rd(&rt, rom + 0x1000, 4) == 0);      /* zeroes: no ROM bytes */
    CHECK(rd(&rt, rom + 0x117ea, 2) == 0x4e75 && rd(&rt, rom + 0x14620, 2) == 0x4e75); /* the six routine addresses return at once */
    CHECK(rd(&rt, 0x28a, 4) == 0xffffffffu);                            /* the Component Manager globals pointer: "not set up yet" */
    CHECK(rd(&rt, 0x6f4, 4) != old_flush && rd(&rt, rd(&rt, 0x6f4, 4), 2) == 0x4e75); /* the cache-flush vector now returns */
    CHECK(rd(&rt, 0xcb2, 1) == (mac_cpu_addr_mode(rt.cpu) == MAC_ADDR_32 ? 1 : 0));    /* MMU32Bit follows the CPU */
    CHECK(run_code(&rt, NULL, FX_OK, sizeof FX_OK) == 0 && rd(&rt, 0x2ae, 4) == rom);  /* installed once */
    mac_runtime_destroy(&rt);
}

/* INIT that asks PBGetFCBInfo about the application's resource file (reference 1) and leaves the answers in low memory:
 * $A00 = D0, $A04 = ioFCBParID. */
static const uint8_t FX_FCB[] = {
    0x4e, 0x56, 0xff, 0xc0,             /* link a6,#-64 */
    0x43, 0xee, 0xff, 0xc0,             /* lea -64(a6),a1 */
    0x7c, 0x0f,                         /* moveq #15,d6 */
    0x42, 0x99,                         /* clr.l (a1)+ */
    0x51, 0xce, 0xff, 0xfc,             /* dbra d6,-4 */
    0x41, 0xee, 0xff, 0xc0,             /* lea -64(a6),a0 */
    0x31, 0x7c, 0x00, 0x01, 0x00, 0x18, /* move.w #1,24(a0): ioRefNum */
    0x70, 0x08,                         /* moveq #8,d0: PBGetFCBInfo */
    0xa2, 0x60,                         /* _HFSDispatch */
    0x21, 0xc0, 0x0a, 0x00,             /* move.l d0,$a00.w */
    0x22, 0x28, 0x00, 0x3a,             /* move.l 58(a0),d1 */
    0x21, 0xc1, 0x0a, 0x04,             /* move.l d1,$a04.w */
    0x4e, 0x5e, 0x4e, 0x75,             /* unlk a6 ; rts */
};

static void test_fcb_of_the_extension(void) {
    char root[PATH_MAX] = "/tmp/os999-extsupport-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    char path[PATH_MAX];
    snprintf(path, sizeof path, "%s/System Folder", root); CHECK(mkdir(path, 0755) == 0);
    snprintf(path, sizeof path, "%s/System Folder/Extensions", root); CHECK(mkdir(path, 0755) == 0);
    snprintf(path, sizeof path, "%s/System Folder/Extensions/Ext", root); CHECK(fx_write_text(path, "data fork") == 0);

    static MacRuntime rt;
    CHECK(host(&rt) == 0 && mac_files_root(&rt, root) == 0);
    /* without a file named, the extension's fork is nobody's file: no answer from the File Manager service */
    CHECK(run_code(&rt, NULL, FX_FCB, sizeof FX_FCB) == 0 && (int16_t)rd(&rt, 0xa00, 4) != 0);
    wr(&rt, 0xa00, 4, 0x55); wr(&rt, 0xa04, 4, 0x55);
    CHECK(run_code(&rt, "System Folder/Extensions/Ext", FX_FCB, sizeof FX_FCB) == 0 && rd(&rt, 0xa00, 4) == 0);
    CHECK(rd(&rt, 0xa04, 4) != 0x55 && rd(&rt, 0xa04, 4) != 2);        /* the parent is a directory below the root (ID 2), not the root */
    char old[64];
    mac_files_set_context_file(&rt, "x", old, sizeof old);             /* the context is put back after the run */
    CHECK(old[0] == 0);
    mac_runtime_destroy(&rt);
    snprintf(path, sizeof path, "%s/System Folder/Extensions/Ext", root); unlink(path);
    snprintf(path, sizeof path, "%s/System Folder/Extensions", root); rmdir(path);
    snprintf(path, sizeof path, "%s/System Folder", root); rmdir(path);
    rmdir(root);
}

/* An asynchronous call is refused until the runtime has run an extension, then it completes at once. */
static void test_async_files(void) {
    static MacRuntime rt;
    CHECK(host(&rt) == 0 && rt.file_async_now == 0);
    uint32_t pb = 0x7d0000;
    for (unsigned i = 0; i < 64; i += 4) wr(&rt, pb + i, 4, 0);
    wr(&rt, pb + 24, 2, 99);                                            /* a reference that is not open */
    char root[PATH_MAX] = "/tmp/os999-extasync-XXXXXX";
    CHECK(mkdtemp(root) != NULL && mac_files_root(&rt, root) == 0);
    mac_cpu_set(rt.cpu, MAC_A0, pb);
    CHECK(mac_file_service(&rt, 0xa411) == 1 && (int16_t)rd(&rt, pb + 16, 2) == -50);   /* refused, as before */
    CHECK(run_code(&rt, NULL, FX_OK, sizeof FX_OK) == 0 && rt.file_async_now == 1);
    mac_cpu_set(rt.cpu, MAC_A0, pb);
    CHECK(mac_file_service(&rt, 0xa411) == 1 && (int16_t)rd(&rt, pb + 16, 2) == -51);   /* carried out: the reference is bad */
    mac_runtime_destroy(&rt);
    rmdir(root);
}

/* The report says which handlers an INIT replaced and which Gestalt selectors it registered, also when it is then rolled back. */
static void test_report(void) {
    static MacRuntime rt;
    CHECK(host(&rt) == 0);
    uint8_t buf[1024];
    MacResourceFork fork;
    char err[96];
    MacInitReport rep;
    size_t size = fx_fork(buf, sizeof buf, FX_PATCH, sizeof FX_PATCH);
    CHECK(size && mac_resource_open(&fork, buf, size, err, sizeof err) == 0);
    CHECK(mac_init_run(&rt, &fork, 100000, &rep) == 0 && rep.count == 1);
    CHECK(rep.patched_count == 1 && rep.patched[0] == 0xa9a0 && rep.gestalt_count == 0);
    size = fx_fork(buf, sizeof buf, FX_GESTALT, sizeof FX_GESTALT);
    CHECK(size && mac_resource_open(&fork, buf, size, err, sizeof err) == 0);
    CHECK(mac_init_run(&rt, &fork, 100000, &rep) == 0 && rep.gestalt_count == 1 && rep.gestalt[0] == 0x74657374u && rep.patched_count == 0);
    size = fx_fork(buf, sizeof buf, FX_PATCH_PROTECTED, sizeof FX_PATCH_PROTECTED);
    CHECK(size && mac_resource_open(&fork, buf, size, err, sizeof err) == 0);
    uint32_t before = rt.trap_addresses[0x9a0];
    CHECK(mac_init_run(&rt, &fork, 100000, &rep) != 0 && rep.patched_count >= 1 && rep.patched[0] == 0xa9a0);   /* rolled back, but reported */
    CHECK(rt.trap_addresses[0x9a0] == before);
    mac_runtime_destroy(&rt);
}

int main(void) {
    test_report();
    test_munger();
    test_stack_space_and_low_memory();
    test_fcb_of_the_extension();
    test_async_files();
    if (!failures) puts("test_mac_ext_support: ok");
    return failures ? 1 : 0;
}
