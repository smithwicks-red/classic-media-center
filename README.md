# Classic Media Center

Search the **Internet Archive**, **YouTube**, **PeerTube**, **NASA's image and video
library** and curated **Internet Archive collections** from a PowerPC Mac running
**Mac OS 9**, and watch the films in **QuickTime Player 6**, including those served only
over **https**.

Classic Media Center is a small classic (non-Carbon) application written in C89 and
built with CodeWarrior Pro 8.3. It searches various streaming sites, lists an item's video files,
checks whether this Mac can play each one, and hands the film to QuickTime Player:

- **Plain http films stream directly**: Media Center fetches the movie's index (`moov`),
  rewrites it for QuickTime 6, and writes a small *reference movie* on the Desktop whose
  data points at the URL.
- **https-only films stream through an in-app proxy.** QuickTime 6 cannot speak modern
  TLS, so Media Center runs a tiny HTTP server on `127.0.0.1:8080` and fetches the film
  over TLS 1.2/1.3 with **macTLS** (BearSSL). QuickTime reads plain http from Media
  Center; Media Center reads https from the URL.
- **Download first** (a checkbox) fetches the whole film to disk instead.
- Main/High profile films with B-frames are rewritten so that QuickTime 6, which cannot
  reorder pictures, shows every picture on time (`AVCReorder.c`).

It needs the H.264 decoder for QuickTime 6 from
[smithwicks-red/h264-classic](https://github.com/smithwicks-red/h264-classic):
**H264 Classic 1.1** (recommended; 1.0 is the minimum) for Main/High profile; 17d also
works. The older v15 decoder plays Baseline only, and Media Center tells you so.

## Status: 0.9.1 Beta (December 2026)

Downloads: `Classic Media Center 0.9.1 Beta G4.hqx` and `Classic Media Center 0.9.1 Beta G3.hqx`
(BinHex; open with StuffIt Expander, then double-click the disk image it makes to mount it: it holds the
application, a READ ME, an empty "H264 Decoder Log", "HOW TO USE THE LOG FILES" and the licences).

### What is new in 0.9.1

- **YouTube plays again.** YouTube often no longer gives the single 360p file that Media
  Center relied on ("only SABR streams, no direct file"). Media Center now asks a second
  way, fetches the picture and the sound separately, and joins them into one QuickTime movie,
  all on the Mac itself. You can choose 360p, 240p or 144p; Play takes 360p on a G4 and
  240p on a G3.
- These films are **downloaded first**, then played. Streaming them comes later.

### What is new since 0.8

- **A new look, in two sizes.** A *Large* window (760x540, bigger type) and a *Compact*
  window (640x460) are picked by your screen size. Preferences has a **window size**
  pop-up to override the choice. Both use EB Garamond-style headings and bigger,
  easier-to-read text.
- **Details panel and posters.** Select a film and the panel shows its poster, title,
  source, length and what Media Center expects of it on this Mac. Posters can be turned
  **off or on** in Preferences (off saves memory and network traffic on slow Macs).
- **Durations** in the list (Internet Archive films say how long they run).
- **About, Credits, Help and Preferences** windows in the same style, with new icons.
- **Retuned G3 verdicts** ("may stutter" / "too heavy"). The retuned numbers were checked
  on a **300 MHz iBook G3**: a 640x360 film played at about **7 frames per second**, where
  the new table predicted **7.7**.
- Both builds share the new look. (The planned split, a different look for G3 and G4,
  comes in 1.0.)

### Which build do I want?

| Your Mac | Download | Why |
|---|---|---|
| G4 (AltiVec): Power Mac G4, PowerBook G4, iBook G4, eMac, Mac mini G4 | **Classic Media Center 0.9.1 Beta G4** | Plays 640x480 smoothly |
| G3: PowerBook G3, iBook G3, iMac G3, Blue & White G3 | **Classic Media Center 0.9.1 Beta G3** | Picks lighter files first and can switch the screen to Thousands of colours while a film plays |

Both builds use the new look and run on either kind of Mac.

### Requirements

- Mac OS 9.x (tested on 9.1 and 9.2.2) and QuickTime 6.0.3.
- **H264 Classic 1.1** recommended (1.0 is the minimum):
  [smithwicks-red/h264-classic](https://github.com/smithwicks-red/h264-classic).
- Memory partition for Media Center (both builds): minimum **9216K**, preferred **10240K**.
- A screen of 800x600 or larger. On a G3, give **QuickTime Player extra memory** (Get Info
  on QuickTime Player, Memory).

### Known issue: freezes when video plays with AAC sound

Reported on real hardware: some Macs freeze when a film plays with **AAC sound** together
with its video. On our PowerBook G3 (Pismo, Mac OS 9.1) the whole machine locks up (white
or frozen screen; even the programmer's switch does nothing). Testing narrowed it down:

- H.264 video with no sound: plays fine. AAC sound on its own: plays fine.
- H.264 video **with** AAC sound: hangs. MPEG-4 video (Apple's own decoder) with AAC
  sound: **also hangs**.

So it is not RAM, heat or the H.264 decoder itself (an earlier note here guessed RAM or
heat; testing ruled both out). Our working theory is that QuickTime's AAC sound
decoding, which runs at interrupt time, stalls when the processor is fully busy decoding
video. We are also checking whether QuickTime Player freezes seen on an iBook G3 and a
Mac mini G4 (both films had AAC sound) are the same problem.

This is being investigated for a future release; the fixes under consideration include
converting AAC to plain PCM sound before playback and a dedicated AAC decoder.

**If it happens to you, please report it in this repository's Issues**: which Mac, Mac OS
and QuickTime versions, RAM and QuickTime Player's memory size, colour depth, which film
(and whether it has sound), and the log files if you have them. Logs can contain your IP
address inside YouTube links: remove it before posting.

> **Testers wanted.** Please try 0.9.1 Beta on any G3 or G4 and report what happens, good
> or bad: which Mac, how much RAM, Thousands or Millions, which film, and the two log files
> ("Media Center Log" and "H264 Decoder Log", described in the READ ME in the download).
> Reports go to this repository's Issues.

Build notes: `mediacenter/BUILD_NOTES_10.md`.

## History

### 0.8 Beta (1 December 2026)

#### Which build did 0.8 have?

| Your Mac | Download | Why |
|---|---|---|
| G4 (AltiVec): Power Mac G4, PowerBook G4, iBook G4, eMac, Mac mini G4 | **Media Center 0.8 G4** | Behaves like 0.7b; 640x480 plays smoothly |
| G3: PowerBook G3, iBook G3, iMac G3, Blue & White G3 | **Media Center 0.8 G3** | Picks lighter files first and switches the screen to Thousands of colours while a film plays |

Both builds run on either kind of Mac. The G3 build on a G4 says so in its log and status
display; the G4 build on a G3 shows a one-time hint pointing at the G3 build.

**New in 0.8 (both builds):**
- **Two builds from one source tree** (`mediacenter/mc_variant.h`; each CodeWarrior
  project gets its own `mc_target.h` from `MC08 target G3/` or `MC08 target G4/`). The
  About box, status display and log name the build ("0.8 G3" / "0.8 G4").
- **CPU check at launch** (Gestalt AltiVec bit).
- **Options menu** with preferences kept in "Media Center Prefs".

**G3 build:**
- **"Thousands of colours while playing"** (on by default). When a film starts, the screen
  drops from Millions to Thousands, which roughly halves the work of drawing each frame
  on a G3. Millions comes back on Stop, Quit, when the film ends, or when you switch to
  another application (QuickTime Player in front keeps Thousands). Resolution never
  changes, and a depth you chose yourself is left alone.
- **Smooth first:** the lightest rendition comes first (Internet Archive "512Kb MPEG4",
  NASA `~small`/`~mobile`, PeerTube's lowest resolution). "Sharp first" in the Options
  menu restores the original order.
- **YouTube** (640x360, format 18) is listed and streamed with the "may stutter" mark.
  (0.9.1: often separate 360p/240p/144p files instead, downloaded first.)

**Since 0.6.1 (the 0.7 work, never released on its own):**
- **Sources:** a Source pop-up (and Source menu, Cmd-1 to Cmd-5) for the Internet
  Archive, Internet Archive collections (Computer Chronicles, Prelinger, classic TV and
  cartoons, feature films and more), NASA Image and Video Library, PeerTube (search
  through SepiaSearch) and **YouTube**, which streams natively on Mac OS 9 through the
  in-app proxy, with no helper machine.
- Rows show title, channel/author and length; the last source and collection are
  remembered.

**Tested:** both builds on a Mac mini G4 with H264 Classic 1.0; both built and smoke-tested
in a Mac OS 9.2.2 VM; on a PowerBook G3 (Pismo) the screen switching and smooth-first
choice worked. The G3 "may stutter"/"too heavy" numbers are still the 0.6.1 first guesses.

> **G3 testers wanted.** Please try the G3 build on any G3 and report what happens, good
> or bad: which Mac, how much RAM, Thousands or Millions, which film, and the two log files
> (see "HOW TO USE THE LOG FILES" in the download). Reports go to this repository's Issues.

Build notes: `mediacenter/BUILD_NOTES_08.md` (0.7: `BUILD_NOTES_07A.md` to `07E.md`).

### 0.6.1 (27 November 2026)

![Media Center 0.6.1, every screen as drawn by the app itself on Mac OS 9](docs/screenshots/mc061-screens-os9.png)

0.6.1 is a small update to 0.6 (the QuickTime Player 6 style window, described below):

- **Second play fixed.** The reference movie keeps its " (MC).mov" tail (a second play
  of a film makes "name 2 (MC).mov", at most 31 characters), and our own old one is
  reused when QuickTime no longer has it open, so Stop and Quit can close QuickTime's
  window by name.
- **KB/s** is an 8-second average and never shows "0 KB/s"; while QuickTime rests the
  display says "buffered".
- **Look:** Geneva for rows and buttons, "may fail?" / "old decoder?" instead of
  "may not play?", and technical log lines no longer show on the LCD.
- **G3-aware playback.** On a G3 (Gestalt CPU type and clock) each H.264 file gets a
  budget check from its macroblocks per second (size x frame rate, weighted for profile
  and B-frames). Rows are marked "may stutter" or "too heavy". If a lighter rendition of
  the same film exists (same Internet Archive "original", for example a 320x240 MPEG-4
  file), that one plays and the LCD says so. A stream that the network cannot keep up
  with is downloaded first. The "Download first" hint is no longer given for a jerky
  picture on a G3, which is the CPU. G4 behaviour is unchanged. The constants are first
  guesses; see `mediacenter/BUILD_NOTES_061.md`.
- **Creator code** is `CMdC`; the About box, log and user agent say 0.6.1.

**Not yet tested on real hardware:** the G3 policy and its numbers, a second play while
QuickTime still holds the first reference movie, and the switch to a lighter file. They
were proved on a Linux rig (x86-64 with sanitizers, and PowerPC under qemu).

### 0.6: the new look (22 November 2026)

![Media Center 0.6, every screen as drawn by the app itself on Mac OS 9](docs/screenshots/mc06-screens-os9.png)

0.6 replaces the plain dialog of 0.4/0.5 with a window in the style of QuickTime
Player 6: brushed metal, Aqua gel buttons, an inset list, a grey-green "LCD" status
display with a progress bar, and Garamond-style headings. Mac OS 9 has no brushed-metal
or Aqua controls, so the app draws all of it itself: a portable C89 painter
(`mc_skin`, `mc_layout`) paints into a 32-bit offscreen GWorld, QuickDraw adds the text,
and only the changed rectangles are copied to the window.

- **Headings** use *MC Garamond*, a condensed EB Garamond bundled in the application's
  resource fork (SIL Open Font License, see `font/`). If Apple Garamond is installed it
  is used instead; the fallbacks are Hoefler Text, then Palatino.
- **The status display** shows search and download progress, the streaming buffer,
  KB/s and the upstream server, and warnings (for example the second-Quit warning)
  without modal alerts.
- **Keys:** Return searches from the field and plays from the list; Enter and Cmd-P
  play; Tab moves between the field and the list; arrows, Page Up/Down and Home/End move
  in the list; Esc and Cmd-. cancel a search or download, or go back, and never quit.
  Quit is Cmd-Q, File > Quit or the round close button.
- Files that this Mac may not play smoothly get an orange "may stutter" mark.
- Below Thousands of colours (or if there is not enough memory for the offscreen image)
  the 0.5 dialog is used.

Tested on a **Mac mini G4** (real hardware) and in a QEMU/UTM Mac OS 9.2.2 VM: search,
Main-profile B-frame films over plain http, and an https-only 306 MB 640x480 film
streamed through the in-app proxy (about 159 MB served at about 390 KB/s on the Mini),
Stop, and Quit while streaming.

Streaming itself is unchanged from 0.5u:

- https-only archive.org films stream through the in-app proxy; plain http films stream
  directly from archive.org to QuickTime.
- Play, pause and seeking **within the part already downloaded** work. QuickTime 6
  never asks for a later part of an http movie on a seek, so you cannot jump past what
  has arrived.

Known issues in 0.6.1:

- The untested items listed above.
- In the VM (not on real hardware) QuickTime ignores Stop's request to close the window.

## Requirements and settings

- A PowerPC Mac with Mac OS 9.x, QuickTime 6.0.3, Open Transport.
- **640x480 plays smoothly on a G4** (AltiVec, through AVCDecLib). On a 500 MHz G3,
  320x240 plays at or near full rate and 640x480 at about 9-12 frames per second; use the
  G3 build, which prefers lighter files and Thousands of colours.
- **Memory (important):**
  - Media Center: Get Info > Memory, Preferred **10240 K**, Minimum **9216 K** (0.9 Beta; 0.8 used 9216 K / 8192 K)
    (it holds up to 4 MB of the film in RAM before handing it to QuickTime).
  - QuickTime Player: Preferred about **32768 K** for 640x480 films. Its standard
    partition runs out and can freeze the whole Mac.
- Media Center must keep running while a streamed film plays (the film comes through
  it). Quitting while a film streams asks for a second Quit within 10 seconds.

## How the https streaming works (and why it is built this way)

QuickTime 6 opens a reference movie whose data is an http URL **synchronously**: inside
the open call it waits for the connection without letting any other application run.
A server that answers only from its event loop is then starved, and both wait (we saw
an 8-minute freeze, then "cannot be completely downloaded"). So Media Center:

1. fetches the film's start (up to the end of the index plus 512 KB, at most 4 MB) into
   RAM **before** it writes and opens the reference movie ("Buffering N%");
2. answers QuickTime's request from an **Open Transport notifier** (deferred-task time),
   which runs even while QuickTime holds the processor: accept, read the GET, send the
   206 head and the buffered bytes;
3. once QuickTime's open returns, continues the body from its event loop on the same
   (parked) TLS connection.

If a connection drops, QuickTime 6 reconnects with a `Range:` request and the proxy
resumes the upstream from that offset. Details: `mediacenter/BUILD_NOTES_05T.md` and
`BUILD_NOTES_05U.md`.

## Layout

| Path | What |
|---|---|
| `mediacenter/` | The app: `MediaCenter.c` (Toolbox shell and the skin's Mac layer), `mc_ui` (portable UI controller: keys, clicks, focus, the LCD), `mc_layout` + `mc_skin` (portable widget layout and painter), `mc_demo` (demo scenes and the font test), `mc_core` (archive.org search/metadata, playability verdicts), `mc_fetch` (moov probe, rewrite, download), `mc_stream` (streaming policy, pre-buffer, Stop/Quit), `mc_proxy_ot` + `mc_notify` (Open Transport server, notifier state machine), `H264Stream.c`, `AVCReorder.c`; host tests; build notes per version |
| `proxy/` | `mc_proxy`: the portable HTTP proxy core (request parsing, ranges, upstream parking/adoption), with its unit, state-machine and end-to-end tests |
| `tls18/` | `https_client` (HTTP/1.1 over macTLS or plain Open Transport, incl. `HC_Stream`), the macTLS + BearSSL tree, `HTTPSGet` test app, and the host rig that runs the whole app on Linux against local https servers |
| `font/` | MC Garamond: the bundled heading font (`MC Garamond.rsrc`, `MC Garamond.r` for Rez, the TrueType file), `OFL.txt`, `FONTLOG.txt` |
| `docs/screenshots/` | Screens drawn by the app on Mac OS 9 |
| `MC08 target G3/`, `MC08 target G4/` | One `mc_target.h` each: which build a CodeWarrior project makes |
| `tools/depthswitch/` | Depth Switch: a tiny test app that sets the screen to Thousands or Millions and logs it |
| `guest/` | AppleScript/shell helpers used to send sources into a Mac OS 9 VM and build them |

## Building

CodeWarrior Pro 8.3, classic PPC application, no CarbonLib. Put the sources of
`mediacenter/`, `proxy/src/mc_proxy.c/.h` and `tls18/https_client.c/.h` flat in one
project folder with `tls18/mactls/` beside them, and add `font/MC Garamond.rsrc`
(file type `rsrc`) or `font/MC Garamond.r` to the project so the font's `FOND`/`sfnt`
resources (id 279) end up in the application; libraries: InterfaceLib, MSL C (PPC),
OpenTransportLib, OpenTptInternetLib, OpenTransportAppPPC.o, OpenTptInetPPC.o,
QuickTimeLib. Set the partition to 9216 K preferred / 8192 K minimum. For 0.8, make one
project per build and give each its own `mc_target.h` (see `mediacenter/BUILD_NOTES_08.md`;
`mc_depth_mac.c` needs `#include <Palettes.h>` with Universal Interfaces 3.4). The 0.6 steps are
in `mediacenter/BUILD_NOTES_06.md` (0.6.1 changes: `BUILD_NOTES_061.md`), the history in `mediacenter/BUILD_NOTES*.md`.
Tip: close every other project in CodeWarrior before a scripted Make; it acts on the
front project, and it tracks files by alias, so a stale copy elsewhere can be picked up.

Host tests (Linux, gcc, Python 3):

```sh
sh mediacenter/run_tests.sh                       # mc_core, mc_test04, and 0.6.1 mc_test061 (G3 policy)
sh mediacenter/test05/run_mc05_unit.sh            # streaming policy, second-play names, rate average, stream-or-download rule
sh mediacenter/test05t/run_test_mcn.sh            # notifier state machine
sh tls18/host/run_mc05_tests.sh CLIPDIR           # whole app end to end (needs ffmpeg-made clips)
sh mediacenter/test06/run_ui_test.sh              # 0.6 UI controller (x86 + qemu-ppc)
sh mediacenter/test06/run_proof.sh                # skin painter: key map, renders, big-endian check
sh run_all_06.sh CLIPDIR OLD_MEDIACENTER_C        # everything above plus the Toolbox syntax gate
MC_VARIANT_G3=0 sh run_all_08.sh CLIPDIR OLD_MEDIACENTER_C   # 0.7 sources + 0.8 (repeat with MC_VARIANT_G3=1)
```

## AI use notice

**Most of this project was written by an AI.** The source code, tests, build scripts and
documentation in this repository were written by Claude (Anthropic's AI models), working
in agentic coding sessions. smithwicks-red directed the work: he set
the goals and made the design decisions, ran every test on real Mac OS 9 hardware (a Mac
mini G4) and in his Mac OS 9.2.2 virtual machine, reported what happened, and decided
what to publish.

What that means for you:

- The code was checked by automated tests on Linux (including AddressSanitizer runs and
  big-endian PowerPC emulation) and by hands-on testing on real hardware, but it has not
  had a line-by-line human review. Treat it as you would any young hobby project: it may
  contain mistakes. Such mistakes would be much appreciated in their reporting.
- The bundled third-party code (macTLS, BearSSL, and the TLS 1.3 code adapted from
  Certainly) comes from its own upstream authors under the licences listed below; see
  `tls18/mactls/NOTICES.txt` and `tls18/PATCHES.md` for what was changed here.
- The project's working notes, including dead ends and mistakes, are kept in the
  [h264-classic](https://github.com/smithwicks-red/h264-classic) repository's `docs/`.

Bug reports and corrections are very welcome.

## Licences

- Media Center, mc_proxy, https_client and the host rigs: MIT, see [`LICENSE`](LICENSE).
- macTLS (`tls18/mactls/os9/`): MIT, Copyright (c) 2026 Patrick Britton
  (https://github.com/mplsllc/macTLS). TLS 1.3 code adapted from Certainly: MIT,
  Copyright (c) 2026 Matt Baker. BearSSL (`tls18/mactls/bearssl/`): MIT, Copyright (c)
  2016 Thomas Pornin. Trust anchors derived from the Mozilla CA bundle. See
  `tls18/mactls/NOTICES.txt`.
- `H264Stream.c` and `AVCReorder.c` come from the h264-classic project (MIT).
- MC Garamond (`font/`): SIL Open Font License 1.1. It is a modified (condensed,
  renamed) version of EB Garamond by Georg A. Duffner; see `font/OFL.txt` and
  `font/FONTLOG.txt`. The font may be used and redistributed under the OFL only; it is
  not covered by the MIT licence.

Not affiliated with the Internet Archive. QuickTime and Mac OS are trademarks of Apple.
