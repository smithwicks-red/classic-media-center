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
