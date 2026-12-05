# Classic Media Center 1.0 -- build notes (D2, host only)

Targets (set in the VM): "Classic Media Center 1.0 G4" (MC_VARIANT_G3 0) and "Classic Media Center 1.0 G3" (1). MC_VERSION "1.0".

## CodeWarrior files
New: `mc_poster.c` (both targets). Changed: MediaCenter.c (details panel, posters via GraphicsImporter, Preferences, metal About, Credits, Help, IC links, menus, 640x460 window at (80,80) on 800x600), mc_layout.c/.h (mc_ui_layout(1) = 640x460), mc_skin.c/.h (D1 dot colours, panel/motif/LCD10/blit), mc_core.c/.h (durations, details lines, PROVISIONAL G3 retune), mc_opts.c/.h (1.0 prefs lines), mc_prov_pt.c + mc_provider.h (mcpt_thumb), mc_demo.c/.h (scenes 14-17), mc_variant.h. Link QuickTimeLib (GraphicsImporter), InternetConfigLib (weak), NavigationLib (weak), as before InterfaceLib/QuickTimeLib.

## Resources
- 'PICT' 200: About art (D3). Missing -> motif drawn in code.
- 'TEXT' 129: Help text (optional; built-in copy otherwise). Credits text is built in.
- MENU ids: 128 Apple, 129 File, 130 Edit, 131 Source, 132 Options, 133 Help (all built in code; no MENU resources). Edit item 11 Preferences gets Cmd-; via SetItemCmd.
- No DLOG/DITL resources: Preferences is built with AddItem (items 1 OK, 2 Cancel, 3-7 checkboxes, 8 path, 9 Choose..., 10 label).
- STR#: none new.

## Memory
Posters 8 x 168x112 x 2 B = 301,056 B (~294 KB) at Thousands (x2 at Millions = 588 KB) + 64 KB answer handle; window GWorld grows 480x360x4 = 691 KB -> 640x460x4 = 1,177,600 B (+486 KB). Total ~+0.85 MB (Thousands). Partition (F10, decided): minimum 9216K, preferred 10240K (was 8192K / 9216K in 0.8). Set it in the CodeWarrior PPC Project panel (the "Preferred/Minimum heap size" fields, i.e. the SIZE resource CodeWarrior generates) in the VM for BOTH 1.0 targets; there is no SIZE resource source in this repo to change.

## NEEDS-GUEST
GraphicsImporter from a handle data ref (JPEG sniffing without a file type), letterbox draw at screen depth; poster fetch inside SkinNull (EventAvail cancel); ICStart/ICLaunchURL ('SWMC' creator); NavChooseFolder + StandardGetFile fallback + FolderPath; Preferences dialog look; TextWindow scrolling (TEScroll), metal About + PICT 200; Cmd-; and Cmd-? key equivalents; window position on 800x600 and 640x480; G3 verdict on the real Pismo (release gate); NASA duration from metadata.json (parser only, not fetched yet).


## F10 fix round (host only, after the R10 review)
1. mc_copy (static in mc_core.c) -> local `CopyTo` in MediaCenter.c. syntax_mc06.sh (step 4) and syntax_mc08.sh (step 11) now FAIL on any implicit declaration of a project function (mc_ mcu_ mcp_ mcf_ mpo_ mcs_ mcd_ mdm_ mo_ mcv_), on any line; the pre-F10 file is caught ("implicit declaration of function 'mc_copy'"). `\p` (a CodeWarrior extension) and pointer-sign noise are filtered; the stub gaps are declared in tls18/host/macstub06/mc10_syntax.h (UI 3.4.1 prototypes) and a Palettes.h stub, so step 4 and step 11 pass with 0 diagnostics.
2. A click/key-cancelled fetch -> mpo_cancelled(): back to SETTLING (retry), FALLBACK after MPO_RETRIES (3). Test + r10/r1_fixed.c.
3. Block predicate mpo_block_wanted(gBusy, mcs_streaming(), mcd_playing(&gDepth)); mcd_playing = a film handed to QuickTime Player (downloaded or streamed), independent of the depth preference.
4. PoIdle serves update/activate/os/Apple events (like CbIdle), polls QuickTime, and ends the fetch on any click/key (event stays queued). McfEnv gets ONE new field, `timeout_ticks` (0 = 30 s), copied to HC_Request.timeout_ticks in SetupReq: poster fetches use MPO_STAGE_TICKS = 8 s per stage; a timeout -> fallback art.
5. Downloads folder is real: McOpts.dlref/dlvref/dldir (resolved from the saved path at launch by ResolveFolderCb; the Choose... result sets them directly) -> McfEnv.dl_set/dl_vref/dl_dir -> mcf_downloads_dir. Folder gone at launch -> default "Media Center Downloads" and the LCD headline says so. FolderPath returns -1 (never a relative path) when the path is over 255 or does not reach the disk; mo_dlfolder_valid also guards prefs files.
6. SyncVerdictDepth() (in ReadOptions, before every probe/play) calls mc_set_screen_depth(mcd_play_depth(enabled, cur, has16)).
7. Preferences: Choose... is disabled while a stream is live (mo_choose_allowed), label says why.
8. DoAbout10 saves/restores port AND device (GetGWorld/SetGWorld) before the event loop and on exit.
9. DetailsReset() (gPosterSel = -2 + panel cleared) in FillResults, FillFiles and SetFileRow.
10. PoDecode data ref: handle + 'fnam' extension "poster.jpg"; if appending fails it falls back to the plain handle ref.
11. mc_dur_parse caps: seconds <= 359999, m:s minutes <= 5999, h:m:s hours <= 99, mm/ss < 60.
12. PeerTube: an over-long thumbnailUrl is dropped, thumbnailPath is used (test07b).
13. Dialog (256-colour) path: SetCheck from the loaded options after MakeDialog. LCD detail line at launch: "Certificate checks are off (Preferences)." when Skip certificate checks is on.
14. host_png/ is untracked and ignored (renders are still written locally by run_proof.sh).
15. LCD second line of the 1.0 layout is Geneva 9 (was 10); no text run is smaller than 9 pt (tested). Golden run-CRCs of scenes 21-23 re-blessed (pixel CRCs unchanged).
16. NASA duration: a second McPoster (gMeJob) fetches <id>/metadata.json after the poster (same settle/cancel/blocked rules, same 64 KB cap), mc_dur_nasa_meta parses it, the duration is cached as the "image"; list row and details panel show a MacRoman dash until known.
17. Partition: see Memory above.

### NEEDS-GUEST (F10 additions)
PoIdle event service during a poster fetch (repaint, Apple events, click/key cancel and retry); 8 s stage timeout on a stalled host; the 'fnam' handle data ref in QuickTime 6 (and the plain fallback); ResolveFolderCb / FSMakeFSSpec on "Disk:Folder:" paths and a download really landing in the chosen folder; Choose... disabled label while streaming; DoAbout10 device restore (no drawing glitches after the About window); NASA metadata.json size vs the 64 KB cap and its real "QuickTime:Duration" format; Geneva 9 LCD line look; the LCD notes (Downloads folder gone, certificate checks off); the verdict depth on a real Pismo at Millions with the switch on/off. Plus everything already listed above.


## F11 typography round (host only): what the CodeWarrior projects need (G4 and G3 targets)
**Source files** (both projects): MediaCenter.c, H264Stream.c (as before) plus, new since 0.8/1.0, **mc_depth.c / mc_depth.h, mc_fetch.c / mc_fetch.h, mc_ui.c** (and mc_ui.h), mc_core, mc_opts, mc_poster, mc_layout, mc_skin, mc_demo, mc_provider + the mc_prov_*.c, mc_stream, mc_proxy_ot, mc_notify, mc_depth_mac, AVCReorder. F11 changed: MediaCenter.c, mc_layout.c/.h, mc_demo.c/.h, mc_core.c/.h (hook word `select N`), mc_fetch.c (list + stay), mc_opts.c/.h (mo_text_font, mo_help_item_hit), mc_poster.c/.h (mpo_url_host).
**Libraries:** QuickTimeLib; NavigationLib (**weak**); InternetConfigLib (**weak**); plus the existing ones. SetControlFontStyle (dialog controls in Garamond) is found by name at run time (InterfaceLib/AppearanceLib/ControlsLib), so no library is added; if it is not found the log says so and the controls keep the system font.
**UI 3.4 includes** (all in MediaCenter.c): ImageCompression.h, QuickTimeComponents.h, InternetConfig.h, Navigation.h, ControlDefinitions.h, and new in F11 **Balloons.h** (HMGetHelpMenuHandle, kHMHelpMenuID). CountMenuItems is used (not CountMItems).
**Fonts / resources (new: MC Garamond Text):** add `font/MC Garamond Text.rsrc` (raw resource fork: 'FOND' 280 "MC Garamond Text" + 'sfnt' 280, 75,836 bytes) next to `MC Garamond.rsrc` (FOND/sfnt 279) in BOTH projects (Add Files to the project's resource segment, or `Rez` the .r: `font/MC Garamond Text.r`, which has no `include` and needs no Types file). Resource ids 279 and 280 must not collide with the app's other FOND/sfnt (none). The Font Manager picks both up from the application's resource fork at launch; the log line "Window: skin ...; text font MC Garamond Text (id N, from the app)" proves it. If 280 is missing the app falls back to Geneva and says "fallback" there.
**Bundle bit:** unchanged (set it with SetFile/ResEdit as before so the Finder shows the icon); adding fonts to the fork needs no flag, but after replacing the resource fork the Finder's desktop file may keep the old icon until the app is moved or the desktop is rebuilt.
**Help menu:** the application no longer owns a Help MENU (id 133 is gone); "Classic Media Center Help..." (Cmd-?) is appended to the system Help menu (mac OS 8.5+ HMGetHelpMenuHandle) and dispatched by menu id -16490 + the remembered item index.
**Layout:** window still 640x460 (title strip 26 px, content 4 px lower, LCD 4 px taller, bottom margin 26 -> 20); 800x600 work area unchanged.
### NEEDS-GUEST (F11)
Garamond Text 12 look at the real hinting (list rows, buttons); the 280 FOND/sfnt loads in the VM and on the Mini; SetControlFontStyle found and honoured by the Prefs/Help OK buttons and checkboxes; the one system Help menu with our item + Cmd-?; Monaco in the LCD; About/Help/Credits text positions at 12 pt.


## F12: Large layout, bigger type, font fixes (build notes for the VM / Mini)

**Source files the VM must receive** (everything else is unchanged from F11b; NO new .c file, mc_dlg.h is a header only):
`mediacenter/MediaCenter.c, mc_layout.c, mc_layout.h, mc_dlg.h (NEW header), mc_demo.c, mc_demo.h, mc_opts.c, mc_opts.h`
and BOTH font resource files `font/MC Garamond.r` (FOND/sfnt 279, rebuilt) and `font/MC Garamond Text.r` (FOND/sfnt 280, rebuilt);
`font/*.rsrc` are the same data as raw forks. Rez both .r into the app as before (the ids are unchanged).

Two layouts, picked once at start-up (`mo_layout_pick`, logged as "Window: ..."): Large 760x540 (14 pt body Garamond Text, 18 pt
headings, 20 pt title, LCD Monaco 14 = 8 px/char) on a main screen >= 1024x768; Compact 640x460 (12 / 16 pt, Monaco 12) otherwise.
Preferences > "Window size (next launch)": Automatic / Large / Compact (`window_size=` in "Media Center Prefs", written only when not
Automatic); the choice takes effect at the next launch. Large forced on a screen smaller than 760x560 falls back to Compact (logged).
Large fits an 800x600 screen under the menu bar (60 px spare).
