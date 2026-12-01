# Media Center 0.8 (m80b, fix round 1 on m80a) -- one source tree, two builds: "0.8 G4" and "0.8 G3" (host-proved only)

Base: Media Center 0.7b (m70j, md5 c575ca6e...). Nothing here has run on a Mac. C89, no AltiVec in either
app, NO GPU / vendor code (no ATI, OpenGL, DrawSprocket, RAVE, overlay): only QuickDraw `HasDepth`/`SetDepth`.
Decoder untouched.

## What differs between the builds (and what does not)
| | G4 build `MC_VARIANT_G3=0` | G3 build `MC_VARIANT_G3=1` |
|---|---|---|
| name / version | "Media Center 0.8 G4", About + LCD "0.8 G4", UA `ClassicMediaCenter/0.8` | "Media Center 0.8 G3", "0.8 G3" |
| G3 CPU rules (mc_set_cpu, budget, lighter file, stream-vs-download) | when the CPU is a G3: 0.6.1 behaviour, unchanged | same |
| on the other CPU | on a G3: ONE honest hint on the LCD detail line ("This is the G4 build; the G3 build plays better on this Mac."), remembered as `g4_hint=shown` in "Media Center Prefs"; no alert | on a G4: runs normally, About + LCD say "0.8 G3 (G3 build on a G4)" |
| Thousands of colours while playing | offered, default OFF | offered, default ON |
| smooth-first renditions | only if the CPU is a G3 (pref "smooth", default) | always (pref "smooth", default); "Sharp Renditions First" turns it off |
| Options menu | one item (depth) on a G4; all items on a G3 | all items |
Honest differences from 0.7b in the G4 build (unavoidable for "name, version, CPU check"): the new **Options** menu, the LCD
detail line "Classic Media Center 0.8 G4" at launch, the About text, the UA version. Everything else, and every host result with
`MC_VARIANT_G3=0`, is 0.7b's (see REPORT_A.md for the diffs).

CPU check: `Gestalt('ppcf')` bit 4 (`gestaltPowerPCHasVectorInstructions`) = AltiVec (`HasAltiVec`, `mcv_altivec_from_ppcf`);
"a G3" stays `IsG3` ('cput' 0x0108/0x0120, as 0.6.1). Table (host-tested, `mcv_note`): G3 build + AltiVec -> "G3 build on a G4";
G4 build + G3 + no AltiVec -> the hint; everything else -> nothing.

## How the variant reaches the sources (no prefix file)
`mc_variant.h` (macros only) is #included by `MediaCenter.c` (first) and `mc_opts.c`. It takes `MC_VARIANT_G3` from the compiler line
if given (host proofs: `-DMC_VARIANT_G3=0|1`), else under CodeWarrior (`__MWERKS__`) from `#include "mc_target.h"`, a 2-line file that
exists twice: `MC08 target G4/mc_target.h` and `MC08 target G3/mc_target.h` (siblings of the project folder, see Fix round 1 item 3) -- never inside the project folder.
Each target lists only ITS folder in Access Paths (non-recursive), so the same `#include` finds a different file per target. Chosen over a CW "Prefix File"
because the 0.6 project died with "illegal precompiled header version" when a prefix file was set, and I cannot be certain from here that a plain
.h in that field is safe; an include path is certain. A target with the wrong or no folder fails loudly ("mc_target.h not found"); it never guesses.

## CodeWarrior steps (Pro 8.3), in the EXISTING 0.7b project
The guest copy is flat (`send_08.sh` = `send_06.sh` + the new files). Make the two variant folders by hand, once.
1. Finder: NEXT TO (not inside) the project folder `Macintosh HD:mc04:MediaCenter:` create two folders `MC08 target G4` and `MC08 target G3`
   (so `Macintosh HD:mc04:MC08 target G4:` ...). Copy in each the file `mc_target.h` from the tree (`MC08 target G4/mc_target.h`,
   `MC08 target G3/mc_target.h`; TEXT files, 3 macros each: MC_VARIANT_G3, MC_TARGET_NAME, MC_TARGET_ID). Do NOT put either folder inside the project folder: `{Project}`
   is searched recursively and would find both.
2. Add the new sources (`Add Files`, then tick BOTH targets in the dialog): `mc_opts.c`, `mc_depth.c`, `mc_depth_mac.c`. Headers `mc_variant.h`,
   `mc_opts.h`, `mc_depth.h`, `mc_depth_mac.h` just have to sit in the project folder.
3. Project window, Targets tab: rename the existing target to **Media Center 0.8 G4**. Target Settings (Edit > "Media Center 0.8 G4" Settings):
   - Target > Target Settings: Target Name `Media Center 0.8 G4`.
   - Target > PPC Target: File Name **`Media Center 0.8 G4`** (this is the application's name). Creator/type/SIZE unchanged.
   - Target > Access Paths: User Paths = the project folder (as now) PLUS the folder `MC08 target G4` added with "Add..." (absolute/`{Project}../MC08 target G4:`
     style, whichever the dialog gives), and **UNTICK the recursive-search box ("Search folders recursively", the little folder icon column) on THAT line**. Check
     that no other user path (e.g. `{Project}`) is recursive and can reach `MC08 target G3`. Always Search User Paths on, as now.
4. Create the second target: Targets tab > Project > Create Target... name **Media Center 0.8 G3**, "Clone existing target" = the G4 one.
   Then Edit > "Media Center 0.8 G3" Settings: Target Settings name `Media Center 0.8 G3`; PPC Target > File Name **`Media Center 0.8 G3`**;
   Access Paths: remove the `MC08 target G4` line, add `MC08 target G3` (again NON-recursive).
   PPC Processor panel: if it offers a Processor / scheduling pop-up, choose 750 (G3) for THIS target only; leave the G4 target as it is (generic).
   The ONLY difference between the two targets is that access path (and the name/file name/optional scheduling).
5. File list per target (both targets identical): everything the 0.7b project already holds (MediaCenter.c, H264Stream.c, mc_core.c, mc_fetch.c,
   mc_stream.c, mc_proxy_ot.c, mc_notify.c, mc_proxy.c, https_client.c, mc_ui.c, mc_layout.c, mc_skin.c, mc_demo.c, mc_provider.c, mc_prov_ia.c,
   mc_prov_pt.c, mc_prov_yt.c, mc_prov_iac.c, mc_prov_nasa.c, the TLS/BearSSL files, the font resource) + the three new .c files of step 2.
6. Make each target separately (clean "Remove Binaries" between if the IDE reuses objects: the macro changes `MediaCenter.c` and `mc_opts.c`
   only, but a target switch must recompile them). Two apps result. Sanity check without running anything: the Say line at the top of
   "Media Center Log" says `Build 0.8 G3, target file G3, AltiVec ...` / `Build 0.8 G4, target file G4, ...`: the second word is the MC_TARGET_NAME of the mc_target.h that target really found (a wrong or shared file shows there; `mc_variant.h` also #errors if MC_VARIANT_G3 and MC_TARGET_ID disagree or either is missing).
Both apps may sit in one folder; they then share "Media Center Prefs" (same keys; since fix round 1 the three option lines are ALWAYS written explicitly, so neither build erases the other's choice).
Fallback if the access-path trick misbehaves: put `#define MC_VARIANT_G3 1` as the first line of a copy of `mc_variant.h` used only by the G3 target.

## Screen depth ("Thousands of colours while playing"): what "playing" means
Media Center does not play anything: it hands a reference movie (streaming; `proxy_opened`) or the downloaded file (Finder open) to QuickTime
Player. So, in `mc_depth.h` terms: PLAY = handed over; CLOSE = `mcs_streaming()` went 1 -> 0 (Stop, QuickTime closed the movie, server ended; a
downloaded film cannot be watched, so it is assumed finished at the next resume = the user is back); STOP = Stop button; QUIT = exit; SUSPEND /
RESUME = osEvt. Pure state machine `mcd_event` (host-tested, every transition incl. quit-while-suspended, double play, 2000 random walks:
only ever 16 or the saved depth). Toolbox layer: `mc_depth_mac.c` (`HasDepth`, `SetDepth(gd, 16, 1<<gdDevType, colour flag)`, `TestDeviceAttribute`):
the device under Media Center's window (centre of the window), else the main device; if deeper than 16 and `HasDepth(16)`; the old depth is
remembered; resolution never touched; 256 colours is never deepened. LCD: "Thousands of colours while playing" is appended to the streaming
detail line (`mcu_set_hint`), or shown as the detail line for a download.
**Superseded by fix round 1 (below):** the suspend event decides nothing any more; a background poll does.
Unattended hook runs ("Media Center Query") never change the screen.

## Rendition order (`mc_set_smooth`, pure C, host-tested on the existing fixtures)
Smooth-first is active iff pref "smooth" (default) AND the G3 build (fix round 1: the G4 build never reorders, even on a G3 CPU = 0.7b/0.6.1). Off = every order exactly 0.7b's.
- Internet Archive (+ Archive Collections): `512Kb MPEG4`, then H.264 smallest picture first (unknown size last), then plain `MPEG4`, then `h.264 IA`
  (High profile) last (`mc_meta_smooth_order`; the file LIST is untouched; MC_MAXCAND 8 as before).
- NASA: `~small`, `~mobile`, `~medium`, other .mp4, `~large`, `~orig.mp4`, the .mov master, `~preview` last. Never ~orig / ~large first.
- PeerTube, YouTube: lowest resolution first.
- YouTube itag 18 (640x360) on a G3 CPU stays offered and streamed, carries "may stutter" (list note set at item end; a "too heavy" verdict is capped to
  "may stutter" for YouTube in `mcf_play_file`). Owner's decision, as asked. The `MC_G3_*` constants are UNCHANGED (comment in mc_core.h: C3 retune pending).

## Prefs lines (`Media Center Prefs`, CR line ends; depth16/order/decoder_skip ALWAYS written since fix round 1, g4_hint only when shown)
`depth16=on|off`, `order=smooth|sharp`, `decoder_skip=auto|never`, `g4_hint=shown`, after the 0.7 `source=` / `sub=` lines (which are read as before).
Options menu (check marks, no dialogs; same Menus calls as the Source menu): Thousands of Colours While Playing; [G3 build / G3 CPU:] Smooth / Sharp
Renditions First; Decoder Frame Skip: Auto / Never. **decoder_skip is only stored.** Planned reader (not built; decoder untouched): Media Center mirrors the
value into a one-line file `H264 Decoder Prefs` (`skip=auto` / `skip=never`, CR) in the Preferences folder, which the decoder reads when a movie opens; absent = auto.

## New / changed files
New: `mc_variant.h`, `../MC08 target G3/mc_target.h`, `../MC08 target G4/mc_target.h`, `mc_opts.c/.h`, `mc_depth.c/.h`, `mc_depth_mac.c/.h` (Mac only), `test08/` (3 files),
`tools/depthswitch/` (DepthSwitch.c + notes), `guest/send_08.sh`, `tls18/host/syntax_mc08.sh`, `run_all_08.sh`.
Changed: `MediaCenter.c`, `mc_core.c/.h` (mc_set_smooth, mc_meta_smooth_order, C3 comment), `mc_prov_ia.c/iac.c/nasa.c/pt.c/yt.c`, `mc_provider.h`,
`mc_fetch.c` (YouTube cap), `mc_ui.c/.h` (mcu_set_hint), `tls18/host/syntax_mc06.sh` (passes the variant), `macstub06/mc06_syntax.h` (prototypes).

## Host proof (run_all_08.sh, `MC_VARIANT_G3=0` and `=1`)
Steps 1-9 are run_all_06.sh unchanged; 10 = test08 (153 checks x 2 variants, x86-64 ASan+UBSan and qemu-ppc, + 7 LCD-hint checks); 11 = `syntax_mc08.sh`.
Container limits: no 32-bit libc headers, so step 4's `-m32` syntax check stops at stdint.h and prints "0 errors" vacuously (also for 0.7b);
`syntax_mc08.sh` drops -m32 and really compiles MediaCenter.c (both variants), mc_depth_mac.c, DepthSwitch.c: 0 errors, 0 warnings. The whole-app
streaming e2e steps (5-9 e2e halves) need a 32-bit host build and fail identically on the untouched 0.7b here; `mc05_host` still BUILDS from the new
tree (`ARCHFLAGS= sh tls18/host/build_mc05.sh asan`).

## NEEDS-GUEST (nothing below has run)
1. The two targets build, the access-path trick picks the right `mc_target.h`; names/About/LCD show 0.8 G4 / 0.8 G3; Gestalt 'ppcf' bit 4 on a Pismo (no) and a G4 (yes).
2. `HasDepth`/`SetDepth` on the Pismo's panel (and on the Mac mini G4 / VM); the redraw after it (`DepthRedraw` = InvalRect); `GetDeviceList` walk and
   `TestDeviceAttribute(screenDevice/screenActive)`; that the skin window survives a depth change; the grey-device flag.
3. Whether `GetFrontProcess` names QuickTime Player inside the suspend event (see Deviation above); resume re-switch; the Options menu (NewMenu 132,
   AppendLiteral, CheckItem, MenuSelect in the skin and the 256-colour dialog); Options menu item 1 toggled while a film plays.
4. The streaming-end detection (`mcs_streaming()` 1 -> 0 -> CLOSE) and the download case (no end event: restored at the next resume).
5. "Media Center Prefs" rewrite with the new lines (512-byte buffer), the one-time G4-on-G3 hint on a real G3, About note line placement (items at y 126..148).
6. YouTube "may stutter" mark visible in the list on a G3; smooth-first order on live IA / NASA / PeerTube / YouTube answers (fixtures only here).
7. Depth Switch tool: everything Toolbox (see tools/depthswitch/BUILD_NOTES_DEPTHSWITCH.md).


## Fix round 1 (m80b), after the independent review (REVIEW_MC08.md)
1+2 **One mechanism, no decision at the suspend event.** `mcd_front()` (mc_depth.c, pure C, inputs front_is_player / front_is_self / player_running) is fed by
`DepthBackgroundPoll()` (MediaCenter.c) on every background null/idle pass: `StreamPass` (all three event loops) and `CbIdle` (busy transfers), throttled to one
process-list walk per 20 ticks, only while a film plays and Media Center is suspended. Rule: front = QuickTime Player ('TVOD') or Media Center -> keep 16 (and if we had
"restored for background" and the player is in front again, re-switch); any other front -> restore + remember; no 'TVOD' process any more (after one was seen since PLAY) -> film over: CLOSE
(restore). RESUME while a film plays re-switches. SUSPEND is a hint (sets `suspended`, nothing else). `ProbeProcesses` = GetFrontProcess + GetCurrentProcess + SameProcess + a GetNextProcess walk
for 'TVOD'. **Background time (checked):** the SIZE resource is NOT in this tree (CodeWarrior builds it from the PPC Target panel), so I could not read the flag. Media Center needs
the SIZE flag `canBackground` (bit 0x1000; NOT "background-only") anyway for the 0.5s proxy to serve QuickTime while QT is in front; if streaming already works
with QT in front, the bit is set. Verify with ResEdit: SIZE -1 of the app, "canBackground" checked. WaitNextEvent sleep in the loops is `mcs_sleep(moved,15)` = at most 15 ticks (1 while QT
has connections), so a null event arrives at least every quarter second in the background, if the flag is on. Known limit: if the user closes the movie in QT but leaves QT running and returns to
Media Center, RESUME re-switches to 16 (QT cannot say that no film plays) until Stop/quit; QT -> Finder restores, as asked.
3 The variant folders moved OUT of the project tree: `MC08 target G4/` and `MC08 target G3/` (siblings of `mediacenter/` here, and of the project folder on the Mac); steps 1, 3, 4 above say
"non-recursive". `mc_target.h` carries MC_VARIANT_G3, MC_TARGET_NAME, MC_TARGET_ID; `mc_variant.h` #errors on a missing/contradicting file; the launch log line reads
`Build 0.8 G3, target file G3, AltiVec ...`.
4 Prefs: depth16 / order / decoder_skip are always written (both builds). Host test: G3 writes depth16=off, G4 loads and saves, G3 reads: off.
5 `mo_smooth_active` = smooth AND G3 build; the G4 build on a G3 CPU keeps exactly the 0.7b order and marks (mc_set_cpu verdicts untouched). The Options menu shows the smooth/skip items only in the G3 build.
6 Restore only when the device is still at 16 bits (state machine takes `cur` on every restoring event; the app reads the device depth each time); otherwise the saved depth is forgotten, nothing set.
7 DepthDeviceNow / DepthRedraw save and restore the port (GetGWorld/SetGWorld).
8 CbIdle's dialog (256-colour) branch passes osEvt suspend/resume to `DepthSuspendResume` (the skin branch already did, via SkinBusyEvent).
9 DepthSwitch.c: MaxApplZone, InitGraf, InitFonts, InitWindows, InitMenus, TEInit, InitDialogs, InitCursor, FlushEvents, then SetDepth, then a ~30-tick WaitNextEvent loop, then quit.
10 A failed restore is still log-only; the log now says `screen LEFT at N bits`, and every Depth line says `screen now N bits`.
Still NEEDS-GUEST: everything in the list above, plus the poll itself (that GetNextProcess finds 'TVOD', SameProcess on the front, background null events arrive).
