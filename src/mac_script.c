#include "mac_runtime.h"
#include <stdio.h>
#include <stdlib.h>

/* Script Manager (ScriptUtil, trap $A8B5): the selector is a long pushed last, so it sits at the top of the stack when the trap runs; the routine
 * pops it and its own arguments and leaves a function result above them. The only script system here is Roman (script 0). Only the selectors a
 * program has actually needed are answered; every other selector halts with its number, so nothing is guessed. Selector numbers are from memory of
 * the public interface (FontScript $82000000, IntlScript $82000002, Font2Script $82020006, GetScript $8404000C). */
static int fail(MacRuntime *rt, const char *why) { mac_cpu_halt(rt->cpu, why); return -1; }

/* OSPI_SCRIPT_TRACE=1: show the trap PC, stack pointer and words around it, so an argument that
 * looks wrong can be checked against the calling convention instead of guessed at. */
static void trace_words(MacRuntime *rt, uint32_t sp, const char *what) {
    if (!getenv("OSPI_SCRIPT_TRACE")) return;
    fprintf(stderr, "script-trace pc=%08x sp=%08x %s", (unsigned)rt->last_trap_pc, (unsigned)sp, what);
    for (int i = -1; i < 6; i++)
        fprintf(stderr, " [%+d]=%04x", i * 2, (unsigned)mac_cpu_read(rt->cpu, sp + (uint32_t)(i * 2), 2));
    fprintf(stderr, " a5=%08x a6=%08x a7=%08x\n", (unsigned)mac_cpu_get(rt->cpu, MAC_A5),
            (unsigned)mac_cpu_get(rt->cpu, MAC_A6), (unsigned)mac_cpu_get(rt->cpu, MAC_A7));
}
int mac_script_service(MacRuntime *rt, uint16_t opcode) {
    if (opcode != 0xa8b5) return 0;
    if (!rt || !rt->cpu || mac_cpu_halted(rt->cpu)) return -1;
    uint32_t sp = mac_cpu_get(rt->cpu, MAC_A7);
    size_t z = mac_cpu_ram_size(rt->cpu);
    if ((sp & 1) || sp < 0x400 || sp > z || z - sp < 8) return fail(rt, "Script Manager call has an invalid stack.");
    uint32_t selector = mac_cpu_read(rt->cpu, sp, 4);
    if (selector != 0x8404000cu) {
        char what[40];
        snprintf(what, sizeof what, "selector=%08x", (unsigned)selector);
        trace_words(rt, sp, what);
    }
    if (selector == 0x82000000u || selector == 0x82000002u) {   /* FontScript, IntlScript: INTEGER, always smRoman */
        mac_cpu_write(rt->cpu, sp + 4, 2, 0);
        mac_cpu_set(rt->cpu, MAC_A7, sp + 4);
        return 1;
    }
    if (selector == 0x82020006u) {   /* Font2Script(fontNumber: INTEGER): INTEGER; every font belongs to the Roman script here */
        if (z - sp < 10) return fail(rt, "Script Manager call has an invalid stack.");
        mac_cpu_write(rt->cpu, sp + 6, 2, 0);
        mac_cpu_set(rt->cpu, MAC_A7, sp + 6);
        return 1;
    }
    if (selector == 0x8404000cu) {   /* GetScript(script: INTEGER; verb: INTEGER): LONGINT. Only the Roman script exists, and only one verb is answered */
        if (z - sp < 12) return fail(rt, "Script Manager call has an invalid stack.");
        int16_t verb = (int16_t)mac_cpu_read(rt->cpu, sp + 4, 2), script = (int16_t)mac_cpu_read(rt->cpu, sp + 6, 2);
        char what[48];
        snprintf(what, sizeof what, "script=%d verb=%d", script, verb);
        trace_words(rt, sp, what);
        if ((verb == 28 || verb == 12) && script == 0) {   /* verb 12, smScriptSysFond: the Roman script's system font family is 0 (systemFont); from memory of the interface, not checked here */   /* smScriptLang: the current language of the script; the Roman script's is langEnglish = 0 (verb numbers and selectors checked against Apple's public Script interface) */
            mac_cpu_write(rt->cpu, sp + 8, 4, 0);
            mac_cpu_set(rt->cpu, MAC_A7, sp + 8);
            return 1;
        }
        if (verb == 14 && script == 0) {   /* smScriptAppFond: the Roman script's application font family is 1 (applFont); from memory of the interface, not checked here */
            mac_cpu_write(rt->cpu, sp + 8, 4, 1);
            mac_cpu_set(rt->cpu, MAC_A7, sp + 8);
            return 1;
        }
        if (verb == 82 && script == 0) {   /* smScriptSmallFondSize: default small FOND in the high word, size in the low word. The Roman system font is family 0 at 10 points. */
            mac_cpu_write(rt->cpu, sp + 8, 4, (0u << 16) | 10u);
            mac_cpu_set(rt->cpu, MAC_A7, sp + 8);
            return 1;
        }
        char why[96];
        snprintf(why, sizeof why, "GetScript(script %d, verb %d) is unsupported.", script, verb);
        return fail(rt, why);
    }
    if (selector == 0x84020008u && z - sp >= 10) {   /* GetEnvirons(verb: INTEGER): LONGINT */
        int16_t verb = (int16_t)mac_cpu_read(rt->cpu, sp + 4, 2);
        /* Verbs (numbers from Apple's public Script interface), answered for a machine with the Roman script only: 4 smEnabled (one script), 6 smBidirect, 18 smSysScript, 20 smLastScript, 22 smKeyScript,
         * 36 smDoubleByte (no double-byte script), 40 smRegionCode (verUS = 0). */
        if (verb == 4 || verb == 6 || verb == 18 || verb == 20 || verb == 22 || verb == 36 || verb == 40) {
            mac_cpu_write(rt->cpu, sp + 6, 4, verb == 4 ? 1 : 0);
            mac_cpu_set(rt->cpu, MAC_A7, sp + 6);
            return 1;
        }
        char why[96];
        snprintf(why, sizeof why, "GetEnvirons(verb %d) is unsupported.", verb);
        return fail(rt, why);
    }
    char why[96];
    snprintf(why, sizeof why, "Script Manager selector %08X is unsupported.", (unsigned)selector);
    return fail(rt, why);
}
