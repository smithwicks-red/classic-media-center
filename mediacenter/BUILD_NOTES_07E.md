# Media Center 0.7b (m70h) -- source selection in the skinned window (host-proved only)

No new CodeWarrior files. Changed: MediaCenter.c, mc_ui.c/.h, mc_layout.c/.h, mc_skin.c/.h,
mc_demo.c/.h, mc_provider.c/.h, mc_core.c/.h, mc_fetch.c (send_06.sh sends them all already).
New Toolbox calls (InterfaceLib, Menus): PopUpMenuSelect, CheckItem, SetMenuItemText, CountMenuItems,
DeleteMenuItem, DeleteMenu, DisposeMenu, LocalToGlobal (prototyped in macstub06/mc06_syntax.h).

## Window (fixed 480x360, decisions of SESSION_23D kept)
- Source pop-up W_SOURCE {12,31,140,53}, left of the field (now {146,31,382,53}; TextEdit view =
  FieldRect = field inset 8/3). Aqua: white gel, aqua cap with the double chevron (mc_skin_popup);
  title Geneva 12. Items = every registered provider without MCP_F_TEST, registry order:
  Internet Archive, Archive Collections, YouTube, PeerTube, NASA.
- Collection pop-up W_SUB {300,57,466,75} on the heading row (right), Geneva 10, only when
  mcp_sub_count(current) > 1; the heading/count then shrink to 15..186 / 190..294.
- Click -> MCU_CLICK_POPUP -> SkinPopup: a menu built in code (literal item texts via
  SetMenuItemText), current item checked, InsertMenu(-1), PopUpMenuSelect at the control's global
  top-left with the current item over it -> mcu_popup_done.
- Menu "Source" (both the skin and the 256-colour dialog): sources with Cmd-1..Cmd-5, a separator,
  then the collections of the current source (checked); disabled while busy. Dialog path: the label
  above the field follows the source ("Search YouTube:"), Cmd-digits work in DoKey.
- A pick clears the results, sets the grey placeholder ("Search YouTube", "Search PeerTube videos",
  "Search NASA videos", "Browse Computer Chronicles"; archive keeps "Search the Internet Archive for
  films"), the empty-list hint, the LCD ("YouTube \xE1 360p \xE1 via local proxy" ...; streaming
  headline per source, archive.org keeps 0.6's) and writes "Media Center Prefs" beside the app
  ("source=<key>" CR ["sub=<key>" CR]); read at launch (mcp_prefs_apply), before the window.
- Empty words with Archive Collections = browse; the heading is then the collection's name.
- Results rows (not archive.org / collections): title | channel / account / "JSC, 1969" | m:ss
  (h:mm:ss), Geneva 12 / 10, ellipsis truncation; McRow.who + McRow.size; McUi.cols.
- src_label "" keeps the exact 0.6 layout: the 0.6 demo scenes are byte-identical (golden).

## Hook ("Media Center Query")
- `stay`: search, show the results (or the source's empty window when there are no words and no
  collections), play nothing, wait for Quit (Apple event / menu). Logs " +stay".
- `query WORDS` on any line (rest of line, no keywords). With a query line, line 1 is a keyword
  line too. Without one, line 1 is the words unless it is exactly `stay` or exactly two words
  `source NAME` / `collection ID` (to search "source code" write `query source code`).

## Tests
- test06/mc_ui_test: t_sources (+71 checks: pop-up click/done, Cmd-1..5/9, busy, placeholder, LCD,
  list hint, sub pop-up visibility, browse heading, columns, prefs key -> index, streaming headline).
- test06 scenes 10..13: 8_youtube_results, 9_collections_browse, 10_nasa_results, 11_youtube_search
  (golden.txt: 4 lines appended, 11 old lines unchanged); dump2png knows dumps 10..13.
- test07d Prefs07: mcp_prefs_text/apply round trip, hook stay/query/line-1 rules.

## NEEDS GUEST
PopUpMenuSelect over the GWorld-backed skin window (position, the redraw after it closes: SkinFlush;
WDEF plainDBox), InsertMenu(-1)/DeleteMenu of id 200, the Source menu's enabling while busy and
its Cmd-keys via MenuKey (the skin) and DoKey (dialog), MenuSelect in the dialog path's menu bar
(it had none), PopUpMenuSelect blocks the loop while QuickTime is being served (same as MenuSelect),
"Media Center Prefs" creation ('ttxt'/'TEXT') and rewrite (SetEOF), the label update in the dialog.
