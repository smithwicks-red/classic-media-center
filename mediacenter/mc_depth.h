/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_depth.h -- (0.8) screen-depth policy: "Thousands of colours while
    playing". Strict C89, portable, no Toolbox: the host tests run this
    very file. The Toolbox side is mc_depth_mac.c (HasDepth/SetDepth),
    compiled into both Media Center and the Depth Switch tool.

    WHAT "PLAYING" MEANS HERE. Media Center plays nothing itself: it
    hands a reference movie (streaming) or the downloaded file (Finder
    open) to QuickTime Player, which owns the movie window. So
      play   = the film was handed to QuickTime Player
               (streaming: mcs_proxy_opened; download: CbOpenLocal);
      stop   = the Stop button / Cmd-period / Stop sent to QuickTime;
      close  = QuickTime closed the movie: the streaming connections
               ended (mcs_streaming() 1 -> 0), or, for a downloaded
               film we cannot watch, the user came back to Media Center
               (resume event) -- the film is assumed finished;
      quit   = Media Center quits;
      suspend/resume = the Process Manager's suspend/resume osEvt.
    The screen is global in Mac OS 9, so the depth that is changed is
    the depth of the device under Media Center's window (main device
    when there is none), the device QuickTime Player's window opens on
    in the normal case.

    SUSPEND. Handing the film to QuickTime Player suspends Media Center
    at once (QuickTime Player comes to the front). Restoring the depth
    on every suspend would undo the switch before the first frame, so
    the SUSPEND event is only a HINT (0.8 fix round 1): at the event the
    Process Manager has not finished the switch (GetFrontProcess may
    still name Media Center), so nothing is decided there. The decision
    is taken by mcd_front(), fed on every background idle pass:
      front = QuickTime Player ('TVOD') or Media Center -> keep 16
              (and re-switch if we had restored for the background);
      any other front process -> restore, remember "restored for
              background";
      QuickTime Player no longer running (after it was seen) -> the film
              is over: CLOSE (restore).
    RESUME while a film is still playing re-switches.
    A restore only happens if the device is STILL at 16 bits (the depth
    we set): if the user changed it, the saved depth is forgotten.
*/
#ifndef MC_DEPTH_H
#define MC_DEPTH_H

#define MCD_DEPTH_TARGET 16          /* "Thousands of colours" */

/* events */
#define MCD_EV_PLAY     1
#define MCD_EV_STOP     2
#define MCD_EV_CLOSE    3
#define MCD_EV_QUIT     4
#define MCD_EV_SUSPEND  5
#define MCD_EV_RESUME   6
#define MCD_EV_ENABLE   7            /* the preference was switched on  */
#define MCD_EV_DISABLE  8            /* ... off                         */

/* actions for the Toolbox layer */
#define MCD_A_NONE      0
#define MCD_A_SET       1            /* SetDepth(gd, act.depth)         */
#define MCD_A_RESTORE   2            /* SetDepth(gd, act.depth) (the old one) */

typedef struct McDepthAct
{
    int act;                         /* MCD_A_*                         */
    int depth;                       /* bits per pixel for SET/RESTORE  */
} McDepthAct;

typedef struct McDepth
{
    int enabled;                     /* the preference                  */
    int playing;                     /* a film is out with QuickTime    */
    int switched;                    /* WE hold the screen at 16 bits   */
    int saved;                       /* the depth to restore (switched) */
    int suspended;                   /* Media Center is in the background */
    int player_seen;                 /* QuickTime Player was seen running since PLAY */
    int bg_restored;                 /* "restored for background": re-switch when
                                        QuickTime Player is in front / we are back */
    int sets, restores;              /* counters (tests, log)           */
} McDepth;

void mcd_init(McDepth *d, int enabled);

/* feed one event. cur = the device's current depth (0 = unknown),
   has16 = HasDepth(device, 16) (both only read for PLAY, RESUME, ENABLE),
   to_player is ignored (SUSPEND is a hint, kept for the call sites).
   For every event that can restore (STOP, CLOSE, QUIT, SUSPEND-none,
   DISABLE) cur must be the device's depth NOW: if it is not 16 the
   user changed it and nothing is restored.
   Never asks for anything but 16 bits and the depth it saved. */
McDepthAct mcd_event(McDepth *d, int ev, int cur, int has16, int to_player);

/* (fix round 1) one background poll, fed on every null/idle pass while
   Media Center is suspended. cur/has16 as above (read the device each time),
   front_is_player = front process is 'TVOD', front_is_self = it is Media
   Center, player_running = a 'TVOD' process exists. Does nothing unless a
   film is playing and Media Center is suspended. */
McDepthAct mcd_front(McDepth *d, int cur, int has16, int front_is_player,
                     int front_is_self, int player_running);

/* 1 while the screen is held at Thousands: LCD hint */
int mcd_active(const McDepth *d);
/* (F10 R10#3) 1 while OUR film is out with QuickTime Player (downloaded or
   streamed; set by PLAY, cleared by STOP/CLOSE/QUIT), whatever the preference */
int mcd_playing(const McDepth *d);
/* (F10 R10#6) the depth the film will actually play at: 16 when the
   preference is on, the screen is deeper and the device has Thousands (the
   switch will happen); else the current depth (16 if unknown / not deeper
   than 16 -> that depth, 8 treated as 16 for the paint cost) */
int mcd_play_depth(int enabled, int cur, int has16);
#define MCD_HINT_TEXT "Thousands of colours while playing"

/* ---- Depth Switch tool (tools/depthswitch/DepthSwitch.c) ---- */
/* text of the one-line file "Depth Switch Mode": "16" or "32" (spaces,
   CR/LF ok). 1 = *target is 16 or 32; 0 = missing/empty/unreadable */
int mcd_parse_mode(const char *text, long n, int *target);
/* the depth to set: the file's if valid, else toggle (deeper than 16 ->
   16, else 32). cur = current depth */
int mcd_tool_target(int have_mode, int mode, int cur);
/* secs = Mac seconds since 1 Jan 1904 -> "YYYY-MM-DD HH:MM:SS" (out >= 20) */
void mcd_fmt_time(unsigned long secs, char *out);
/* one log line with CR line end:
   "YYYY-MM-DD HH:MM:SS before 32 after 16 (mode file: 16)" CR */
void mcd_log_line(unsigned long secs, int before, int after, int have_mode,
                  int mode, int err, char *out, long outMax);

#endif
