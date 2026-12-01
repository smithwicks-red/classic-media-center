# Depth Switch (0.8) -- build notes

A faceless tool: launch, set the main screen's depth, log, quit. Host-proved parts: the mode parser,
the toggle rule, the time format and the log line (`mc_depth.c`, test08). The Toolbox part
(`mc_depth_mac.c`, `DepthSwitch.c`) is only syntax-checked on the host (NEEDS-GUEST).

## Files (one new CodeWarrior project, "Depth Switch.mcp")
- `tools/depthswitch/DepthSwitch.c`
- `mediacenter/mc_depth.c`, `mediacenter/mc_depth.h` (pure C, the same file Media Center compiles)
- `mediacenter/mc_depth_mac.c`, `mediacenter/mc_depth_mac.h` (the same file Media Center compiles)
- Libraries: MSL C (ANSI, for sprintf/strlen/memcpy), InterfaceLib, MWCRuntimeLib, MathLib not needed.
  Stationery: "MacOS Toolbox" PPC C, target "Depth Switch", output "Depth Switch", creator 'DSWT' (any), type APPL.
  Access paths: the folder holding the four files (copy them flat; no mc_variant.h needed).
  SIZE: 384 K is plenty. No resources needed (no windows, no menus).
  Language: C89 ("ANSI Strict" off is fine; the code is C89).

## Use
Put "Depth Switch Mode" (one line, `16` or `32`, plain text) beside the app, or none (toggle: deeper than 16
goes to 16, anything else to 32). Double-click. Each launch appends to "Depth Switch Log" beside it:
`2026-11-28 14:03:09 before 32 after 16 (mode file: 16)` (CR line ends), `(toggle)` when there was no valid
mode file, ` SetDepth failed` after an error (the depth was not offered by HasDepth, or SetDepth refused).
No dialogs, no alerts. The resolution is never changed (HasDepth/SetDepth on the main device only).

## NEEDS-GUEST
SetDepth on the Pismo's panel (and the redraw), HasDepth(16/32) answers, GetDateTime/the log format,
creation of the log file ('ttxt'/'TEXT'), the 'Depth Switch Mode' read.
