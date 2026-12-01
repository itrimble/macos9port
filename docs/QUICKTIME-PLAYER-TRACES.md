# QuickTime Player in ospi-runtime: traces

The dated record of the attempt to get Apple's QuickTime Player (installed from the 68K QuickTime 4.0.3 installer) to open "Sample Movie" and play it
inside `ospi-runtime` (required demonstration C, Development contract of 4 November 2026). The installer's own record is `QUICKTIME-RUNTIME-TRACES.md`
(ten runs); this file starts where that one stopped. QuickTime is separately supplied guest software: it runs here as guest code from the user's volume
and is never bundled, committed or reimplemented from Apple code. Nothing below is copied from Apple text or code; it is what the programs do when run,
plus authored host services written from the public interface. Everything is headless (`ospi-runtime-probe`, scripted input, no window, no listening).

**Result in one paragraph.** Demo C was not reached and nothing played. The installed QuickTime extension now runs a long way as guest code (it reads
its own file, replaces five trap handlers, registers two Gestalt selectors and installs its own Component Manager), then stops inside a routine that
switches to a larger stack and jumps into a zeroed frame. `Gestalt('qtim')` and the `$AAAA` trap are therefore not installed, QuickTime Player halts
very early (GetScript verb 82, 233 ms guest time, before it draws), and there are no frames and no audio from it. No WAV exists; nobody has listened to anything.

## Step 0: an installed System Folder

Branch `qt/player-plays`, from `7d59246` (tip of `handoff/qt-installs-on-main`, Build 48). Specimen copied read-only with `scp -r` from the MBP volume into a
scratch directory: `QT_403_68k_Mac/` with `QuickTime Installer` (34,338 bytes, `.rsrc` 353,773) and `QuickTime Install Cache` (8,344,292 bytes, `.rsrc` 10,456).
The installer was rerun as in the tenth run: `ospi-runtime-probe --seconds 200 --disk <scratch copy> --saves <empty scratch dir>` with Continue clicked at
(510,385) at 2 s and (515,385) at 4, 6, 8 and 10 s. The probe ran 574,371,153 instructions to 200 s of guest time (about 7 s of wall time) and left the same tree
as the tenth run in the save overlay: `QuickTime™ Folder/` (QuickTime Player, Sample Movie, Sample Image, PictureViewer, Internet Config, Plugin, READ ME) and
`System Folder/` with `Extensions/QuickTime™` (data fork 432,504 bytes), `QuickTime™ Musical Instruments`, `Internet Config Extension`, `Sound Manager`,
`Sound Manager 68K`, a `QuickTime Extensions/` folder of nine 68k components, `Control Panels/QuickTime™ Settings`, `Preferences/QuickTime Preferences`.
I did not look at the completion window in this run (no frames were asked for); the file tree is the evidence. The overlay is the test System Folder for
everything below. None of it is committed; it lives in a scratch directory that is deleted at the end.

## Stage 1: loading the Extensions as a system does at startup

`src/ext_init.c`, `ext_runtime.c` and `ext_scan.c` already ran INITs (IDs 0 to 31, ascending, in Extensions-folder order, in a throwaway host and then in the
live runtime). They ran them blind: no volume behind the File Manager, the FSSpec calls answered `fnfErr` for every INIT, asynchronous File Manager calls
refused, no ROM, and only the handful of low-memory words the host fork needed. The QuickTime INIT asks about all of those. What changed:

| Piece | Where | What it does |
| --- | --- | --- |
| The extension's own file | `mac_init_run_file` (`src/mac_init.c`), `mac_files_set_context_file` (`src/mac_fcbinfo.c`) | While an INIT runs, `PBGetFCBInfo` on the application's resource file (reference 1) reports `System Folder/Extensions/<name>` and its parent directory, so an INIT that asks where it lives gets an answer. The previous context is put back afterwards. |
| Volume behind the INIT host | `src/ext_init.c` (`make_host`), `ExtList.root` | The throwaway host mounts the scanned volume read-only. `mac_fsspec_service` no longer answers `fnfErr` blindly when a volume is mounted (a host without a volume still does). |
| Boot order | `src/runtime_main.c`, `src/runtime_probe.c` | `ext_runtime_boot` runs after the volume and save overlay are mounted. The probe now loads extensions too (`OSPI_EXT_ROOT`), so a headless run can show them. |
| Async File Manager | `src/mac_files.c`, `MacRuntime.file_async_now` | A call with the async bit complete at once (`ioResult` is never 1; the completion routine is not run, the trace names it). Only for a runtime that has run extensions; every other program still gets `paramErr` as before (the `test_mac_files` contract is unchanged). |
| ROM identity | `src/mac_rom_identity.c` | See the next section. |
| Low memory | `src/mac_init.c` | When an INIT runs: `$28A` = -1 if unused (the "no globals yet" value QuickTime's own Component Manager tests for), `$CB2` (MMU32Bit) follows the CPU's real mode, `$6F4` (the cache-flush vector, which held the unimplemented-trap address) points at an RTS. |
| Patched OS traps keep A2 | `src/mac_services.c`, `MacRuntime.a2_stub` | QuickTime's `$A0A4` handler computes its target in A2 and its callers keep a loop cursor in A2. A real trap dispatcher keeps A2 across an OS trap; this runtime did not, and the loop ran off into code bytes. Once extensions are loaded, a patched OS trap is entered with a return stub that restores A2. |
| Calls INITs make | `src/mac_munger.c`, `src/mac_ext_support.c` | `Munger` (`$A9E0`) and `StackSpace` (`$A065`), written from the public interface (the result convention of Munger is the part I am least sure of). `GetScript` verbs 12 and 14 (Roman system and application font) in `mac_script.c`. |
| Report | `src/mac_init.c`, `src/ext_init.c` | `OSPI_EXT_REPORT=1` prints, per extension, the trap words whose handler changed and the Gestalt selectors registered, also for an extension that then failed. `OSPI_EXT_TRACE=1` traces the host run, `OSPI_PC_RING=1` prints the last 64 instruction addresses at a halt, `OSPI_EXT_DUMP=file` writes guest RAM where an INIT stopped. |

**Not done in Stage 1.** The scanner still reads only the top level of `System Folder/Extensions` (the QuickTime INIT finds its own `QuickTime Extensions`
folder itself, and I never got that far), and it does not load INIT resources from Control Panels (QuickTime Settings is a cdev). I did not change the load order.

### The ROM identity, and why it is a judgement call

The QuickTime extension reads `ROMBase` (`$2AE`), takes the ROM version word at `ROMBase+8`, looks it up in a table of five versions (`$0075`, `$0276`, `$0178`,
`$067C`, `$037A`) and, finding none, calls `SysError(99)`. For each known version the table lists six ROM-relative offsets of routines inside that ROM, which it
copies into a block of `jmp` slots. OS999 has no ROM and ships none. I publish an authored 128 KB zeroed block as ROMBase with the version word `$067C` and an RTS
at the six offsets the table lists for that version (read from the guest's own table in a RAM dump). Anything that calls those addresses returns at once and does
nothing. This gets past the check; it does not make the ROM routines exist, and whether the extension later needs them to do real work is not known. It is installed only
when an INIT runs and `$2AE` is zero, so a program with no extensions sees the same low memory as before.

### What the QuickTime™ INIT does (read from traces, in order)

1. Reads `SysEnvirons`, `$28E`, checks that `$A09F`, `$AB1D` and `$A1AD` are implemented traps (`GetTrapAddress` against the unimplemented address) and asks Gestalt for `'qtim'`
   (absent, -5551), `'sysa'`, `'bugx'`.
2. Loads `inst` resources through a small loader (`inst` -19064, `ptch` -19066 and -19064, `inst` -19101, `code` -19102). That code makes an FSSpec for its own file,
   opens the data fork (`FSpOpenDF`) and reads it with asynchronous `PBRead`s (102 `$A402` calls in the last trace), building a table of 85 segment records.
3. Runs a ROM-specific module: `NewGestalt('bugx')` if absent, `SetTrapAddress($A0B3)`, then the ROM version check above.
4. Checks Gestalt `'mach'` and `GetTrapAddress($A82A)`. It finds the Component Manager trap unimplemented, so it installs its own: `ptch` -19071 (plus the `qtcm` and
   `cdek` resources) is loaded, `$A82A` is pointed at it, its globals pointer lives in `$28A`, and `NewGestalt('cpnt')` registers it.
5. Installs a private trap `$A0A4` (an unassigned OS trap number) as a dispatcher for its own memory helpers (selectors 2 and 3 set and clear purge-style flag bits on a
   list of 85 handles).
6. Switches stacks: a routine at `$400A94` takes `StackSpace`, subtracts `$1400`, and if the frame it needs fits it carves the frame out of the stack, calls a loader (`$400C00`) and
   `jsr`s into it.

Report from `OSPI_EXT_REPORT=1`, scratch System Folder, this branch:

| Extension | INITs run | Handlers changed | Gestalt registered | Result |
| --- | --- | --- | --- | --- |
| Internet Config Extension | 0 | none | none | no startup INIT (a PowerPC `cfrg` extension) |
| QuickTime™ | 0 (stopped inside INIT 0) | `$A0A4` `$A0B3` `$A82A` `$A996` `$AAA2` | `'bugx'` `'cpnt'` | illegal instruction `007f` at `007fc27c` |
| QuickTime™ Musical Instruments | 0 | none | none | no startup INIT (a `dvb ` instrument file) |
| Sound Manager | 1 | none | none | ran, returned |
| Sound Manager 68K | 0 | none | none | no startup INIT (a `thng` file) |

`$AAAA` (the QuickTime dispatcher) and `'qtim'` are **not** among them. Both come from the part of the INIT that never ran.

## Stage 2: the Component Manager

I did not write a native one, and the reason is a finding, not a skip. On a system whose `$A82A` is unimplemented, QuickTime 4.0.3 (68K) **brings its own Component
Manager** as guest code and installs it itself (step 4 above); this runtime reports `$A82A` unimplemented, so the extension takes that path. Its dispatcher
reads the component instance from the argument frame, looks the instance up in a table of 32-byte records anchored at `$28A`, and jumps to the component's entry point:
that is the Component Manager, running as guest code, with `CallComponent` dispatch, instance storage and refcons included. A native OS999 one would only replace it, and
would have to answer the extension's own calls with the same selector numbers. A byte-pattern scan of the resource forks finds `A82A` call sequences with 147 distinct long-form selectors (`2F3C <size> <selector> 7000 A82A`) and 34 distinct `moveq #n,D0`
selectors in the extension, 49 and 21 in Player (the scan also catches non-Component-Manager uses of the trap). I could not source the public selector table here, so a native table would be guessed. A wrong guess breaks the guest's own calls.
Not tested: there is no synthetic-component test, because there is no native manager to test.

## Stage 3: `Gestalt('qtim')` and `$AAAA`

Not reached. The INIT stops before it installs either (the changed-handler list above). What I can say is that nothing in OS999 provides them: `qtim` is absent in the
Gestalt trace (`-5551`) and no OS999 service claims `$AAAA`, so when the INIT gets there it will be its own code that installs them.

## Stage 4: QuickTime Player

Probe: `OSPI_EXT_ROOT=<overlay> ospi-runtime-probe --saves <overlay copy> "QuickTime™ Folder/QuickTime Player.rsrc"`, 20 s requested.

| What | Result |
| --- | --- |
| Without extensions (the first try, before the Script Manager verbs) | halted at `GetScript(script 0, verb 12)` |
| After verbs 12 and 14 | halts at `GetScript(script 0, verb 82)`: 825,927 instructions, 233 ms of guest time, no frame drawn (no screen yet), no audio |
| With the extension set | the same halt: the extension's failure does not change it, because Player never gets to ask for QuickTime |

**Verb 82 is not a verb I know.** The numbering I use (2-byte steps from 0, smScriptLang 28) says the call is not a plain `GetScriptVariable`; I did not read Player's code
around it. I did not add a guess. The Open dialog, the `odoc` Apple event, frames at several times and the WAV were all not reached. Frames: none. WAV: none; there is no RMS and
no duration to report, and **nobody has listened to anything.**

## The next blocker

The stack-switching routine in the QuickTime INIT (step 6). With the changes above the INIT makes 239 trap calls in the host run (the last trace), takes `StackSpace`, carves a
432 KB frame (`$6C000`) out of the stack, calls the loader at `$400C00`, then `jsr (A0)` into an address inside that frame, which is still zeroes: it executes `ori.b #0,D0`
until it reaches `$7FC27C` and the CPU reports an illegal instruction. I read the routine and its caller but did not find what fills the frame, so I cannot say whether the
loader (`$400C00` reads records from the data fork with the asynchronous `PBRead`s) is returning short, whether `StackSpace` should be much smaller (the routine carves the frame
only when the answer says it fits), or whether a call inside the loader is wrong here. The most useful next step is to give the loader a PC-level watch (the ring buffer is
there) and to check `StackSpace` against what a real Mac returns for a 32-bit application heap of the same size.

## Containment

Everything the runs wrote is in scratch directories under the session scratchpad (the installer's `--disk` copy, `--saves` overlays, frames, logs): the specimen was read with
`scp -r` and the live OS Pi volume was never opened for writing. Nothing from the QuickTime specimen is in the repository (`git status` shows source, tests and this file only).
The 55 files in `~/os999-guest-software/from-mbp-20261111/` were hashed after the runs (`shasum -a 1`, 55 lines) and none is newer than the start of the session; I did not hash
them before, because the first hashing command failed on a quoting error and I did not repeat it until after the probes. The save overlays for those runs were scratch directories.

## MI1 and MI2

Monkey Island and Monkey Island 2 (`LeChuck's Revenge`) were probed for 12 s with the same flags on `7d59246` (built from `git archive` in a scratch directory) and on this
branch: 32,611,248 and 37,422,033 instructions in both, and all ten frames (0, 3, 6, 9 and 12 s, both games) byte-identical (`cmp`). Their volume has no System Folder, so no extension code ran
for them (`OSPI_EXT_ROOT` unset). Every change that could touch them is gated on an INIT having run (the low-memory words, the async File Manager, the A2 stub, the ROM identity).

## Tests

`tests/test_mac_ext_support.c` (target `test-qt`, in `make test` through `config/qt-tests.mk`): Munger (search and replace, grow, delete, insert, to-the-end, not found, bad offset,
bad handle), StackSpace, the low-memory words and the ROM identity after an INIT run (version word, zeroed block, RTS at the six offsets, installed once), the extension's own
file through `PBGetFCBInfo` (no answer without a file name, an answer and a parent directory with one, the context restored), async File Manager calls (refused before an INIT ran, carried out
after), and the report (handlers and Gestalt, also for a rolled-back extension). `tests/test_mac_script.c` gained the two font verbs. `test_ext_init`, `test_mac_files` and
`test_mac_fsspec` still pass unchanged.

## Not verified

Headless probe only; no window, no real mouse, no Player frame, no audio. The Munger result convention, the `StackSpace` definition, the font verbs, the ROM identity's usefulness, the
A2 behaviour of a real trap dispatcher and the meaning of QuickTime's private `$A0A4` selectors are my reading of the interface and of traces, not checked against a real system.
The claim that the extension installs its own Component Manager is from the trace and a RAM dump (a `GetTrapAddress` comparison, a `SetTrapAddress($A82A)`, `NewGestalt('cpnt')`, a
dispatcher that reads `$28A`), not from documentation. The selector counts are from a byte-pattern scan of the resource forks and include non-Component-Manager uses of `$A82A`.
Three WIP commits in this branch (`dd78e46`, `1bf521e`, `d7505e9`) were made by a recovery process while I worked; they contain partial versions of work later redone and committed here.

## 30 November 2026 — loader watch, StackSpace audit, GetScript verb 82

Branch `quicktime/loader-watch-20261130`, based on Build 56. Three diagnostic paths were added,
each behind an environment flag and off by default; they change no guest-visible state.

| Flag | Where | What it prints |
| --- | --- | --- |
| `OSPI_PC_WATCH=LO[-HI\|+SIZE]` | `src/mac_cpu.c` | Entry and leave events for one address range in a 128-event ring, printed with the existing PC ring when the CPU halts. Default range `LO+0x1000`. |
| `OSPI_STACK_TRACE=1` | `src/mac_ext_support.c` | Every `StackSpace` call: PC, SP, ApplLimit, result, A5, stack base, D1, D2, A0. |
| `OSPI_SCRIPT_TRACE=1` | `src/mac_script.c` | Every Script Manager call: trap PC, SP, selector, script/verb, six stack words, A5/A6/A7. |

The installed System Folder was rebuilt from the QuickTime 4.0.3 installer in a scratch volume:
`ospi-runtime-probe --seconds 200 --disk <scratch>/QT_403_68k_Mac --saves <scratch>/saves --script clicks`
with Continue at (510,385) at 2 s and (515,385) at 4, 6, 8 and 10 s. Player was then run with
`OSPI_EXT_ROOT=<scratch>/saves` and optional `OSPI_EXT_DUMP` for an INIT-time RAM dump. Everything is
headless and inside `/tmp`; the live OS Pi volume was read, not written.

**Loader watch.** `OSPI_PC_WATCH=400c00` recorded 48 entry/leave events and 10,758 instructions inside
`$400C00-$401C00`. The loader is entered and returns; the last events are `in $400E34 sp=$007FF8CC`,
`out $400A70 sp=$007FF94A`. The stack-switch routine then runs `jsr (A0)` at `$400AEA`; the PC ring at
the halt is `$7FC180,$7FC184,...$7FC27C`, incrementing by four through data. The INIT-time dump at
`$7FC180` is zero for about `$30` bytes, then holds `CTransparentView` and pointers such as `$004345F0`.
So the jump lands at the base of a data table, not at code. The `jsr` site computes
`A0 = frame_base + 4 + offset[D6]`; a zero slot at that index is consistent with this target. The loader
returned `D0 = 0` (the `tst.l D0` at `$400ADA` did not take the error branch), so a successful return and
the unfilled slot disagree. Tracing which record the loader reads for that slot is the next step.

**StackSpace audit.** The two calls in this run:

```
stack-space pc=00400a94 sp=007ff92e applLimit=00700000 result=000ff92e d1=0000176c d2=00050040
stack-space pc=00400a94 sp=007fe170 applLimit=00700000 result=000fe170 d1=00001e40 d2=00070041
```

Available after the routine's `subi.l #$1400` is `$0FE52E` and `$0FE170`; the requested frames are
`$176C` (5,996 bytes) and `$1E40` (7,744 bytes). Both fit with more than one megabyte spare. The geometry
is an 8 MiB partition: A5 `$800000`, CurStackBase `$7FFF00`, ApplLimit `$700000`; a real 32-bit Mac with
the same partition and heap top would return about 1 MiB here too. This audit does not support the
StackSpace answer as the cause. It also does not reproduce the earlier "432 KB (`$6C000`) frame": the two
requests in this run are 6-8 KB, so that number needs re-measuring before it is used.

**GetScript(script 0, verb 82).** Player calls it from `$410A68`; the disassembly shows the result split
into two words:

```
00410a5e  3f3c 0052          move.w  #$52,-(A7)      ; verb 82
00410a62  2f3c 8404 000c     move.l  #$8404000C,-(A7)
00410a68  a8b5               trap    #$A8B5
00410a6a  201f               move.l  (A7)+,D0
00410a70  4240               clr.w   D0
00410a72  4840               swap    D0
00410a74  3540 0008          move.w  D0,($8,A2)      ; high word
00410a78  2003               move.l  D3,D0
00410a7a  0280 0000 ffff     andi.l  #$FFFF,D0
00410a80  3540 000a          move.w  D0,($a,A2)      ; low word
```

In the public Script.h, 82 is `smScriptSmallFondSize`: "default small FOND (hi) & size (lo)". The expected
long is a packed font family in the high word and point size in the low word, which is exactly the split
Player stores at `A2+8` and `A2+$A`. The runtime still halts on this selector; support was not added here
because the INIT fails first. When the INIT passes, returning a Roman small FOND/size pair (for example
the system family and 10-point size, matching the runtime's authored font model) is the change to make.

**Not verified.** No window, no real mouse, no Player frame, no audio; the INIT still fails and Player still
halts at verb 82. Focused tests `test_mac_cpu`, `test_mac_script` and `test_mac_ext_support` pass; the full
suite and a gate were not run for this branch.
