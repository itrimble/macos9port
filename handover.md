# Integration pickup — current progress (1 December 2026)

This section supersedes the historical 5–7 November records below. Read
[docs/OS999-MASTER-TRACKER.md](docs/OS999-MASTER-TRACKER.md) for the candidate,
receipt and watcher state; do not run old PIDs or rebuild a live bundle.

## Baseline and gate

- `main` is Build 107 (`1c13fcc`), 448-file receipt, pushed to origin.
- Key Caps landed as Build 94 (`576db0a`); the handover update was Build 95
  (`73aef53`); PDF page navigation was Build 96 (`581703e`); plain-text
  SimpleText was Build 97 (`60aaaec`); the SDK cache-key fix was Build 98
  (`3b87a0e`); System Profiler was Build 100 (`6ddd6bf`), its paint fix Build
  102 (`96a8c34`), the read-only Activity Monitor Build 103, and the
  read-only Disk Utility Build 105, and the minimal Script Editor Build 107.
- The MBP has been heavily loaded by unrelated processes at times (live Build
  54 `ospi`, Escape from Butcher Bay and EternalDarkness). Gate stages have
  ranged from 56s to 4435s; do not treat host-contended times as regressions.
  Build 107's desktop took 540s.
- Never edit the gate checkout. Work in an isolated worktree and queue with
  `scripts/integration-watch.py`; push `main` only after the receipt scan.

## Landed since Build 58

Desktop: Date & Time, Control Strip, Sherlock 999, File Exchange, PictureViewer
(PNG/JPEG/GIF/WebP and multi-page PDF), real image decoding, HEVC/VP9-in-MP4
movie fixtures, Command/Option remapping, Calculator, Stickies (one persistent
note), Key Caps, System Profiler, Activity Monitor, Disk Utility, and
plain-text SimpleText.
SimpleText creates a numbered document in Documents and opens it in the notes
editor; styled runs and inline images are not implemented. System Profiler,
Activity Monitor and Disk Utility are read-only host reports; Disk Utility
has no mount, eject or quota actions. Script Editor runs only the documented
OS999 statements, not shell commands or external AppleScript. The gate cache key no longer
walks every SDK header. Manual acceptance boxes remain unchecked: QuickTime
visual/audio, YouTube-in-desktop, Thurrott.com, HiDPI, F07.

QuickTime 4.0.3 probe chain now: `$82D3/$82D4` startup probes handled (84),
`gestalt('qtim')` reports `0x04030000` (87), 68K `$A829/$A82A/$A832` device
getters (88), private `$02D4` registration returns `unimpErr` and `$02E2`
reports not registered (90). Player then halts at Component Manager `$AAA3`
(PC `$42C4D4`). No frame or audio; registration and component dispatch are not
faked.

## Next

1. `$AAA3` is `GetComponentInstanceError(ComponentInstance): OSErr` (D0 result, A0 instance);
   no handler is implemented without a guest fixture. Investigate it legitimately, or continue the app
   roadmap (styled text and inline images remain the largest Wave 1 gap).
2. Keep manual GUI/audio/HiDPI checks for Ian in a real window; never infer
   them from headless gates.

---

# Integration pickup — 7 November 2026

Read [the master tracker](docs/OS999-MASTER-TRACKER.md) for the current candidate,
validation and watcher state. The records below are retained evidence from
5–6 November. Their PIDs, app paths and suggested next steps are historical;
they do not authorize restarting an old goal or replacing a live bundle.

# Historical documentation checkpoint — 6 November 2026

This header supersedes the current-state and next-action claims in the older
handover below. Those sections remain a historical record, including their
process IDs, permissions, artifacts, and incomplete GUI attempts.

- Read [the cross-worktree status](docs/PROJECT-STATUS-2026-11-06.md) first.
  `main` is not the complete product: `../macos9port-v1.1` combines browser,
  storage, sound, terminal, movie, mobile, and desktop development.
- Ian confirms Monkey Island screens opened, clicks worked, and sound played.
  Do not revert that evidence to "only launched" because automated interaction
  failed in an older session. Sustained play and save/reload remain unverified.
- Older MI1 telemetry recorded 60 FPS median / 52.5 minimum and audio underruns.
  It does not establish performance of the latest artifact. New deterministic
  and real-time bridge probes are being developed in the dirty main checkout;
  `.ralph/progress.md` records the owning session's work and limitations.
- This documentation session performs no builds, game execution, recordings,
  or GUI automation. Earlier instructions below to resume a timed goal or use
  CUA are historical, not renewed authorization from this documentation task.
- Preserve running apps, original volumes, saves, locked worktrees, and dirty
  files. Re-discover process and branch state before acting; do not reuse old
  PIDs. Do not rebuild a live bundle in place.
- During the audit, release/1.1 merged the browser keyboard-focus fix and host
  networking (`e66a061`). Next review: compare the separate browser-security
  worktree with that release; wire storage into installation
  and guest writes; bind subsequent validation to exact integrated revisions.
  These are follow-up tasks, not changes performed by this documentation audit.

# Historical integration checkpoint — 5 November 2026, evening

This section supersedes the live-state and next-step claims below.
Ian authorized integration loops, sub-agents, local commits and launching major
builds for feedback. No push is authorized. Theme handoff code is missing:
local bundle tip is 1c1b1b9, while the theme handoff requires f876cdb.
All delivered asset files are committed locally at 1236aef.

The integrated source includes prior startup/SIT/embedded-runtime work plus
icon loading, host sound preferences, startup cleanup/shortcuts, bridge pacing,
and bounded shared-lock recovery. The complete local test/build and host-sound
suite passed for R2; its separately packaged bundle passed strict verification.
Use build/OS999 Integration R2.app; do not overwrite any live app bundle.
Source hashes/artifact receipts are in build/integration-20261105/evidence.
The copied test-volume path is in test-volume-r2.txt in that folder.

Old live processes and saves were preserved. The original MI1 logo stall is
not diagnosed: guest frames stayed identical despite CPU progress. Fresh runs
of the exact binary progressed with real and dummy audio. Bridge pacing fixes
confirmed CPU waste, not a proven game-state defect. Await Ian's actual test
feedback; wallpaper selection, themes, native HiDPI and sustained audio remain
open. See docs/DEVELOPMENT-CHECKLIST.md V01–V06 and the end of runtime Part 3.

---

# OS999 session handover — 5 November 2026

## User's correction and current objective

The live game run Ian was describing uses an **old OS build**. He clarified that
the newer OS build was created outside the active goal. Do not keep diagnosing
the old desktop as though it represented the current OS. Continue the active
one-hour goal: run an implementation and validation loop toward playing the
selected classic Mac games in OS999's own clean-room runtime, prioritize games,
preserve saves and unrelated edits, and report evidence precisely. The goal is
still active.

Ian explicitly authorized controlling the game, recording audio, and using
computer-use tools. The restart should continue the working gameplay loop:
launch a fresh game under the correct OS build, observe and measure it, compare
the result with Ian's listening/visual feedback, make one bounded fix, rebuild,
and repeat on a fresh run. Do not substitute host-only probes or an old process
for live acceptance.

## What was researched and completed in this session

- Read `CLAUDE.md`, `docs/DEVELOPMENT-CHECKLIST.md`, and the latest runtime-loop
  notes. The checklist confirms the clean-room independent runtime is the goal;
  a screenshot or successful build is not gameplay acceptance.
- Identified the old live session: OS desktop PID **41604** (`build/ospi`) and
  Monkey Island runtime PID **15887**, launched with
  `/private/tmp/ospi-embedded-volume.tDTEiY/Applications/Monkey Island/Monkey Island.rsrc`.
  It remains untouched and should not be terminated during pickup.
- Identified the newer OS candidate as
  `build/OS999 Stylized.app`. Its main executable SHA-256 is
  `b1b3c65fc0dc68d480035e2fb5a71037658b62e194f6fcc655c757bc1b109375`;
  its runtime SHA-256 is
  `758ea414566f009ace191e292ee8786f9823eb616fccbdc3bd4e5734b5268de4`, matching
  the current `build/ospi-runtime`. This is newer than the old standalone
  `build/ospi` (SHA-256
  `e41553c398097ab1d07c04f427095fda9b01e2d2806e2554c579caa3358f6d1f`). The
  bundle/runtime version is verified by binary identity; its build provenance
  outside the active goal has not yet been established.
- Launched the newer OS as a separate instance, PID **24482**, window **21077**,
  with `--volume /tmp/ospi-newer-os-volume`. That volume is a 4.9 MB copy of the
  old session's test volume, so the two desktops are isolated. A screenshot
  confirmed the OS999 Stylized desktop and its `OS999 HD` disk.
- Opened the copied volume's `Applications` folder. The Monkey Island folder is
  visible, but the game has **not** yet been opened under the newer OS. Pixel
  clicks/double-clicks did not visibly select that folder; continue from a
  fresh window-state read and resolve input through the live UI. No latest-build
  game playback or audio capture has been verified yet.
- No files were committed. The worktree already contains extensive unrelated
  dirty changes and untracked assets; preserve them.

## Current live state to preserve

| Process | State | Volume |
|---|---|---|
| PID 41604, `build/ospi` | Old OS desktop; leave running | `/tmp/ospi-embedded-volume.tDTEiY` |
| PID 15887, `build/ospi-runtime` | Old live Monkey Island game; leave running | Same old volume |
| PID 24482, `build/OS999 Stylized.app/.../ospi` | New OS desktop; continue here | `/tmp/ospi-newer-os-volume` |

CUA Driver session label used: `os999-latest-game-test`. Re-discover windows
and bounds before clicking; the OS desktop is a custom-drawn SDL surface and its
Accessibility tree does not expose Finder icons. The current latest-OS window
is 21077, with the Applications folder open. Verify process state first.

## The previous measurement loop and its limits

The earlier MI1 callback-ring run in
`docs/RUNTIME-LOOP-2026-11-04-PART2.md` produced a useful repeatable loop. Over
245 intervals after the first 20 seconds, producer/callback medians were
48,091/48,063 frames per second; presentation median was 60 FPS and the minimum
was 52.5. It also logged 4,096 underrun frames across six intervals (about
85 ms), plus 131 clipped samples. Ian heard the SCUMM Bar music doubled for
about 20 seconds, then mostly alright before returning to normal. That listening
report was not a loopback recording, and those telemetry figures belong to an
older runtime artifact. They are a comparison baseline only, not evidence about
PID 24482 or the latest OS build.

`docs/RUNTIME-LOOP-2026-11-04-PART3.md` records recent UI/launcher work and the
embedded guest-window bridge. The bridge was unit-tested, but prior GUI attempts
did not prove a Finder-launched game, routed game input, or window containment.
That makes the current newer-OS MI1 launch a useful next end-to-end check.

## Next steps

1. Re-read `CLAUDE.md` and `docs/DEVELOPMENT-CHECKLIST.md`; check the active goal
   and confirm PIDs 41604, 15887, and 24482 still exist. Leave the old run and
   its volume alone.
2. In PID 24482, open `Applications/Monkey Island/Monkey Island` from the
   custom desktop. Verify the resulting child command line uses the
   `OS999 Stylized.app` bundled runtime and the copied volume before assessing
   gameplay.
3. Capture an initial screenshot and start an authorized audio recording for
   the fresh run. Enable/read runtime performance and audio telemetry where
   available. Measure presented FPS and frame pacing; do not call the guest
   clock or old `mixed-fps` counter FPS.
4. Exercise the same reproducible MI1 scenes that exposed duplicated opening
   notes and SCUMM Bar ticking/music dropout. Keep Ian's live listening feedback
   separate from PCM/loopback measurements and runtime counters. Record the
   scene, elapsed host time, audio, FPS, frame-time percentiles, CPU/GPU path,
   and any stalls.
5. If the failure reproduces, inspect that exact fresh-run trace, make one
   focused change, run the relevant requested checks, rebuild the OS app, and
   repeat on a new isolated volume. Do not claim an improvement without both
   measured and listening evidence where applicable.
6. After MI1, resume LeChuck's Revenge and the other checklist targets. Keep
   browser, networking, QuickTime, packaging, and theme work behind game
   execution during the active goal.
7. Update `docs/DEVELOPMENT-CHECKLIST.md` and the runtime-loop evidence with
   exact source state, host/tool versions, artifact hashes, results, limitations,
   and the next checkpoint. Do not commit unless Ian asks.

## Working tree and build notes

The source tree has many existing modifications and untracked files. The last
known local suite passed before this handover; no tests were run in this session.
`build/ospi-runtime` and the bundled OS999 runtime currently have identical
SHA-256 hashes. Do not rebuild an app bundle in place while an instance from
that bundle is running. The root `handover.md` is new and was explicitly
requested by Ian.

## Runtime probe session — 6 November 2026, afternoon

Local commits 408ec70, 751d7b7, 2ef0ef9 (no push). Read
[docs/RUNTIME-LOOP-2026-11-06.md](docs/RUNTIME-LOOP-2026-11-06.md) and
`.ralph/state.md` first. The real-time runtime starved VBL/Time Manager tasks
(cutscenes at half speed); fixed and regression-tested. New tools:
`make probe` builds `ospi-runtime-probe` (deterministic headless, scripted
input, WAV, frames, `--trace`, `--dump-ram`), `ospi-bridge-probe` (real-time
bridge driver) and `ospi-dasm`. MI1 reaches the SCUMM Bar and MI2 reaches
free play headlessly; bridge runs show 0 underruns and 60 fps presentation.
`build/ospi --open REL` opens a volume item at launch for test bundles.
Ian still has to listen to the fixed build; the 5 November ticking was not
reproduced on this build. release/1.1 has the same `mac_runtime.c` bug.
