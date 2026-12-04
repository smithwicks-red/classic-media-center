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
Posters 8 x 168x112 x 2 B = 301,056 B (~294 KB) at Thousands (x2 at Millions = 588 KB) + 64 KB answer handle; window GWorld grows 480x360x4 = 691 KB -> 640x460x4 = 1,177,600 B (+486 KB). Total ~+0.85 MB (Thousands). Recommend partition min 8192K -> 9216K, preferred 9216K -> 10240K (not changed in this job: set in the VM).

## NEEDS-GUEST
GraphicsImporter from a handle data ref (JPEG sniffing without a file type), letterbox draw at screen depth; poster fetch inside SkinNull (EventAvail cancel); ICStart/ICLaunchURL ('SWMC' creator); NavChooseFolder + StandardGetFile fallback + FolderPath; Preferences dialog look; TextWindow scrolling (TEScroll), metal About + PICT 200; Cmd-; and Cmd-? key equivalents; window position on 800x600 and 640x480; G3 verdict on the real Pismo (release gate); NASA duration from metadata.json (parser only, not fetched yet).
