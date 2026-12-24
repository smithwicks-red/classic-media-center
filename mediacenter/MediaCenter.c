/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    MediaCenter.c -- "Classic Media Center" 0.8 (G4 and G3 targets)
    0.8: ONE source, two CodeWarrior targets (mc_variant.h: MC_VARIANT_G3
    0|1). Only the variant plumbing differs for the G4 build: name,
    version, the CPU hint. G3 build: smooth-first renditions, "Thousands
    of colours while playing" on by default (mc_depth.c / mc_depth_mac.c),
    Options menu (BUILD_NOTES_08.md). Everything below is 0.7b.

    0.7b (previous header):
    0.7b (M70-F4): googlevideo 302 node-to-node redirects followed by the
    proxy (media suffix rule), YouTube refusals retried (15 s, 30 s), the
    channel in the hook's hit lines. Earlier: 0.7a/0.7c providers (archive.org,
    PeerTube, YouTube).
    0.6.1 (M61): a second play of a film rewrites our own "x (MC).mov"
    (or saves "x 2 (MC).mov" with the tail kept) and the STREAMING record,
    the close-window event and the log use the name really saved; the LCD
    rate is an 8 s average and says "buffered" when QuickTime is not
    fetching; rows/buttons in Geneva; "may not play?" fits; the LCD detail
    shows no debug lines; the font-smoothing lookup asks InterfaceLib.
    0.6 (U3): the skinned window. At Thousands of colours or more (decided
    once at launch) Media Center opens a fixed 480x360 borderless window
    (plainDBox: a 1-pixel outline outside the content) whose brushed
    metal, aqua buttons, list and LCD are painted by mc_skin.c/mc_layout.c
    into a 32-bit GWorld (temporary memory first, else the app heap), with
    QuickDraw text runs and ONE TextEdit record (the search field) drawn
    into the same GWorld, then CopyBits of the dirty rectangles. The
    behaviour (keys, focus, Quit-twice while streaming, the LCD) lives in
    the portable controller mc_ui.c (host-tested); this file only turns
    Toolbox events into its calls and carries out what it asks. Below
    Thousands of colours, or if the GWorld cannot be had, the 0.5u dialog
    below runs exactly as before (the functions marked "dispatcher" choose).
    Menus Apple/File/Edit, About box, Quit = Cmd-Q / File > Quit / the round
    close button / the Quit Apple event; Esc and Cmd-. never quit. Headings:
    "Apple Garamond", else "MC Garamond" (FOND+sfnt 279 in this app's own
    resource fork, MC Garamond.rsrc), else "Hoefler Text", else "Palatino".
    Debug: Apple event 'MCdb'/'dump' N (0-9 demo scenes, 50 font test,
    99 the live window) writes "MC dump N" beside the app (GUEST_STEPS_06).
    Partition 9216 K preferred / 8192 K minimum (as 0.5u).

    ---- 0.5u notes follow ----
    0.5u (J5c): the RAM pre-buffer covers [0, end of moov + 512 KB) (cap
    4 MB, else "index too large to stream" -> download): the first media
    bytes QuickTime waits for lie BEHIND the moov.
    0.5t (J5b): the proxy answers QuickTime at Open Transport NOTIFIER
    time from a 512 KB RAM pre-buffer (mc_notify.c, mc_proxy_ot.c), so
    QuickTime Player's synchronous open of the reference movie no longer
    starves it; "Buffering N%" before the movie opens; FlushVol per log line.

    0.5s (J5): https films STREAM. When the plain-http chain of a film
    insists on https (archive.org's *.ca.archive.org storage nodes),
    Media Center no longer downloads it first: it opens a loopback HTTP
    server (mc_proxy_ot.c: Open Transport listener on 127.0.0.1:8080,
    else 8081..8089, else an OT-assigned port, opened at the first such
    Play and kept until Quit) and writes the reference movie with dref
    http://127.0.0.1:PORT/a/archive.org/download/ID/FILE, saved on the
    Desktop as "<name> (MC).mov". QuickTime Player fetches plain http from
    Media Center; mc_proxy.c fetches the same bytes over https
    (https_client's HC_Stream, macTLS/BearSSL) and passes them on.
    mc_stream.c holds the policy (host-tested): mcs_poll() runs from the
    event loop AND from CbIdle; the loop sleeps 0 after bytes moved, 1
    tick while connections exist, else 15.
      * "Download first" ticked, or no listener -> the 0.4 download path.
      * Stop (enabled while a film streams) asks QuickTime Player, by an
        Apple event, to close the streaming movie (saving no), waits up
        to 2 s, then cuts whatever is left (QTCloseMovie below).
      * Quit while QuickTime is reading: status-line warning; a second
        Quit within 10 s closes the movie as for Stop, then quits.
      * Esc / Cmd-period never quit: they cancel a transfer, or go back.
      * a G3 (Gestalt) and a film above 64 KB/s average: log + status
        hint (0.6.1: honest -- jerky video is the CPU, Download first
        does not cure it). (0.6.1) G3 policy: decode budget per file
        (MHz from Gestalt 'pclk'), a lighter rendition auto-picked, and
        a pre-buffer slower than the film -> download first.
      * hook runs: "serve N" / "stop N" lines (mc_hook_parse); after the
        hand-off the app keeps serving (event loop) until Quit, a Stop
        (then it quits) or N seconds.
    Partition: 4096 K minimum, 5120 K preferred (BUILD_NOTES_05S.md).

    ---- 0.4 notes follow ----

    0.4 (b21e): Main and High profile H.264 (8-bit 4:2:0, B-frames
    included) when "H264 Decoder 17" (component version >= 0x00010011)
    AND its shared library "AVCDecLib" are installed: DecoderLevel()
    below checks both once at start-up and tells mc_core
    (mc_set_decoder_level). Then the profile gate (mc_avc_verdict)
    accepts profile 77/100 when the SPS says 8-bit 4:2:0 (interlaced:
    handed over, flagged "untested"), the list marks change, and every
    moov handed to QuickTime -- the streaming reference movie AND the
    moov appended to a download -- goes through AVCReorder.c inside
    BuildReferenceMovie (H264Stream.c). Without that decoder: exactly 0.3.

    0.3 (b20): search covers every movie item on archive.org (no
    "512Kb MPEG4" filter), every word required, "quoted phrases" kept,
    titles first then every field (mc_search_url2). Play on a search
    result now OPENS the item: the same list shows "files of <item>"
    (every .mp4/.m4v/.mov, natural order, size, format, and a hint
    "plays now?" / "needs newer decoder?"); Play on a file runs the
    moov fetch + Baseline check (the row becomes "PLAYS NOW" or
    "needs newer decoder") and then streams or downloads as in 0.2.
    "Back" returns to the results. A download bigger than 32 MB asks
    first: the status line gives size and time, Play again = yes.
    Hook file keywords: list, file N, confirm (besides download,
    insecure); the logic is mcf_hook_run in mc_fetch.c (host-tested).

    0.2 (b19): everything the app fetches goes through ONE transport,
    https_client (macTLS/BearSSL for https, plain Open Transport for
    http): search and metadata over https, certificates checked (unless
    "Skip certificate checks (unsafe)" is ticked). Before playing, the
    moov is fetched through the same http redirect chain QuickTime would
    follow: if every hop is plain http, QuickTime streams it as in 0.1;
    if any hop insists on https (or "Download first" is ticked), the
    whole film is downloaded over TLS into "Media Center Downloads"
    beside the app and played from the disk (see mc_fetch.c for the
    local movie layout). Cmd-period, Esc or Stop cancels a download.
    Project prefix: https_prefix.h (from the tls18 tree).

    ---- 0.1 notes follow ----

    Search the Internet Archive from Mac OS 9, pick a film, and watch
    it in QuickTime Player 6 through our H.264 decoder -- over plain
    http, exactly the way H264 Stream plays a typed URL.

    HOW IT IS PUT TOGETHER
    ----------------------
    All of H264 Stream's network and movie code is reused verbatim:
    this file #includes H264Stream.c (patched with
    H264Stream_profile_check.diff) with H264STREAM_LIBRARY defined, which
    leaves out H264 Stream's own dialog and main(). What we get from it:
      HttpGet / RxFill / gRx..  -- the Open Transport HTTP/1.0 client
      FetchMoov                 -- fetch only the 'moov' of a remote MP4
      BuildReferenceMovie       -- the tiny QuickTime reference movie
      SaveAndOpenMovie          -- save to the Desktop, open in QT Player
      Say / OpenLog / NetClose / MovieNameFromURL / CToPStr / Trim
    mc_core.c (portable, host-tested) does the archive.org parts: the
    search URL, a streaming JSON scanner, ranking an item's files, the
    list of mirror URLs, and the H.264 profile check.

    Do NOT add H264Stream.c to the CodeWarrior project as its own file:
    it is compiled as part of this one. Add mc_core.c.

    WHAT "PLAY" DOES
    ----------------
      1. GET http://archive.org/metadata/<identifier>   (streamed into
         McMeta in 16 KB pieces -- no big buffer, however many files)
      2. candidates: "512Kb MPEG4" first, then "MPEG4", then "h.264",
         "h.264 IA" last
      3. for each candidate, for each URL: archive.org/download/... and
         then each storage server, *.us.archive.org first. A redirect to
         https ends that URL ("needs HTTPS") and we try the next one.
      4. FetchMoov, then mc_avc_profile: anything but Baseline H.264
         (or MPEG-4 Part 2, which QuickTime plays itself) is refused
         BEFORE QuickTime sees it.
      5. reference movie pointing at the URL that answered -> Desktop ->
         QuickTime Player.

    CodeWarrior Pro 8.3, Universal Interfaces 3.4.1, C89, no prefix file.
*/

#include "mc_variant.h"          /* (0.8) MC_VARIANT_G3, MC_VERSION */
#include "mc_poster.h"           /* (1.0) */
#define H264STREAM_LIBRARY 1
#define kUserAgent   "ClassicMediaCenter/" MC_VERSION " (Macintosh; PPC Mac OS 9; QuickTime 6)"
#define kLogFileName "Media Center Log"
#include "H264Stream.c"
#include <Lists.h>
#include <Components.h>   /* (0.4) FindNextComponent, GetComponentVersion */
#include "mc_fetch.h"
#include "mc_provider.h"     /* (0.7a) source providers */
#include "ostls_entropy.h"
#include <Gestalt.h>          /* (0.5s) G3 or not                       */
#include <AppleEvents.h>      /* (0.5s) close the movie in QuickTime    */
#include "mc_proxy_ot.h"      /* (0.5s) https streaming: OT listener    */
#include "mc_stream.h"        /* (0.5s) streaming policy (host-tested)  */
#include <QDOffscreen.h>      /* (0.6) the skin's 32-bit GWorld         */
#include <TextEdit.h>
#include <Menus.h>
#include <Devices.h>         /* (0.6 guest fix) OpenDeskAcc */
#include <Fonts.h>
#include <Resources.h>
#include <CodeFragments.h>    /* (0.6) font smoothing query, by name    */
#include "mc_ui.h"            /* (0.6) portable controller (host-tested) */
#include "mc_demo.h"          /* (0.6) demo scenes, dump header          */
#include <Processes.h>         /* (0.8) who is in front (QuickTime Player) */
#include "mc_opts.h"
#include "mc_dlg.h"          /* (0.8) options, prefs lines, variant notes */
#include "mc_depth.h"         /* (0.8) depth state machine (host-tested) */
#include "mc_depth_mac.h"     /* (0.8) HasDepth / SetDepth (Mac only)    */
#include <ImageCompression.h>     /* (1.0 guest fix) GraphicsImporter */
#include <QuickTimeComponents.h> /* (1.0 guest fix) GraphicsImport* */
#include <InternetConfig.h>      /* (1.0 guest fix) ICStart/ICLaunchURL */
#include <Navigation.h>          /* (1.0 guest fix) NavChooseFolder */
#include <Balloons.h>             /* (F11) HMGetHelpMenuHandle, kHMHelpMenuID (UI 3.4) */
#include <ControlDefinitions.h>  /* (1.0 guest fix) UI 3.4: scrollBarProc, pushButProc, kControl*Part live here; old part names need OLDROUTINENAMES */

/* ---------------- dialog items ---------------- */
#define kItemSearch   1      /* default button */
#define kItemQuit     2
#define kItemLabel    3
#define kItemTerms    4
#define kItemStatus   5
#define kItemList     6      /* userItem, disabled: we handle clicks */
#define kItemPlay     7
#define kItemMore     8
#define kItemDlFirst  9      /* checkbox "Download first"            */
#define kItemInsecure 10     /* checkbox "Skip certificate checks"   */
#define kItemStop     11     /* enabled only while busy              */
#define kItemBack     12     /* (0.3) files -> back to the results   */

#define kDlgW   520
#define kDlgH   400

static DialogPtr  gDlg = NULL;
static ListHandle gList = NULL;
static Rect       gListRect;          /* the userItem, scroll bar inside */
static int        gQuit = 0;
static int        gBusy = 0;

static McSearch   gSearch;            /* ~6 KB  */
static McMeta     gMeta;              /* ~26 KB (0.3: 64-file list) */
static char       gUrls[MC_MAXATTEMPT][MC_URLMAX];   /* 7 KB */
static char       gTerms[256];
static int        gPage = 1;
static int        gHook = 0;          /* 1 = unattended test run */
static McHook     gHookSpec;          /* (0.3) parsed "Media Center Query" */
static int        gListMode = 0;      /* (0.3) 0 = results, 1 = files */
static int        gItem = -1;         /* (0.3) result whose files show */
static int        gConfirmRow = -1;   /* (0.3) Play again here = yes   */
static int        gCancel = 0;
static int        gStopStream = 0;    /* (0.5s) Stop clicked during a transfer */
static int        gQuitAsk = 0;       /* (0.5s) Quit asked (menu/key/button/AE) */
static int        gStopOn = -1;       /* (0.5s) Stop button state shown */
static McfEnv     gEnv;

/* (0.6) the skinned window */
static int        gSkin = 0;          /* 1 = skin, 0 = the 0.5u dialog   */
/* (0.7) the sources offered (registry order, no MCP_F_TEST providers) */
static const McProvider *gSrcProv[MCU_SRC_MAX];
static int        gNSrc = 0;
static WindowPtr  gWin = NULL;
static GDHandle   gWinDev = NULL;
static GWorldPtr  gGW = NULL;
static TEHandle   gTE = NULL;
static McCtl      gCtl;
static int        gHeadNext = 0;      /* next UIStatus = LCD headline    */
static int        gSuspended = 0;
/* (0.8) variant, options, screen depth */
static int        gDlNote = 0;        /* (F10 R10#5) the Downloads folder was gone at launch */
static McOpts     gOpts;              /* depth16 / smooth / skip / hint_shown */
static McDepth    gDepth;
static GDHandle   gDepthDev = NULL;   /* the device we switched          */
static int        gCpuG3 = 0;         /* Gestalt 'cput': a G3            */
static int        gHasAltivec = 0;    /* Gestalt 'ppcf' bit 4            */
static int        gPlayKind = 0;      /* 0 none, 1 streaming, 2 a downloaded file */
static int        gSeenStream = 0;    /* mcs_streaming() was 1 since the play */
static Rect       gCopy;              /* GWorld area still to CopyBits   */
static short      gCaretWas = -1;

static void SkinFlush(void);
static MenuHandle gMenuHelp = NULL;              /* (F11) the SYSTEM Help menu */
static short      gHelpItem = 0;                 /* (F11) index of our item in it */
static void PosterBlit(void);
static int mc_rect_empty10(const McRect *r) { return r->r <= r->l || r->b <= r->t; }
static void DepthBackgroundPoll(void);           /* (fix 1+2) */
static void DepthSuspendResume(int on);          /* (fix 8) */
static void PortWin(void);                       /* (0.8) used by the depth glue */
static void SkinFlash(int w);
static void SkinFieldText(char *s, long max);
static int  SkinItemWidget(short item);
static pascal OSErr AEDump(const AppleEvent *e, AppleEvent *r, long refcon);

#define kQueryFileName "Media Center Query"
#define kYouTubeFileName "Media Center YouTube"   /* (0.7c) */
#define kCollectionsFileName "Media Center Collections"   /* (0.7d) */
static unsigned long YtClock(void);                 /* (0.7c) */
static void ReadYouTubeFile(void);                  /* (0.7c) */
static void ReadCollectionsFile(void);              /* (0.7d) */

/* ==================================================================
   the status line (H264 Stream's Say() calls this for every message)
   ================================================================== */

static void UIStatus(const char *line)
{
    short   type;
    Handle  h;
    Rect    r;
    Str255  p;
    GrafPtr save;

    if (gSkin)
    {   /* (0.6) Tell / CbStatus -> LCD headline, other Say lines -> detail */
        if (gHeadNext) mcu_status(&gCtl, line);
        else mcu_detail(&gCtl, line);
        SkinFlush();
        return;
    }
    if (gDlg == NULL) return;
    GetDialogItem(gDlg, kItemStatus, &type, &h, &r);
    CToPStr(line, p);
    GetPort(&save);
    SetPort(gDlg);
    SetDialogItemText(h, p);
    EraseRect(&r);
    TETextBox(p + 1, p[0], &r, teFlushDefault);
    SetPort(save);
}

/* plain message: to the log and the status line */
static void Tell(const char *msg)
{
    gHeadNext = 1;
    Say("%s\n", msg);
    gHeadNext = 0;
}

/* ==================================================================
   drawing
   ================================================================== */

static void DrawDefaultRing(void)
{
    short   type;
    Handle  h;
    Rect    r;

    GetDialogItem(gDlg, kItemSearch, &type, &h, &r);
    PenSize(3, 3);
    InsetRect(&r, -4, -4);
    FrameRoundRect(&r, 16, 16);
    PenNormal();
}

static void DoUpdate(WindowPtr w)
{
    GrafPtr  save;
    Rect     fr;
    CGrafPtr sp;
    GDHandle sd;

    if (gSkin && w == gWin)
    {   /* (0.6) everything is in the GWorld: copy it all */
        GetGWorld(&sp, &sd);
        SkinFlush();
        BeginUpdate(w);
        SetRect(&gCopy, 0, 0, mc_ui_win_w(), mc_ui_win_h());
        SkinFlush();
        EndUpdate(w);
        SetGWorld(sp, sd);
        return;
    }
    GetPort(&save);
    SetPort(w);
    BeginUpdate(w);
    if (w == gDlg)
    {
        UpdateDialog(gDlg, gDlg->visRgn);
        DrawDefaultRing();
        fr = gListRect;
        InsetRect(&fr, -1, -1);
        FrameRect(&fr);
        if (gList != NULL) LUpdate(gDlg->visRgn, gList);
    }
    EndUpdate(w);
    SetPort(save);
}

/* ==================================================================
   building the window (items in code, like H264 Stream)
   ================================================================== */

static void AddItem(Handle ditl, short top, short left, short bottom,
                    short right, unsigned char kind, const char *text)
{
    long           at = GetHandleSize(ditl);
    long           len = (long)strlen(text);
    long           size = 4 + 8 + 2 + len + (len & 1);
    unsigned char *p;
    short         *count;

    SetHandleSize(ditl, at + size);
    if (MemError() != noErr) return;
    p = (unsigned char *)*ditl + at;
    memset(p, 0, (size_t)size);
    p[4]  = (unsigned char)(top >> 8);    p[5]  = (unsigned char)top;
    p[6]  = (unsigned char)(left >> 8);   p[7]  = (unsigned char)left;
    p[8]  = (unsigned char)(bottom >> 8); p[9]  = (unsigned char)bottom;
    p[10] = (unsigned char)(right >> 8);  p[11] = (unsigned char)right;
    p[12] = kind;
    p[13] = (unsigned char)len;
    memcpy(p + 14, text, (size_t)len);
    count = (short *)*ditl;
    if (at > 2) (*count)++;
}

static DialogPtr MakeDialog(void)
{
    Handle ditl;
    Rect   bounds, scr;
    Str255 title;
    short  left, top;

    ditl = NewHandleClear(2);
    if (ditl == NULL) return NULL;
    AddItem(ditl,  33, 420,  53, 500, ctrlItem + btnCtrl, "Search");
    AddItem(ditl, 368, 420, 388, 500, ctrlItem + btnCtrl, "Quit");
    AddItem(ditl,  10,  20,  26, 400, statText, "Search the Internet Archive for films:");
    AddItem(ditl,  35,  23,  51, 400, editText, "");
    AddItem(ditl, 292,  20, 330, 500, statText, "");
    AddItem(ditl,  68,  21, 284, 499, userItem + itemDisable, "");
    AddItem(ditl, 368, 320, 388, 400, ctrlItem + btnCtrl, "Play");
    AddItem(ditl, 368,  20, 388, 130, ctrlItem + btnCtrl, "More results");
    AddItem(ditl, 338,  20, 356, 150, ctrlItem + chkCtrl, "Download first");
    AddItem(ditl, 338, 170, 356, 420, ctrlItem + chkCtrl,
            "Skip certificate checks (unsafe)");
    AddItem(ditl, 368, 230, 388, 300, ctrlItem + btnCtrl, "Stop");
    AddItem(ditl, 368, 140, 388, 220, ctrlItem + btnCtrl, "Back");

    scr = qd.screenBits.bounds;
    left = (short)((scr.right - scr.left - kDlgW) / 2);
    top  = (short)((scr.bottom - scr.top - kDlgH) / 3 + 20);
    if (top < 44) top = 44;
    SetRect(&bounds, left, top, left + kDlgW, top + kDlgH);
    CToPStr("Classic Media Center", title);
    return NewDialog(NULL, &bounds, title, true, movableDBoxProc,
                     (WindowPtr)-1L, false, 0, ditl);
}

static void MakeList(void)
{
    short     type;
    Handle    h;
    Rect      rView;
    ListBounds data;
    Point     cell;

    GetDialogItem(gDlg, kItemList, &type, &h, &gListRect);
    rView = gListRect;
    rView.right -= 15;                     /* room for the scroll bar */
    SetRect(&data, 0, 0, 1, 0);            /* 1 column, 0 rows */
    cell.h = 0;
    cell.v = 0;                            /* 0,0 = default cell size */
    gList = LNew(&rView, &data, cell, 0, (WindowPtr)gDlg,
                 true, false, false, true);
    if (gList != NULL) (**gList).selFlags = lOnlyOne;
}

static void EnableDlgItem(short item, int on)
{
    short  type;
    Handle h;
    Rect   r;
    if (gSkin) return;     /* (0.6) mc_ui_sync derives every state */
    GetDialogItem(gDlg, item, &type, &h, &r);
    HiliteControl((ControlHandle)h, (short)(on ? 0 : 255));
}

static int GetCheck(short item)
{
    short  type;
    Handle h;
    Rect   r;
    if (gSkin)
        return item == kItemDlFirst ? gCtl.ui.dl_first : gCtl.ui.insecure;
    GetDialogItem(gDlg, item, &type, &h, &r);
    return GetControlValue((ControlHandle)h) != 0;
}

static void SetCheck(short item, int on)
{
    short  type;
    Handle h;
    Rect   r;
    if (gSkin)
    {
        if (item == kItemDlFirst) mcu_set_options(&gCtl, on, gCtl.ui.insecure);
        else mcu_set_options(&gCtl, gCtl.ui.dl_first, on);
        SkinFlush();
        return;
    }
    GetDialogItem(gDlg, item, &type, &h, &r);
    SetControlValue((ControlHandle)h, (short)(on ? 1 : 0));
}

/* the two checkboxes -> the fetch options */
static void SyncVerdictDepth(void);               /* (F10 R10#6) */
static void ReadOptions(void)
{
    SyncVerdictDepth();
    gEnv.force_download = GetCheck(kItemDlFirst);
    gEnv.insecure = GetCheck(kItemInsecure);
    mcs_set_insecure(gEnv.insecure);     /* (0.5s) proxy upstreams too */
}

static void GetTerms(char *s, long max)
{
    short  type;
    Handle h;
    Rect   r;
    Str255 p;
    if (gSkin) { SkinFieldText(s, max); return; }
    GetDialogItem(gDlg, kItemTerms, &type, &h, &r);
    GetDialogItemText(h, p);
    if ((long)p[0] > max - 1) p[0] = (unsigned char)(max - 1);
    memcpy(s, p + 1, p[0]);
    s[p[0]] = 0;
}

static void FlashButton(short item)
{
    short         type;
    Handle        h;
    Rect          r;
    unsigned long t;
    if (gSkin) { SkinFlash(SkinItemWidget(item)); return; }
    GetDialogItem(gDlg, item, &type, &h, &r);
    HiliteControl((ControlHandle)h, 10);
    Delay(8, &t);
    HiliteControl((ControlHandle)h, 0);
}

/* ==================================================================
   McfEnv callbacks: mc_fetch.c does the network work (0.2)
   ================================================================== */

static void Busy(int on);
static void DoUpdate(WindowPtr w);

static void CbLog(void *r, const char *t)
{
#pragma unused(r)
    Say("%s", t);
}

static void CbStatus(void *r, const char *line)
{
#pragma unused(r)
    gHeadNext = 1;
    UIStatus(line);
    gHeadNext = 0;
}

/* (0.6) McfEnv.progress: the LCD's bar, KB/s and time left */
static void CbProgress(void *r, unsigned long done, unsigned long total,
                       unsigned long ticks)
{
#pragma unused(r)
    if (!gSkin) return;
    mcu_progress(&gCtl, done, total, ticks);
    SkinFlush();
}

static void SkinBusyEvent(EventRecord *ev);

/* Between pump steps of every transfer: keep the Mac alive, redraw,
   answer Apple events, and watch for Cmd-period / Esc / Stop. */
static int CbIdle(void *r, int busy)
{
#pragma unused(r)
    EventRecord ev;
    OSTLS_CollectEntropy();
    (void)mcs_poll();          /* (0.5s) QuickTime is never starved */
    DepthBackgroundPoll();     /* (fix 1+2) busy passes in the background too */
    if (WaitNextEvent(everyEvent, &ev, busy ? 0 : 1, NULL))
    {
        if (gSkin) SkinBusyEvent(&ev);      /* (0.6) */
        else
        switch (ev.what)
        {
        case kHighLevelEvent:
            (void)AEProcessAppleEvent(&ev);
            break;
        case updateEvt:
            DoUpdate((WindowPtr)ev.message);
            break;
        case osEvt:                         /* (fix 8) never lose suspend/resume while busy */
            if (((ev.message >> 24) & 0xFF) == suspendResumeMessage)
                DepthSuspendResume((ev.message & resumeFlag) != 0);
            break;
        case keyDown:
        case autoKey:
            {
                char c = (char)(ev.message & charCodeMask);
                if (((ev.modifiers & cmdKey) && c == '.') || c == 0x1B)
                    gCancel = 1;
            }
            break;
        case mouseDown:
            {
                WindowPtr w;
                short     part = FindWindow(ev.where, &w);
                if (part == inDrag && w == gDlg)
                    DragWindow(w, ev.where, &qd.screenBits.bounds);
                else if (part == inContent && w == gDlg)
                {
                    short  type;
                    Handle h;
                    Rect   rr;
                    Point  pt = ev.where;
                    GrafPtr save;
                    GetPort(&save);
                    SetPort(gDlg);
                    GlobalToLocal(&pt);
                    SetPort(save);
                    GetDialogItem(gDlg, kItemStop, &type, &h, &rr);
                    if (PtInRect(pt, &rr))
                    {   /* (0.5s) Stop also ends streaming, after this transfer */
                        gCancel = 1;
                        if (mcs_streaming()) gStopStream = 1;
                    }
                }
            }
            break;
        }
    }
    if (gSkin)
    {
        mcu_set_serving(&gCtl, mcs_streaming());
        mcu_idle(&gCtl, (unsigned long)TickCount());
        SkinFlush();
    }
    if (gQuit || gQuitAsk) gCancel = 1;
    return gCancel;
}

static void *CbAlloc(long n) { return MemAlloc(n); }
static void  CbRelease(void *p) { MemFree(p); }
static void *CbAllocBig(long n) { return MemAllocBig(n); }              /* (0.9.1) */

static unsigned char *CbRebuild(const unsigned char *moov, long len,
                                const char *url, long *outLen)
{
    return BuildReferenceMovie(moov, len, url, outLen);
}

static int CbOpenRef(void *r, const char *name, const unsigned char *d,
                     long n)
{
#pragma unused(r)
    return SaveAndOpenMovie(name, d, n);
}

/* ==================================================================
   (0.8) Thousands of colours while playing
   ==================================================================
   The policy is the pure state machine in mc_depth.c (host-tested, every
   transition); this is its thin Toolbox layer (mc_depth_mac.c).
   "Playing" = the film was handed to QuickTime Player (see mc_depth.h):
     play   proxy_opened (streaming) / CbOpenLocal (downloaded file)
     close  mcs_streaming() went 1 -> 0 after a play (Stop, QuickTime
            closed the movie, the server ended); a downloaded film
            cannot be watched: it ends at the next RESUME (we are back)
     stop   Stop button / Cmd-period / Stop to QuickTime
     quit   the app leaves (also unattended hook runs: those never
            change the screen at all)
     suspend/resume  osEvt; a suspend because QuickTime Player came to
            the front KEEPS the depth (to_player), any other restores it.
   The device = the one under Media Center's window, else the main one.
   NEEDS GUEST: HasDepth/SetDepth on the Pismo, the redraw after it, and
   that GetFrontProcess already names QuickTime Player in the suspend. */
static void DepthLog(const char *s)
{
    if (gLog) { fputs(s, gLog); fflush(gLog); }
}

static GDHandle DepthDeviceNow(void)
{
    Rect     r;
    Point    tl, br;
    CGrafPtr sp;
    GDHandle sd, gd;
    if (!((gSkin && gWin != NULL) || gDlg != NULL)) return mdm_main();
    GetGWorld(&sp, &sd);                       /* (fix 7) never leave the port changed */
    if (gSkin && gWin != NULL) PortWin();
    else SetPort(gDlg);
    tl.h = 0; tl.v = 0;
    br.h = gSkin ? mc_ui_win_w() : kDlgW;
    br.v = gSkin ? mc_ui_win_h() : kDlgH;
    LocalToGlobal(&tl);
    LocalToGlobal(&br);
    SetGWorld(sp, sd);
    SetRect(&r, tl.h, tl.v, br.h, br.v);
    gd = mdm_device_under(&r);
    return gd;
}

/* (F10 R10#6) the G3 verdicts assume the depth the film will actually play
   at: Thousands when the switch is on and will happen, else the current one */
static void SyncVerdictDepth(void)
{
    GDHandle dev = DepthDeviceNow();
    short    cur = mdm_depth(dev);
    int      has16 = (cur > MCD_DEPTH_TARGET) ? mdm_has(dev, MCD_DEPTH_TARGET) : 0;
    mc_set_screen_depth(mcd_play_depth(gDepth.enabled && !gHook, (int)cur, has16));
}

static void DepthRedraw(void)
{
    Rect     r;
    CGrafPtr sp;
    GDHandle sd;
    if (gSkin && gWin != NULL)
    {
        GetGWorld(&sp, &sd);
        PortWin();
        SetRect(&r, 0, 0, mc_ui_win_w(), mc_ui_win_h());
        InvalRect(&r);
        SetGWorld(sp, sd);
    }
}

#define DEPTH_EV_FRONT 99                    /* log tag of a background poll */

/* apply one action of the state machine to the device, log it, update the LCD */
static void DepthDo(McDepthAct a, int ev, short cur)
{
    char line[160];
    if (a.act != MCD_A_NONE)
    {
        short err = mdm_set(gDepthDev, (short)a.depth);
        sprintf(line, "Depth: %s %d bits -> %s (event %d, device depth was %d, screen now %d bits).\n",
                a.act == MCD_A_SET ? "set" : "restore", a.depth,
                err == 0 ? "ok" : "FAILED", ev, (int)cur, (int)mdm_depth(gDepthDev));
        DepthLog(line);
        if (err != 0 && a.act == MCD_A_SET)
        {
            gDepth.switched = 0;               /* we hold nothing */
            gDepth.sets--;
        }
        else if (err != 0)                     /* (fix 10) log only: say where the screen is left */
        {
            sprintf(line, "Depth: restore failed, the screen is LEFT at %d bits "
                    "(use the Depth Switch tool or Monitors to put it back).\n",
                    (int)mdm_depth(gDepthDev));
            DepthLog(line);
        }
        else DepthRedraw();
    }
    if (gSkin) mcu_set_hint(&gCtl, mcd_active(&gDepth) ? MCD_HINT_TEXT : "");
    if (a.act != MCD_A_NONE && mcd_active(&gDepth)) Say("%s.\n", MCD_HINT_TEXT);
}

static void DepthEvent(int ev, int toPlayer)
{
    McDepthAct a;
    short      cur = 0;
    int        has16 = 0;

    if (gHook) return;                         /* unattended runs never touch the screen */
    if (ev == MCD_EV_PLAY || ev == MCD_EV_RESUME || ev == MCD_EV_ENABLE)
    {
        if (!gDepth.switched) gDepthDev = DepthDeviceNow();
        cur = mdm_depth(gDepthDev);
        has16 = (cur > MCD_DEPTH_TARGET) ? mdm_has(gDepthDev, MCD_DEPTH_TARGET) : 0;
    }
    else if (gDepth.switched) cur = mdm_depth(gDepthDev);   /* (fix 6) restore only if still 16 */
    a = mcd_event(&gDepth, ev, cur, has16, toPlayer);
    DepthDo(a, ev, cur);
}

/* McfEnv.proxy_opened: the reference movie is open in QuickTime Player */
static void CbProxyOpened(void *r, const char *name)
{
    mcs_proxy_opened(r, name);
    gPlayKind = 1;
    gSeenStream = mcs_streaming();
    DepthEvent(MCD_EV_PLAY, 0);
}

/* every event-loop pass (StreamPass): the end of a streamed film */
static void DepthPoll(void)
{
    if (gPlayKind != 1) return;
    if (mcs_streaming()) { gSeenStream = 1; return; }
    if (gSeenStream)
    {
        gPlayKind = 0;
        gSeenStream = 0;
        DepthEvent(MCD_EV_CLOSE, 0);
    }
}

/* (fix 1+2) one look at the process list: who is in front, is QuickTime
   Player ('TVOD') running at all */
static void ProbeProcesses(int *frontPlayer, int *frontSelf, int *playerRunning)
{
    ProcessSerialNumber front, me, psn;
    ProcessInfoRec      info;
    Str255              nm;
    FSSpec              fs;
    Boolean             same;
    *frontPlayer = 0; *frontSelf = 0; *playerRunning = 0;
    if (GetFrontProcess(&front) == noErr)
    {
        same = false;
        if (GetCurrentProcess(&me) == noErr && SameProcess(&front, &me, &same) == noErr && same)
            *frontSelf = 1;
    }
    psn.highLongOfPSN = 0;
    psn.lowLongOfPSN = kNoProcess;
    while (GetNextProcess(&psn) == noErr)
    {
        memset(&info, 0, sizeof info);
        info.processInfoLength = sizeof info;
        info.processName = nm;
        info.processAppSpec = &fs;
        if (GetProcessInformation(&psn, &info) != noErr) continue;
        if (info.processSignature == 'TVOD')
        {
            *playerRunning = 1;
            same = false;
            if (SameProcess(&psn, &front, &same) == noErr && same) *frontPlayer = 1;
        }
    }
}

/* (fix 1+2) called on every background null/idle pass (StreamPass, CbIdle):
   while a film plays and we are suspended, ask the process list (at most
   every 20 ticks) and let the state machine decide. The suspend event itself
   decides nothing. Needs the SIZE flag canBackground (BUILD_NOTES_08.md). */
static void DepthBackgroundPoll(void)
{
    static unsigned long last = 0;
    unsigned long now = (unsigned long)TickCount();
    int  fp, fs, pr;
    short cur = 0;
    int  has16 = 0;
    McDepthAct a;
    if (gHook || !gDepth.playing || !gDepth.suspended) return;
    if (now - last < 20UL && last != 0) return;
    last = now;
    ProbeProcesses(&fp, &fs, &pr);
    if (gDepth.switched) cur = mdm_depth(gDepthDev);
    else
    {
        if (gDepthDev == NULL) gDepthDev = DepthDeviceNow();
        cur = mdm_depth(gDepthDev);
        has16 = (cur > MCD_DEPTH_TARGET) ? mdm_has(gDepthDev, MCD_DEPTH_TARGET) : 0;
    }
    a = mcd_front(&gDepth, cur, has16, fp, fs, pr);
    if (!gDepth.playing) { gPlayKind = 0; gSeenStream = 0; }   /* the film is over */
    DepthDo(a, DEPTH_EV_FRONT, cur);
}

/* the Process Manager's suspend/resume (both windows). SUSPEND is only a
   hint: GetFrontProcess is not settled yet; DepthBackgroundPoll decides. */
static void DepthSuspendResume(int on)
{
    if (on)
    {
        if (gPlayKind == 2)                    /* a downloaded film: we are back, it is over */
        {
            gPlayKind = 0;
            DepthEvent(MCD_EV_CLOSE, 0);
        }
        DepthEvent(MCD_EV_RESUME, 0);
    }
    else DepthEvent(MCD_EV_SUSPEND, 0);
}

static int CbOpenLocal(void *r, const FSSpec *spec)
{
#pragma unused(r)
    OSErr err = OpenWithFinder(spec);
    if (err != noErr)
    {
        Say("  Could not ask the Finder to open it (err %d). Double-click\n"
            "  it in the \"%s\" folder instead.\n", (int)err, MCF_DL_FOLDER);
        return 0;
    }
    Say("Asked the Finder to open the downloaded film in QuickTime "
        "Player.\n");
    gPlayKind = 2;                                 /* (0.8) cannot be watched: ends at the next resume */
    DepthEvent(MCD_EV_PLAY, 0);
    return 0;
}

/* ==================================================================
   (0.5s) streaming glue
   ================================================================== */

/* four-char codes spelled out: no AERegistry.h / AEObjects.h needed */
#define kMC_QTSig      'TVOD'     /* QuickTime Player                  */
#define kMC_CoreSuite  'core'     /* kAECoreSuite                      */
#define kMC_Close      'clos'     /* kAEClose                          */
#define kMC_Window     'cwin'     /* cWindow                           */
#define kMC_FormName   'name'     /* formName                          */
#define kMC_Want       'want'     /* keyAEDesiredClass                 */
#define kMC_From       'from'     /* keyAEContainer                    */
#define kMC_Form       'form'     /* keyAEKeyForm                      */
#define kMC_Seld       'seld'     /* keyAEKeyData                      */
#define kMC_Savo       'savo'     /* keyAESaveOptions                  */
#define kMC_No         'no  '     /* kAENo                             */
#define kMC_TypeObj    'obj '     /* typeObjectSpecifier               */

/* "close window <name> saving no" to QuickTime Player. The object
   specifier is built by hand (an AERecord coerced to 'obj '), so no
   ObjectSupportLib is needed. kAENoReply + kAENeverInteract: this never
   waits and never lets QuickTime show a dialog for us. A window that is
   not there is QuickTime's error, not ours: we only learn whether the
   event was delivered (procNotFound = QuickTime Player not running). */
static OSErr QTCloseWindowNamed(const char *name)
{
    AEAddressDesc target;
    AppleEvent    ae, reply;
    AEDesc        rec, spec, nul;
    OSType        sig = kMC_QTSig, savo = kMC_No;
    DescType      cls = kMC_Window, form = kMC_FormName;
    OSErr         err;

    target.descriptorType = typeNull; target.dataHandle = NULL;
    ae = target; reply = target; rec = target; spec = target; nul = target;
    err = AECreateDesc(typeApplSignature, &sig, sizeof sig, &target);
    if (err == noErr)
        err = AECreateAppleEvent(kMC_CoreSuite, kMC_Close, &target,
                                 kAutoGenerateReturnID, kAnyTransactionID,
                                 &ae);
    if (err == noErr) err = AECreateList(NULL, 0, true, &rec);
    if (err == noErr) err = AEPutKeyPtr(&rec, kMC_Want, typeType, &cls, sizeof cls);
    if (err == noErr) err = AEPutKeyDesc(&rec, kMC_From, &nul);
    if (err == noErr) err = AEPutKeyPtr(&rec, kMC_Form, typeEnumerated, &form, sizeof form);
    if (err == noErr) err = AEPutKeyPtr(&rec, kMC_Seld, typeChar, name, (Size)strlen(name));
    if (err == noErr) err = AECoerceDesc(&rec, kMC_TypeObj, &spec);
    if (err == noErr) err = AEPutParamDesc(&ae, keyDirectObject, &spec);
    if (err == noErr) err = AEPutParamPtr(&ae, kMC_Savo, typeEnumerated, &savo, sizeof savo);
    if (err == noErr)
        err = AESend(&ae, &reply, kAENoReply | kAENeverInteract,
                     kAENormalPriority, kAEDefaultTimeout, NULL, NULL);
    (void)AEDisposeDesc(&spec);
    (void)AEDisposeDesc(&rec);
    (void)AEDisposeDesc(&ae);
    (void)AEDisposeDesc(&reply);
    (void)AEDisposeDesc(&target);
    return err;
}

/* McsEnv.qt_close: the window title may or may not keep ".mov" (to be
   seen on the guest, J6), so ask for both; only our " (MC)" movies match */
static int CbQtClose(void *r, const char *name)
{
    char  base[64];
    OSErr e1, e2 = noErr;
    long  n = (long)strlen(name);
#pragma unused(r)
    e1 = QTCloseWindowNamed(name);
    if (n > 4 && n < 64 && strcmp(name + n - 4, ".mov") == 0)
    {
        memcpy(base, name, (size_t)(n - 4));
        base[n - 4] = 0;
        e2 = QTCloseWindowNamed(base);
    }
    Say("  Apple event to QuickTime Player: close window \"%s\" saving no "
        "-> %d / %d (without .mov)\n", name, (int)e1, (int)e2);
    return e1 != noErr ? e1 : e2;
}

static unsigned long CbTicks(void *r)
{
#pragma unused(r)
    return (unsigned long)TickCount();
}

/* gestaltNativeCPUtype ('cput'): 0x0108 = 750 (G3), 0x0120 = 750FX */
static int IsG3(long *cpu)
{
    *cpu = 0;
    if (Gestalt('cput', cpu) != noErr) return 0;
    return *cpu == 0x0108L || *cpu == 0x0120L;
}

/* (0.8) gestaltPowerPCProcessorFeatures ('ppcf'), bit 4 =
   gestaltPowerPCHasVectorInstructions: a G4 (AltiVec). No 'ppcf' = no. */
static int HasAltiVec(void)
{
    long v = 0;
    if (Gestalt('ppcf', &v) != noErr) return 0;
    return mcv_altivec_from_ppcf((unsigned long)v);
}

/* (0.6.1) the clock, for the G3 decode budget (mc_core.h G3 POLICY):
   gestaltProcClkSpeed ('pclk', Hz) is in every PowerPC Mac OS since
   7.x and fits a long up to 2.1 GHz (every G3/G4 that runs OS 9);
   'mclk' (gestaltProcClkSpeedMHz, MHz) is newer (CarbonLib/OS X era)
   and only the fallback. 0 = unknown (mc_core then assumes
   MC_G3_MHZ_UNKNOWN on a G3). NEEDS GUEST: the Pismo's value. */
static long CpuMHz(void)
{
    long v = 0;
    if (Gestalt('pclk', &v) == noErr && v >= 50000000L)
        return (v + 500000L) / 1000000L;
    v = 0;
    if (Gestalt('mclk', &v) == noErr && v >= 50L && v <= 5000L)
        return v;
    return 0;
}

static void SetupStreaming(void)
{
    McsEnv m;
    long   cpu, mhz;
    memset(&m, 0, sizeof m);
    m.now = CbTicks;
    m.log = CbLog;
    m.status = CbStatus;
    m.qt_close = CbQtClose;
    m.idle = CbIdle;                 /* (0.5t) pre-buffer steps */
    m.cpu_g3 = IsG3(&cpu);
    gCpuG3 = m.cpu_g3;                              /* (0.8) */
    gHasAltivec = HasAltiVec();                     /* (0.8) */
    mhz = CpuMHz();
    mc_set_cpu(m.cpu_g3, mhz);                     /* (0.6.1) G3 policy */
    (void)mcp_register(&mc_prov_peertube);         /* (0.7b) "source peertube" (hook word) */
    (void)mcp_register(&mc_prov_youtube);          /* (0.7c) "source youtube" (hook word) */
    mc_yt_clock = YtClock;
    ReadYouTubeFile();                             /* (0.7c) client strings */
    (void)mcp_register(&mc_prov_collections);      /* (0.7d) "source collections" + "collection ID" */
    (void)mcp_register(&mc_prov_nasa);             /* (0.7d) "source nasa" */
    ReadCollectionsFile();                         /* (0.7d) the pick list */
    mcs_init(&m);
    Say("Build %s, target file %s, AltiVec %s.\n", MC_VERSION_FULL, MC_TARGET_NAME, gHasAltivec ? "yes" : "no");
    Say("CPU type 0x%04lX, %ld MHz (%s).\n", (unsigned long)cpu, mhz,
        m.cpu_g3 ? "G3: decode budget per file, lighter file auto-picked, "
                   "slow network -> download first"
                 : "not a G3");
}

/* the Stop button: enabled while Media Center works OR a film streams */
static void UpdateStop(void)
{
    int on = gBusy || mcs_streaming();
    if (gSkin) { mcu_set_serving(&gCtl, mcs_streaming()); return; }
    if (on != gStopOn) { EnableDlgItem(kItemStop, on); gStopOn = on; }
}

static void DoStopStreaming(void)
{
    gStopStream = 0;
    if (mcs_streaming()) mcs_stop();
    if (gPlayKind != 0)                            /* (0.8) */
    {
        gPlayKind = 0;
        gSeenStream = 0;
        DepthEvent(MCD_EV_STOP, 0);
    }
}

static int DoQuit(void)
{
    int r;
    gQuitAsk = 0;
    r = mcs_quit();
    if (r == MCS_QUIT_NOW) gQuit = 1;
    return r;                  /* (0.6) the controller shows it */
}

static void SetupEnv(void)
{
    FSSpec app;
    memset(&gEnv, 0, sizeof gEnv);
    gEnv.log = CbLog;
    gEnv.status = CbStatus;
    gEnv.idle = CbIdle;
    gEnv.alloc = CbAlloc;
    gEnv.alloc_big = CbAllocBig;
    gEnv.release = CbRelease;
    gEnv.rebuild = CbRebuild;
    gEnv.open_ref = CbOpenRef;
    gEnv.open_local = CbOpenLocal;
    gEnv.movie_name = MovieNameFromURL;
    gEnv.proxy_url = mcs_proxy_url;          /* (0.5s) */
    gEnv.proxy_opened = CbProxyOpened;               /* (0.8) mcs_proxy_opened + depth */
    gEnv.progress = CbProgress;              /* (0.6) */
    gEnv.user_agent = kUserAgent;
    gEnv.confirm_how = "Click Play again to download it.";
    if (GetAppSpec(&app) == 0)
    {
        gEnv.app_vref = app.vRefNum;
        gEnv.app_dir = app.parID;
    }
}

/* ==================================================================
   (0.4) Which H.264 decoder is installed?
   ==================================================================
   1 (Main/High) only if BOTH:
     a. an image decompressor component 'imdc'/'avc1' answers the
        Version selector with >= 0x00010011 ("H264 Decoder 17"). The
        decoder is registered by its startup extension with
        RegisterComponent and has NO 'thng' resource, so the version is
        only available from an open instance: OpenComponent +
        GetComponentVersion + CloseComponent, for every match (the
        highest wins). Opening it allocates its globals only; AVCDecLib
        is not loaded until the first frame.
     b. a file named "AVCDecLib" is in the Extensions folder or the
        System Folder: exactly the two places the decoder's own fallback
        (H264LoadAvc: GetDiskFragment) looks, and where the installer
        puts it. A file check (FindFolder + FSMakeFSSpec) loads no code
        and runs no CFM init routine. Not checked: the library's own
        version (r2 = 0x00080F02), a damaged file, or a copy that CFM
        would find by name somewhere else (e.g. beside QuickTime
        Player): such a Mac is reported as Baseline only, i.e. 0.3.
   Anything else -> 0: 0.3 behaviour. */
#define kAvcDecoderMainHigh 0x00010011UL

static int DecoderLevel(long *version, int *libFound)
{
    ComponentDescription cd;
    Component            c = NULL;
    ComponentInstance    ci;
    long                 v, best = 0;
    OSType               where[2];
    short                vRef;
    long                 dirID;
    FSSpec               spec;
    Str255               name;
    int                  w;

    cd.componentType         = 'imdc';  /* decompressorComponentType */
    cd.componentSubType      = 'avc1';
    cd.componentManufacturer = 0;       /* any */
    cd.componentFlags        = 0;
    cd.componentFlagsMask    = 0;
    while ((c = FindNextComponent(c, &cd)) != NULL)
    {
        ci = OpenComponent(c);
        if (ci == NULL) continue;
        v = GetComponentVersion(ci);
        (void)CloseComponent(ci);
        if (v > best) best = v;
    }
    *version = best;

    *libFound = 0;
    CToPStr("AVCDecLib", name);
    where[0] = kExtensionFolderType;
    where[1] = kSystemFolderType;
    for (w = 0; w < 2 && !*libFound; w++)
        if (FindFolder(kOnSystemDisk, where[w], kDontCreateFolder,
                       &vRef, &dirID) == noErr
            && FSMakeFSSpec(vRef, dirID, name, &spec) == noErr)
            *libFound = 1;

    if (best >= (long)kAvcDecoderMainHigh && *libFound)
        return MC_DECODER_MAINHIGH;
    return MC_DECODER_BASELINE;
}

/* ==================================================================
   Search
   ================================================================== */

static void ClearList(void)
{
    if (gSkin) { mcu_show_empty(&gCtl, "No results"); return; }
    if (gList == NULL) return;
    LSetDrawingMode(false, gList);
    LDelRow(0, 0, gList);                 /* 0 rows = delete them all */
    LSetDrawingMode(true, gList);
}

/* (0.3) the one list shows either the results or the item's files */
static void ListInval(void)
{
    GrafPtr save;
    if (gSkin) { SkinFlush(); return; }
    GetPort(&save);
    SetPort(gDlg);
    InvalRect(&gListRect);
    SetPort(save);
}

static void SelectRow(int row)
{
    Cell c;
    if (row < 0) return;
    if (gSkin) { mc_ui_select(&gCtl.ui, row); mc_ui_sync(&gCtl.ui); return; }
    c.h = 0;
    c.v = (short)row;
    LSetSelect(true, c, gList);
    LAutoScroll(gList);
}

static void DetailsReset(void);                /* (F10 R10#9) */

static void FillResults(int select)
{
    int  i;
    Cell c;
    DetailsReset();
    if (gSkin)
    {
        mcu_set_confirm(&gCtl, 0);
        mcu_show_results(&gCtl, &gSearch, gTerms, gPage, select);
        SkinFlush();
        return;
    }
    ClearList();
    LSetDrawingMode(false, gList);
    (void)LAddRow((short)gSearch.count, 0, gList);
    for (i = 0; i < gSearch.count; i++)
    {
        c.h = 0;
        c.v = (short)i;
        LSetCell(gSearch.hits[i].title,
                 (short)strlen(gSearch.hits[i].title), c, gList);
    }
    SelectRow(select);
    LSetDrawingMode(true, gList);
    ListInval();
}

static void SetFileRow(int i)
{
    char row[200];
    Cell c;
    if (gSkin) { DetailsReset(); mcu_update_file(&gCtl, &gMeta, i); return; }   /* (F10 R10#9) a probe changed the row */
    mc_file_row(&gMeta.files[i], row, (long)sizeof row);
    c.h = 0;
    c.v = (short)i;
    LSetCell(row, (short)strlen(row), c, gList);
}

static void FillFiles(void)
{
    int i;
    DetailsReset();
    if (gSkin)
    {
        mcu_set_confirm(&gCtl, 0);
        mcu_show_files(&gCtl, &gMeta, gSearch.hits[gItem].title, 0);
        SkinFlush();
        return;
    }
    ClearList();
    LSetDrawingMode(false, gList);
    (void)LAddRow((short)gMeta.nfiles, 0, gList);
    for (i = 0; i < gMeta.nfiles; i++) SetFileRow(i);
    SelectRow(0);
    LSetDrawingMode(true, gList);
    ListInval();
}

static void DoSearch(int nextPage)
{
    static McReq req;                 /* (0.7a) the provider's request */
    const McProvider *prov = mcp_current();
    char  msg[160];
    int   i, n, r;

    if (!nextPage)
    {
        GetTerms(gTerms, sizeof(gTerms));
        Trim(gTerms);
        gPage = 1;
    }
    else gPage++;

    r = prov->search_req(prov, gTerms, MC_SCOPE_TITLE, gPage, &req);
    if (r != 0)
    {
        SysBeep(10);
        Tell("Type a word or two to search for (e.g. popeye).");
        return;
    }
    Say("\nSearch: %s (page %d)\n", gTerms, gPage);

    ReadOptions();
    gCancel = 0;
    n = mcf_search(&gEnv, gTerms, gPage, &gSearch);
    if (n < 0)
    {
        if (gEnv.message[0] != 0) Tell(gEnv.message);
        if (nextPage) gPage--;
        return;
    }

    ClearList();
    gListMode = 0;
    gItem = -1;
    gConfirmRow = -1;
    if (n == 0)
    {
        Tell(nextPage ? "No more results." : "Nothing found. Try other words.");
        if (nextPage) gPage--;
        return;
    }
    for (i = 0; i < n; i++)
    {
        char hl[400];                         /* (M70-F4) channel + length */
        mcf_hit_line(hl, (long)sizeof hl, i + 1, &gSearch.hits[i]);
        Say("%s\n", hl);
    }
    FillResults(-1);
    /* (M70-F3) the page's real size: hits actually shown so far, not a
       fixed 25 per page; no count when the provider did not give one */
    {
        static long sSeen, sLast;            /* hits before this page / on it */
        char cnt[40];
        sSeen = nextPage ? sSeen + sLast : 0;
        sLast = n;
        cnt[0] = 0;
        if (gSearch.numFound >= 0) sprintf(cnt, "%ld items found; ", gSearch.numFound);
        sprintf(msg, "%sshowing %ld-%ld. Pick one and click Play "
                "to see its videos.", cnt, sSeen + 1, sSeen + (long)n);
    }
    Tell(msg);
}

/* ==================================================================
   Play
   ================================================================== */

/* -1 when nothing is selected */
static int SelectedRow(void)
{
    Cell c;
    if (gSkin)
    {
        int r = mcu_selected(&gCtl);
        if (gListMode == 0 && r >= gSearch.count) return -1;
        if (gListMode == 1 && r >= gMeta.nfiles) return -1;
        return r;
    }
    c.h = 0;
    c.v = 0;
    if (gList == NULL || !LGetSelect(true, &c, gList)) return -1;
    if (c.v < 0) return -1;
    if (gListMode == 0 && c.v >= gSearch.count) return -1;
    if (gListMode == 1 && c.v >= gMeta.nfiles) return -1;
    return c.v;
}

/* 0 = playing, -1 = failed (status line already says why).
   0.2: mc_fetch.c does it all: metadata over https, the http probe,
   the Baseline check, then stream or download-then-play. */
static int PlayItem(const McHit *hit)
{
    ReadOptions();
    gCancel = 0;
    return mcf_play_item(&gEnv, hit, &gMeta, gUrls);
}

static void Busy(int on)
{
    if (on)
    {
        SetCursor(*GetCursor(watchCursor));
        gBusy = 1;
        if (gSkin) { mcu_set_busy(&gCtl, 1); SkinFlush(); }
        UpdateStop();
    }
    else
    {
        gBusy = 0;
        if (gSkin) { mcu_set_busy(&gCtl, 0); SkinFlush(); }
        UpdateStop();
        InitCursor();
        FlushEvents(mDownMask | mUpMask | keyDownMask | keyUpMask
                    | autoKeyMask, 0);
    }
}

static void UpdateButtons(void)
{
    EnableDlgItem(kItemPlay, gListMode ? gMeta.nfiles > 0
                                       : gSearch.count > 0);
    EnableDlgItem(kItemMore, gListMode == 0 && gSearch.count == MC_MAXHITS);
    EnableDlgItem(kItemBack, gListMode == 1);
}

/* (0.3) results -> the item's video files */
static void OpenItem(int row)
{
    char msg[200];
    int  rc;
    Busy(1);
    ReadOptions();
    gCancel = 0;
    rc = mcf_open_item(&gEnv, &gSearch.hits[row], &gMeta);
    Busy(0);
    if (rc != 0) { SysBeep(10); return; }
    gListMode = 1;
    gItem = row;
    gConfirmRow = -1;
    FillFiles();
    UpdateButtons();
    sprintf(msg, "%d video file(s)%s. Pick one, click Play. \"plays now?\" "
            "is a guess until you do.", gMeta.nfiles,
            gMeta.droppedFiles ? " (first 64 shown)" : "");
    Tell(msg);
}

static void PlayFile(int row)
{
    int rc;
    ReadOptions();
    gCancel = 0;
    gEnv.confirm_big = (row == gConfirmRow);
    gConfirmRow = -1;
    Busy(1);
    rc = mcf_play_file(&gEnv, gSearch.hits[gItem].identifier, &gMeta, row,
                       gUrls);
    Busy(0);
    gEnv.confirm_big = 0;
    if (!gSkin) LSetDrawingMode(false, gList);   /* gList is NULL in skin mode */
    SetFileRow(row);                       /* hint -> fact */
    if (!gSkin) LSetDrawingMode(true, gList);
    ListInval();
    if (rc == 0)
    {
        Say("Done.\n");
        if (gEnv.g3note[0] != 0) Tell(gEnv.g3note);   /* (0.6.1) */
        else Tell("Opened in QuickTime Player. Press Play there.");
        return;
    }
    if (gEnv.need_confirm) gConfirmRow = row; /* status says "Play again" */
    if (gSkin) { mcu_set_confirm(&gCtl, gEnv.need_confirm); SkinFlush(); }
    SysBeep(10);
}

static void DoBack(void)
{
    if (gListMode != 1) return;
    gListMode = 0;
    gConfirmRow = -1;
    FillResults(gItem);
    UpdateButtons();
    Tell("Pick an item and click Play to see its videos.");
}

static void DoPlay(void)
{
    int row = SelectedRow();
    if (row < 0)
    {
        SysBeep(10);
        Tell(gListMode ? "Pick a file in the list first."
                       : "Pick an item in the list first.");
        return;
    }
    if (gListMode == 0) OpenItem(row);
    else PlayFile(row);
}

static void DoSearchBusy(int more)
{
    Busy(1);
    if (more && gListMode != 0) { Busy(0); return; }
    DoSearch(more);
    Busy(0);
    UpdateButtons();
}

/* ==================================================================
   events
   ================================================================== */

static pascal OSErr AEQuit(const AppleEvent *e, AppleEvent *r, long refcon)
{
#pragma unused(e, r, refcon)
    gQuitAsk = 1;              /* (0.5s) the loop decides (DoQuit) */
    return noErr;
}

static pascal OSErr AEIgnore(const AppleEvent *e, AppleEvent *r, long refcon)
{
#pragma unused(e, r, refcon)
    return noErr;
}

static void InstallAEHandlers(void)
{
    (void)AEInstallEventHandler(kCoreEventClass, kAEOpenApplication,
                                NewAEEventHandlerUPP(AEIgnore), 0, false);
    (void)AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments,
                                NewAEEventHandlerUPP(AEIgnore), 0, false);
    (void)AEInstallEventHandler(kCoreEventClass, kAEPrintDocuments,
                                NewAEEventHandlerUPP(AEIgnore), 0, false);
    (void)AEInstallEventHandler(kCoreEventClass, kAEQuitApplication,
                                NewAEEventHandlerUPP(AEQuit), 0, false);
    /* (0.6) debug dumps for the unattended guest run (GUEST_STEPS_06.md) */
    (void)AEInstallEventHandler('MCdb', 'dump',
                                NewAEEventHandlerUPP(AEDump), 0, false);
}

/* ==================================================================
   (0.6) THE SKIN: the Toolbox layer of the skinned window
   ==================================================================
   Pixels: mc_skin.c / mc_layout.c paint into the 32-bit GWorld gGW
   (xRGB, big-endian, any rowBytes). Text: QuickDraw runs (mc_ui_runs)
   drawn into the same GWorld, then TextEdit's search field (its inPort
   IS the GWorld, clipped to the white field interior). SkinFlush copies
   what changed to the window with CopyBits. Behaviour: mc_ui.c.
   Port convention: the window is the current port; anything that draws
   into the GWorld goes through PortGW() ... PortWin(). */

static int  StreamPass(void);
static void SkinOsEvent(EventRecord *ev);

#define kFieldL 20            /* TextEdit's view: inside the white field */
#define kFieldT 34
#define kFieldR 374
#define kFieldB 50
#define kFieldMax 255         /* gTerms is 256                           */

static short gFontHead = 0, gFontUI = 1, gFontSmall = 1, gFontBtn = 0;
static short gFontText = 0;   /* (F11) MC Garamond Text 12 (FOND 280), else Geneva */
static int   gLayoutMode = 1;  /* (F12) MC_LAYOUT_COMPACT / MC_LAYOUT_LARGE, picked once in SkinOpen (mo_layout_pick) */
static short gFontMono = 4;   /* (F11) Monaco: the LCD */
static int   gTextFound = 0, gTextFromApp = 0;
static short gFontTest[3];    /* MC Garamond, Hoefler Text, Palatino     */
static short gChainId[4];
static char  gFontHeadName[40] = "Geneva (no serif found)";
static short gAppRes = -1;
static int   gMcgFromApp = 0;
static McRun gRuns[200];
static McUi  gDemo;           /* the 'MCdb'/'dump' scenes (12 KB)        */
static char  gSmooth[64] = "font smoothing: not asked";
static MenuHandle gMenuApple = NULL, gMenuFile = NULL, gMenuEdit = NULL;
static unsigned long gLastClick = 0;
static Point gLastPt;

static const char *const kHeadChain[4] =
    { "Apple Garamond", "MC Garamond", "Hoefler Text", "Palatino" };

static void PortGW(void)  { SetGWorld(gGW, NULL); }
static void PortWin(void) { if (gWin != NULL) SetGWorld((CGrafPtr)gWin, gWinDev); }

/* (0.7) TextEdit's view inside the white field: kFieldL.. (0.6), or
   beside the source pop-up (mc_ui_wrect) when there are sources */
static void FieldRect(Rect *r)
{
    static McUi u;
    McRect k;
    if (gNSrc <= 0) { SetRect(r, kFieldL, kFieldT, kFieldR, kFieldB); return; }
    u.src_label[0] = 'x';
    mc_ui_wrect(&u, W_FIELD, &k);
    SetRect(r, (short)(k.l + 8), (short)(k.t + 3), (short)(k.r - 8), (short)(k.b - 3));
}

static void AddCopy(short l, short t, short r, short b)
{
    if (l < 0) l = 0;
    if (t < 0) t = 0;
    if (r > mc_ui_win_w()) r = mc_ui_win_w();
    if (b > mc_ui_win_h()) b = mc_ui_win_h();
    if (r <= l || b <= t) return;
    if (gCopy.right <= gCopy.left || gCopy.bottom <= gCopy.top)
        SetRect(&gCopy, l, t, r, b);
    else
    {
        if (l < gCopy.left) gCopy.left = l;
        if (t < gCopy.top) gCopy.top = t;
        if (r > gCopy.right) gCopy.right = r;
        if (b > gCopy.bottom) gCopy.bottom = b;
    }
}

static short FontNamed(const char *name)
{
    Str255 p;
    short  id = 0;
    CToPStr(name, p);
    GetFNum(p, &id);
    return id;
}

/* the heading chain, the UI fonts, and where MC Garamond came from */
static void SkinFonts(void)
{
    int    i;
    Str255 p;
    Handle h;
    gFontHead = 0;
    for (i = 0; i < 4; i++)
    {
        gChainId[i] = FontNamed(kHeadChain[i]);
        if (gChainId[i] != 0 && gFontHead == 0)
        {
            gFontHead = gChainId[i];
            strcpy(gFontHeadName, kHeadChain[i]);
        }
    }
    if (gFontHead == 0) gFontHead = applFont;
    gFontTest[0] = gChainId[1];
    gFontTest[1] = gChainId[2];
    gFontTest[2] = gChainId[3];
    /* (0.6.1) rows, search field, hint and checkbox labels in Geneva (0.6
       used Charcoal, heavy on the guest); button labels in Charcoal, PLAIN
       (no synthetic bold), as standard OS 9 buttons: MC_F_BTN. GetFNum
       gives 0 when "Charcoal" is absent: 0 is the system font itself.
       (The host mock-ups are DejaVu stand-ins.) No style leaked:
       SkinDrawRuns sets font, size, face and mode before every run. */
    gFontBtn = FontNamed("Charcoal");
    gFontSmall = FontNamed("Geneva");
    if (gFontSmall == 0) gFontSmall = applFont;
    gFontUI = gFontSmall;
    /* (F11) MC Garamond Text (FOND/sfnt 280, the regular-width face) for every UI text but the LCD; Geneva
       when it is missing. The Font Manager finds it in this application's resource fork like 279. */
    gFontText = FontNamed("MC Garamond Text");
    gTextFound = (gFontText != 0);
    gFontText = mo_text_font(gFontText, gFontSmall);   /* (F11) Geneva when 280 is missing */
    gFontUI = gFontText;
    gFontBtn = gFontText;
    gFontMono = FontNamed("Monaco");
    if (gFontMono == 0) gFontMono = 4;
    CToPStr("MC Garamond Text", p);
    SetResLoad(false);
    h = GetNamedResource('FOND', p);
    SetResLoad(true);
    gTextFromApp = (h != NULL && HomeResFile(h) == gAppRes);
    CToPStr("MC Garamond", p);
    SetResLoad(false);
    h = GetNamedResource('FOND', p);
    SetResLoad(true);
    gMcgFromApp = (h != NULL && HomeResFile(h) == gAppRes);
}

/* (0.6.1) IsAntiAliasedTextEnabled is a QuickDraw-text call (Mac OS 8.5
   and later), exported by InterfaceLib; 0.6 asked AppearanceLib for it and
   got -2802 (cfragNoSymbolErr: the library is there, the symbol is not).
   Looked up by name so no library is added to the project; if it is not
   there either, the line just says "n/a" (no error number in the log). */
typedef pascal Boolean (*McAAProc)(SInt16 *minSize);
static void SkinSmoothing(void)
{
    static const char *const libs[2] = { "InterfaceLib", "AppearanceLib" };
    CFragConnectionID conn;
    Ptr               mainAddr, sym = NULL;
    Str255            lib, name, errName;
    CFragSymbolClass  cls;
    SInt16            minSize = 0;
    OSErr             err = -1;
    int               i;
    CToPStr("IsAntiAliasedTextEnabled", name);
    for (i = 0; i < 2 && (err != noErr || sym == NULL); i++)
    {
        sym = NULL;
        CToPStr(libs[i], lib);
        err = GetSharedLibrary(lib, kPowerPCCFragArch, kFindCFrag, &conn,
                               &mainAddr, errName);
        if (err != noErr)
            err = GetSharedLibrary(lib, kPowerPCCFragArch, kReferenceCFrag,
                                   &conn, &mainAddr, errName);
        if (err == noErr) err = FindSymbol(conn, name, &sym, &cls);
    }
    if (err != noErr || sym == NULL)
    {
        strcpy(gSmooth, "font smoothing: n/a");
        return;
    }
    if (((McAAProc)sym)(&minSize))
        sprintf(gSmooth, "font smoothing: ON at %d pt and up", (int)minSize);
    else
        strcpy(gSmooth, "font smoothing: OFF");
}

static short RoleFont(int role, short *face)
{
    *face = 0;
    switch (role)
    {
    case MC_F_TITLE: case MC_F_HEAD: return gFontHead;
    case MC_F_UIBOLD: *face = bold; return gFontUI;
    case MC_F_UI: return gFontUI;
    case MC_F_BTN: return gFontBtn;   /* (F11) MC Garamond Text, plain (Geneva if missing) */
    case MC_F_MONO: return gFontMono; /* (F11) the LCD: Monaco */
    case MC_F_LCDB: *face = bold; return gFontSmall;
    case MC_F_TEST_MCG:  return gFontTest[0] ? gFontTest[0] : applFont;
    case MC_F_TEST_HOEF: return gFontTest[1] ? gFontTest[1] : applFont;
    case MC_F_TEST_PAL:  return gFontTest[2] ? gFontTest[2] : applFont;
    default: return gFontSmall;
    }
}

/* the text runs of the dirty rect, into the GWorld (port = GWorld) */
static void SkinDrawRuns(int n, const Rect *dirty)
{
    int      i;
    RGBColor c;
    for (i = 0; i < n; i++)
    {
        const McRun *u = &gRuns[i];
        Rect   clip, box;
        char   buf[130];
        short  len, face, w, x;
        SetRect(&box, u->box.l, u->box.t, u->box.r, u->box.b + (u->emboss ? 1 : 0));
        if (!SectRect(&box, dirty, &clip)) continue;
        ClipRect(&clip);
        TextFont(RoleFont(u->role, &face));
        TextSize(u->size);
        TextFace(face);
        TextMode(srcOr);
        len = (short)strlen(u->text);
        memcpy(buf, u->text, (size_t)len);
        w = (short)(u->box.r - u->box.l);
        if (TextWidth(buf, 0, len) > w)
            (void)TruncText(w, buf, &len, u->trunc == MC_TR_MIDDLE ? truncMiddle : truncEnd);
        x = u->box.l;
        if (u->align == MC_AL_CENTER) x = (short)(u->box.l + (w - TextWidth(buf, 0, len)) / 2);
        if (u->align == MC_AL_RIGHT) x = (short)(u->box.r - TextWidth(buf, 0, len));
        if (u->emboss)
        {
            c.red = c.green = 0xEC00; c.blue = 0xEE00;
            RGBForeColor(&c);
            MoveTo(x, (short)(u->base + 1));
            DrawText(buf, 0, len);
        }
        c.red = (unsigned short)(u->rgb[0] * 257);
        c.green = (unsigned short)(u->rgb[1] * 257);
        c.blue = (unsigned short)(u->rgb[2] * 257);
        RGBForeColor(&c);
        MoveTo(x, u->base);
        DrawText(buf, 0, len);
    }
    c.red = c.green = c.blue = 0;
    RGBForeColor(&c);
    TextFace(0);
}

static void FontTestInfo(char *i1, char *i2)
{
    sprintf(i1, "Heading chain -> %s (id %d); MC Garamond id %d%s",
            gFontHeadName, (int)gFontHead, (int)gChainId[1],
            gChainId[1] ? (gMcgFromApp ? ", from the app" : ", NOT from the app") : "");
    sprintf(i2, "Apple Garamond %d, Hoefler Text %d, Palatino %d (0 = none); %s",
            (int)gChainId[0], (int)gChainId[2], (int)gChainId[3], gSmooth);
}

/* paint ui (or the font test) inside d into the GWorld */
static void SkinPaint(const McUi *ui, int fontTest, const McRect *d)
{
    PixMapHandle pm = GetGWorldPixMap(gGW);
    McCanvas     cv;
    Rect         dr, fr, sect;
    RGBColor     black = { 0, 0, 0 }, white = { 0xFFFF, 0xFFFF, 0xFFFF };
    int          n;
    char         i1[160], i2[200];
    CGrafPtr     savePort;
    GDHandle     saveDev;

    GetGWorld(&savePort, &saveDev);
    if (!LockPixels(pm)) return;
    mc_canvas_init(&cv, (unsigned char *)GetPixBaseAddr(pm),
                   (long)((**pm).rowBytes & 0x3FFF), mc_ui_win_w(), mc_ui_win_h());
    if (fontTest)
    {
        mc_demo_font_render(&cv, d);
        FontTestInfo(i1, i2);
        n = mc_demo_font_runs(d, i1, i2, gRuns, 200);
    }
    else
    {
        mc_ui_render(ui, &cv, d);
        n = mc_ui_runs(ui, d, gRuns, 200);
    }
    if (!fontTest && ui == &gCtl.ui) PosterBlit();   /* (1.0) the cached poster */
    SetRect(&dr, d->l, d->t, d->r, d->b);
    PortGW();
    RGBForeColor(&black);
    RGBBackColor(&white);
    SkinDrawRuns(n, &dr);
    FieldRect(&fr);
    if (!fontTest && ui == &gCtl.ui && !ui->draw_field_text && gTE != NULL
        && SectRect(&fr, &dr, &sect))
    {
        ClipRect(&fr);
        TEUpdate(&fr, gTE);
    }
    ClipRect(&(**pm).bounds);
    SetGWorld(savePort, saveDev);
}

static void SkinCopy(void)
{
    RGBColor black = { 0, 0, 0 }, white = { 0xFFFF, 0xFFFF, 0xFFFF };
    CGrafPtr savePort;
    GDHandle saveDev;
    if (gWin == NULL || gCopy.right <= gCopy.left || gCopy.bottom <= gCopy.top) return;
    GetGWorld(&savePort, &saveDev);
    PortWin();
    RGBForeColor(&black);
    RGBBackColor(&white);
    CopyBits((BitMap *)*GetGWorldPixMap(gGW), &gWin->portBits,
             &gCopy, &gCopy, srcCopy, NULL);
    SetRect(&gCopy, 0, 0, 0, 0);
    SetGWorld(savePort, saveDev);
}

static void SkinFlush(void)
{
    McRect d;
    if (!gSkin || gGW == NULL) return;
    d = gCtl.ui.dirty;
    if (d.l < 0) d.l = 0;
    if (d.t < 0) d.t = 0;
    if (d.r > mc_ui_win_w()) d.r = mc_ui_win_w();
    if (d.b > mc_ui_win_h()) d.b = mc_ui_win_h();
    mc_rect_set(&gCtl.ui.dirty, 0, 0, 0, 0);
    if (d.r > d.l && d.b > d.t)
    {
        SkinPaint(&gCtl.ui, 0, &d);
        AddCopy(d.l, d.t, d.r, d.b);
    }
    SkinCopy();
}

static int SkinItemWidget(short item)
{
    switch (item)
    {
    case kItemSearch: return W_SEARCH;
    case kItemPlay:   return W_PLAY;
    case kItemBack:   return W_BACK;
    case kItemMore:   return W_MORE;
    case kItemStop:   return W_STOP;
    default:          return W_NONE;
    }
}

static void SkinFlash(int w)
{
    unsigned long t;
    if (!gSkin || w == W_NONE) return;
    gCtl.ui.pressed = w;
    mc_ui_sync(&gCtl.ui);
    SkinFlush();
    Delay(8, &t);
    gCtl.ui.pressed = W_NONE;
    mc_ui_sync(&gCtl.ui);
    SkinFlush();
}

/* ---------------- the search field (TextEdit) ---------------- */
static void SkinFieldText(char *s, long max)
{
    long n = 0;
    if (gTE != NULL)
    {
        n = (**gTE).teLength;
        if (n > max - 1) n = max - 1;
        memcpy(s, *(**gTE).hText, (size_t)n);
    }
    s[n] = 0;
}

static void FieldChanged(void)
{
    Rect fr;
    if (gTE == NULL) return;
    HLock((**gTE).hText);
    mcu_set_field(&gCtl, *(**gTE).hText, (long)(**gTE).teLength);
    HUnlock((**gTE).hText);
    FieldRect(&fr);
    AddCopy(fr.left, fr.top, fr.right, fr.bottom);
}

/* TextEdit always draws into the GWorld, clipped to the white field */
static void TEBegin(void)
{
    Rect fr;
    PortGW();
    FieldRect(&fr);
    ClipRect(&fr);
}

static void TEEnd(void)
{
    ClipRect(&(**GetGWorldPixMap(gGW)).bounds);
    PortWin();
    FieldChanged();
}

static void CbTeKey(void *r, int ch, int mods)
{
    short s0, s1, len;
    (void)r; (void)mods;
    if (gTE == NULL) return;
    s0 = (**gTE).selStart; s1 = (**gTE).selEnd; len = (**gTE).teLength;
    TEBegin();
    if (ch == MC_K_HOME) TESetSelect(0, 0, gTE);
    else if (ch == MC_K_END) TESetSelect(len, len, gTE);
    else if (ch == 0x7F)                  /* forward delete */
    {
        if (s0 == s1 && s1 < len) TESetSelect(s0, s0 + 1, gTE);
        TEDelete(gTE);
    }
    else if (ch >= 0x20 && len - (s1 - s0) >= kFieldMax) SysBeep(1);
    else if (ch >= 0x20 || ch == 0x08 || (ch >= MC_K_LEFT && ch <= MC_K_DOWN))
        TEKey((char)ch, gTE);
    TEEnd();
}

static void CbTeEdit(void *r, int act)
{
    (void)r;
    if (gTE == NULL) return;
    TEBegin();
    switch (act)
    {
    case MC_ACT_CUT:  TECut(gTE);  (void)ZeroScrap(); (void)TEToScrap(); break;
    case MC_ACT_COPY: TECopy(gTE); (void)ZeroScrap(); (void)TEToScrap(); break;
    case MC_ACT_PASTE:
        (void)TEFromScrap();
        if ((**gTE).teLength - ((**gTE).selEnd - (**gTE).selStart)
            + TEGetScrapLength() <= kFieldMax) TEPaste(gTE);
        else SysBeep(1);
        break;
    case MC_ACT_SELALL: TESetSelect(0, 32767, gTE); break;
    }
    TEEnd();
}

static void CbTeFocus(void *r, int on)
{
    (void)r;
    if (gTE == NULL) return;
    TEBegin();
    if (on) TEActivate(gTE); else TEDeactivate(gTE);
    TEEnd();
}

/* while TEClick tracks a drag-selection (it draws into the window port):
   keep serving; save and restore the port around the poll */
static pascal Boolean SkinClickLoop(TEPtr te)
{
    CGrafPtr p;
    GDHandle g;
    (void)te;
    GetGWorld(&p, &g);
    (void)mcs_poll();
    SetGWorld(p, g);
    return true;
}

/* ---------------- the controller's requests ---------------- */
static void CbSearch(void *r, int more) { (void)r; DoSearchBusy(more); }
static void CbPlay(void *r)   { (void)r; DoPlay(); }
static void CbBack(void *r)   { (void)r; DoBack(); }
static void CbCancel(void *r) { (void)r; gConfirmRow = -1; }
static void CbFlash(void *r, int w) { (void)r; SkinFlash(w); }

/* Stop: during a transfer as 0.5u's CbIdle (cancel; end the stream after
   it), otherwise as 0.5u's Stop button (DoStopStreaming) */
static void CbStop(void *r)
{
    (void)r;
    if (gBusy)
    {
        gCancel = 1;
        if (mcs_streaming()) gStopStream = 1;
    }
    else DoStopStreaming();
}

/* Quit: during a transfer as 0.5u's Quit Apple event (cancel, then the
   loop's DoQuit decides); otherwise DoQuit = mcs_quit's rules */
static int CbQuit(void *r)
{
    (void)r;
    if (gBusy) { gQuitAsk = 1; return MCU_QUIT_NOW; }
    return DoQuit();
}

/* ---------------- About ---------------- */
/* About (chosen: its own WaitNextEvent loop, not ModalDialog). Every pass
   does what SkinEventLoop does (same sleep, StreamPass on every event and
   null event), so QuickTime is never starved; update events go to our
   window or the dialog; Return/Enter/Esc/Cmd-. press OK; the dialog's own
   events go through IsDialogEvent/DialogSelect until OK. */
static void SkinAbout(void)
{
    Handle      ditl = NewHandleClear(2);
    DialogPtr   d;
    Rect        b, scr = qd.screenBits.bounds;
    Str255      title;
    short       item = 0, left, top, hit;
    EventRecord ev;
    DialogPtr   dd;
    int         moved = 0, done = 0, ch;
    if (ditl == NULL) return;
    AddItem(ditl, 128, 300, 148, 370, ctrlItem + btnCtrl, "OK");
    AddItem(ditl,  14,  20,  32, 370, statText, "Classic Media Center " MC_VERSION_FULL);
    AddItem(ditl,  36,  20,  52, 370, statText, "by smithwicks-red");
    AddItem(ditl,  56,  20,  72, 370, statText, "http://smithwicks.freeshell.org");
    AddItem(ditl,  84,  20, 118, 370, statText,
            "MC Garamond is based on EB Garamond (SIL Open Font License)");
    if (mcv_note(MC_VARIANT_G3, gCpuG3, gHasAltivec) == MCV_NOTE_G3_ON_G4)   /* (0.8) */
        AddItem(ditl, 126, 20, 148, 290, statText, "G3 build on a G4");
    else if (mcv_note(MC_VARIANT_G3, gCpuG3, gHasAltivec) == MCV_NOTE_G4_ON_G3)
        AddItem(ditl, 126, 20, 148, 290, statText, "G4 build on a G3: the G3 build plays better.");
    left = (short)((scr.right - scr.left - 390) / 2);
    top = (short)((scr.bottom - scr.top - 160) / 3);
    SetRect(&b, left, top, left + 390, top + 160);
    CToPStr("About Classic Media Center", title);
    d = NewDialog(NULL, &b, title, true, dBoxProc, (WindowPtr)-1L, false, 0, ditl);
    if (d == NULL) return;
    (void)SetDialogDefaultItem(d, 1);
    (void)item;
    while (!done && !gQuit)
    {
        if (!WaitNextEvent(everyEvent, &ev, mcs_sleep(moved, 15), NULL))
        {
            OSTLS_CollectEntropy();
            moved = StreamPass();
            continue;
        }
        if (ev.what == updateEvt && (WindowPtr)ev.message == (WindowPtr)gWin)
            DoUpdate(gWin);
        else if (ev.what == kHighLevelEvent) (void)AEProcessAppleEvent(&ev);
        else if (ev.what == osEvt) SkinOsEvent(&ev);
        else if (ev.what == keyDown || ev.what == autoKey)
        {
            ch = (int)(ev.message & charCodeMask);
            if (ch == 13 || ch == 3 || ch == 27
                || (ch == '.' && (ev.modifiers & cmdKey) != 0))
                done = 1;
        }
        else if (IsDialogEvent(&ev))
        {
            if (DialogSelect(&ev, &dd, &hit) && dd == d && hit == 1) done = 1;
        }
        moved = StreamPass();
    }
    DisposeDialog(d);
    PortWin();
}

/* ==================================================================
   (0.7) sources: the Source menu (skin and 256-colour dialog), the
   skin's two pop-ups (PopUpMenuSelect), "Media Center Prefs" beside
   the app (source= / sub= lines, mcp_prefs_text / mcp_prefs_apply)
   ================================================================== */
#define kMenuSource 131
#define kMenuPopup  200
#define kPrefsFileName "Media Center Prefs"
static MenuHandle gMenuSource = NULL;

static void SrcCollect(void)
{
    int i;
    gNSrc = 0;
    for (i = 0; i < mcp_count() && gNSrc < MCU_SRC_MAX; i++)
    {
        const McProvider *p = mcp_at(i);
        if (p == NULL || (p->flags & MCP_F_TEST) != 0) continue;
        gSrcProv[gNSrc++] = p;
    }
}

static int SrcIndex(void)
{
    int i;
    for (i = 0; i < gNSrc; i++) if (gSrcProv[i] == mcp_current()) return i;
    return -1;
}

/* an item whose text is literal (names may hold / ; ( ! < ^) */
static void AppendLiteral(MenuHandle m, const char *text, char key)
{
    Str255 p;
    char   t[8];
    if (key != 0) sprintf(t, "x/%c", key); else strcpy(t, "x");
    CToPStr(t, p);
    AppendMenu(m, p);
    CToPStr(text, p);
    SetMenuItemText(m, CountMenuItems(m), p);
}

static void LogOnly(const char *s)
{
    if (gLog) { fputs(s, gLog); fflush(gLog); }
}

static void SavePrefs(void)
{
    FSSpec app, spec;
    Str255 pname;
    short  ref;
    long   n;
    char   text[512];
    OSErr  err;
    if (GetAppSpec(&app) != 0) return;
    mcp_prefs_text(text, (long)sizeof text);
    n = (long)strlen(text);                                  /* (0.8) depth16= order= ... only when not the default */
    (void)mo_prefs_text(&gOpts, MC_VARIANT_G3, text + n, (long)sizeof text - n);
    n = (long)strlen(text);                                   /* (1.0) */
    (void)mo_prefs10_text(&gOpts, text + n, (long)sizeof text - n);
    CToPStr(kPrefsFileName, pname);
    err = FSMakeFSSpec(app.vRefNum, app.parID, pname, &spec);
    if (err == fnfErr) err = FSpCreate(&spec, 'ttxt', 'TEXT', smSystemScript);
    if (err != noErr) return;
    if (FSpOpenDF(&spec, fsRdWrPerm, &ref) != noErr) return;
    n = (long)strlen(text);
    (void)FSWrite(ref, &n, text);   /* (F5) SetEOF even after a failed/partial write */
    (void)SetEOF(ref, n);
    FSClose(ref);
}

/* (F10 R10#5) "Disk:Folder:" -> vRefNum + dirID (0 = it is a folder) */
static int ResolveFolderCb(void *ref, const char *path, short *vref, long *dir)
{
    FSSpec     fs;
    Str255     p;
    CInfoPBRec pb;
    (void)ref;
    if (strlen(path) > 255) return -1;
    CToPStr(path, p);
    if (FSMakeFSSpec(0, 0, p, &fs) != noErr) return -1;
    memset(&pb, 0, sizeof pb);
    pb.dirInfo.ioNamePtr = fs.name;
    pb.dirInfo.ioVRefNum = fs.vRefNum;
    pb.dirInfo.ioDrDirID = fs.parID;
    pb.dirInfo.ioFDirIndex = 0;
    if (PBGetCatInfoSync(&pb) != noErr || (pb.dirInfo.ioFlAttrib & ioDirMask) == 0) return -1;
    *vref = fs.vRefNum;
    *dir = pb.dirInfo.ioDrDirID;
    return 0;
}

static void LoadPrefs(void)
{
    FSSpec app, spec;
    Str255 pname;
    short  ref;
    long   n;
    char   text[512], line[200];
    mo_defaults(&gOpts, MC_VARIANT_G3);                      /* (0.8) */
    if (GetAppSpec(&app) != 0) return;
    CToPStr(kPrefsFileName, pname);
    if (FSMakeFSSpec(app.vRefNum, app.parID, pname, &spec) != noErr) return;
    if (FSpOpenDF(&spec, fsRdPerm, &ref) != noErr) return;
    n = (long)sizeof(text) - 1;
    (void)FSRead(ref, &n, text);
    FSClose(ref);
    if (n < 0) n = 0;
    text[n] = 0;
    (void)mo_prefs_apply(&gOpts, text);                      /* (0.8) */
    gDlNote = mo_dlfolder_resolve(&gOpts, ResolveFolderCb, NULL) < 0;   /* (F10 R10#5) gone: the default */
    gEnv.dl_set = gOpts.dlref; gEnv.dl_vref = gOpts.dlvref; gEnv.dl_dir = gOpts.dldir;
    if (mcp_prefs_apply(text) == 0)
    {
        sprintf(line, "Prefs: source %.40s%s%.60s.\n", mcp_current()->name,
                mcp_sub_count(mcp_current()) > 1 ? ", collection " : "",
                mcp_sub_count(mcp_current()) > 1
                ? mcp_sub_name(mcp_current(), mcp_sub_current(mcp_current())) : "");
        LogOnly(line);
    }
}

/* the Source menu: the sources (Cmd-1..), then the collections */
static void SrcMenuBuild(void)
{
    const McProvider *p = mcp_current();
    Str255 t;
    int    i, n = mcp_sub_count(p), cur = SrcIndex();
    if (gMenuSource == NULL)
    {
        CToPStr("Source", t);
        gMenuSource = NewMenu(kMenuSource, t);
        if (gMenuSource == NULL) return;
        InsertMenu(gMenuSource, 0);
        DrawMenuBar();
    }
    while (CountMenuItems(gMenuSource) > 0) DeleteMenuItem(gMenuSource, 1);
    for (i = 0; i < gNSrc; i++)
    {
        AppendLiteral(gMenuSource, gSrcProv[i]->name, (char)(i < 9 ? '1' + i : 0));
        CheckItem(gMenuSource, (short)(i + 1), i == cur);
    }
    if (n > 1)
    {
        CToPStr("(-", t);
        AppendMenu(gMenuSource, t);
        for (i = 0; i < n && i < MCU_SUB_MAX; i++)
        {
            AppendLiteral(gMenuSource, mcp_sub_name(p, i), 0);
            CheckItem(gMenuSource, (short)(gNSrc + 2 + i), i == mcp_sub_current(p));
        }
    }
}

static void SrcMenuState(int busy)
{
    short i, n;
    if (gMenuSource == NULL) return;
    n = CountMenuItems(gMenuSource);
    for (i = 1; i <= n; i++)
        if (busy || i == gNSrc + 1) DisableItem(gMenuSource, i); else EnableItem(gMenuSource, i);
}


/* ==================================================================
   (0.8) Options menu: Thousands of colours while playing (both
   builds); in the G3 build, or on a G3, also smooth/sharp renditions
   first and the decoder skip level (stored in "Media Center Prefs";
   the decoder does not read it yet: mc_opts.h). Check marks, no dialogs.
   ================================================================== */
#define kMenuOptions 132
#define kOptDepth   1
#define kOptSmooth  3
#define kOptSharp   4
#define kOptSkipAuto  6
#define kOptSkipNever 7
static MenuHandle gMenuOpt = NULL;

static int OptFull(void)
{
    return MC_VARIANT_G3;               /* (fix 5) the G4 build never reorders */
}

static void ApplyOpts(void)
{
    mc_set_smooth(mo_smooth_active(&gOpts, MC_VARIANT_G3, gCpuG3));
}

static void OptMenuMarks(void)
{
    if (gMenuOpt == NULL) return;
    CheckItem(gMenuOpt, kOptDepth, gOpts.depth16 != 0);
    if (!OptFull()) return;
    CheckItem(gMenuOpt, kOptSmooth, gOpts.smooth != 0);
    CheckItem(gMenuOpt, kOptSharp, gOpts.smooth == 0);
    CheckItem(gMenuOpt, kOptSkipAuto, gOpts.skip_never == 0);
    CheckItem(gMenuOpt, kOptSkipNever, gOpts.skip_never != 0);
}

static void OptMenuBuild(void)
{
    Str255 t;
    if (gMenuOpt != NULL) return;
    CToPStr("Options", t);
    gMenuOpt = NewMenu(kMenuOptions, t);
    if (gMenuOpt == NULL) return;
    AppendLiteral(gMenuOpt, "Thousands of Colours While Playing", 0);      /* 1 */
    if (OptFull())
    {
        CToPStr("(-", t);
        AppendMenu(gMenuOpt, t);                                          /* 2 */
        AppendLiteral(gMenuOpt, "Smooth Renditions First", 0);            /* 3 */
        AppendLiteral(gMenuOpt, "Sharp Renditions First", 0);             /* 4 */
        CToPStr("(-", t);
        AppendMenu(gMenuOpt, t);                                          /* 5 */
        AppendLiteral(gMenuOpt, "Decoder Frame Skip: Auto", 0);           /* 6 */
        AppendLiteral(gMenuOpt, "Decoder Frame Skip: Never", 0);          /* 7 */
    }
    InsertMenu(gMenuOpt, 0);
    DrawMenuBar();
    OptMenuMarks();
}

static void OptMenuPick(short item)
{
    char line[80];
    switch (item)
    {
    case kOptDepth:
        gOpts.depth16 = !gOpts.depth16;
        DepthEvent(gOpts.depth16 ? MCD_EV_ENABLE : MCD_EV_DISABLE, 0);
        break;
    case kOptSmooth:  gOpts.smooth = 1; break;
    case kOptSharp:   gOpts.smooth = 0; break;
    case kOptSkipAuto:  gOpts.skip_never = 0; break;
    case kOptSkipNever: gOpts.skip_never = 1; break;
    default: return;
    }
    ApplyOpts();
    OptMenuMarks();
    SavePrefs();
    sprintf(line, "Options: depth16 %s, order %s, decoder skip %s.\n",
            gOpts.depth16 ? "on" : "off", gOpts.smooth ? "smooth" : "sharp",
            gOpts.skip_never ? "never" : "auto");
    LogOnly(line);
}

/* launch: the build's name on the LCD's detail line, once the CPU is
   known; a G4 build on a G3 says (once, remembered in the prefs file)
   that the G3 build plays better. A status line, never an alert. */
static void ShowVariantNote(void)
{
    char t[100];
    int  note = mcv_note(MC_VARIANT_G3, gCpuG3, gHasAltivec);
    mcv_banner(MC_VARIANT_G3, gCpuG3, gHasAltivec, t, (long)sizeof t);
    if (note == MCV_NOTE_G4_ON_G3 && !gOpts.hint_shown)
    {
        gOpts.hint_shown = 1;
        SavePrefs();
        Say("%s\n", MCV_HINT_G4_ON_G3);
        if (gSkin) mcu_detail(&gCtl, MCV_HINT_G4_ON_G3);
        return;
    }
    {
        char d[120];
        sprintf(d, "Classic Media Center %s", t);
        Say("%s\n", d);
        if (gSkin) mcu_detail(&gCtl, d);
    }
}

/* dialog: the "Search ..." label above the field */
static void SrcLabel(void)
{
    short  type;
    Handle h;
    Rect   r;
    Str255 p;
    char   t[100];
    const McProvider *pr = mcp_current();
    int    n = mcp_sub_count(pr);
    if (gDlg == NULL) return;
    mcu_source_placeholder(pr->key, pr->name, n > 1 ? mcp_sub_name(pr, mcp_sub_current(pr)) : "",
                           t, (long)sizeof t - 1);
    strcat(t, ":");
    CToPStr(t, p);
    GetDialogItem(gDlg, kItemLabel, &type, &h, &r);
    SetDialogItemText(h, p);
}

/* the user changed the source or collection (any window) */
static void SrcChanged(void)
{
    char line[160];
    const McProvider *p = mcp_current();
    gSearch.count = 0;
    gListMode = 0;
    gItem = -1;
    gConfirmRow = -1;
    gPage = 1;
    gTerms[0] = 0;
    SrcMenuBuild();
    SavePrefs();
    if (!gSkin && gDlg != NULL)
    {
        ClearList();
        SrcLabel();
        UpdateButtons();
        Tell(mcp_sub_count(p) > 1 ? "Press Return to browse the collection, or type words."
                                  : "Type a word or two and press Return.");
    }
    sprintf(line, "Source: %.40s%s%.60s.\n", p->name, mcp_sub_count(p) > 1 ? " / " : "",
            mcp_sub_count(p) > 1 ? mcp_sub_name(p, mcp_sub_current(p)) : "");
    LogOnly(line);
}

/* skin: the controller's collections from the registry */
static void SkinSubs(void)
{
    static const char *names[MCU_SUB_MAX];
    const McProvider *p = mcp_current();
    int i, n = mcp_sub_count(p);
    if (n > MCU_SUB_MAX) n = MCU_SUB_MAX;
    for (i = 0; i < n; i++) names[i] = mcp_sub_name(p, i);
    mcu_set_subs(&gCtl, n, names, mcp_sub_current(p));
}

/* skin: the controller's source = the registry's (launch, prefs, hook) */
static void SkinSyncSource(void)
{
    mcu_set_source(&gCtl, SrcIndex());
    SkinSubs();
}

static void CbSource(void *r, int src, int sub)
{
    (void)r;
    if (src >= 0 && src < gNSrc)
    {
        (void)mcp_select(gSrcProv[src]->key);
        SkinSubs();
    }
    if (sub >= 0) (void)mcp_sub_select(mcp_current(), sub);
    SrcChanged();
}

/* Source menu item / Cmd-digit (both windows) */
static void SrcMenuPick(short item)
{
    int i = item - 1, j = item - gNSrc - 2;
    const McProvider *p = mcp_current();
    if (gBusy || mcs_streaming()) return;   /* (F5) */
    if (i >= 0 && i < gNSrc)
    {
        if (gSkin) (void)mcu_pick_source(&gCtl, i);
        else if (gSrcProv[i] != p) { (void)mcp_select(gSrcProv[i]->key); SrcChanged(); }
    }
    else if (j >= 0 && j < mcp_sub_count(p))
    {
        if (gSkin) (void)mcu_pick_sub(&gCtl, j);
        else if (j != mcp_sub_current(p)) { (void)mcp_sub_select(p, j); SrcChanged(); }
    }
}

/* skin: a pop-up was clicked (W_SOURCE / W_SUB): the Toolbox pop-up
   menu at the control, the current item over it */
static void SkinPopup(int w)
{
    MenuHandle m;
    Str255     p;
    McRect     k;
    Point      pt;
    long       mr = 0;
    int        i, n = mcu_popup_count(&gCtl, w), cur = mcu_popup_current(&gCtl, w);
    p[0] = 0;
    m = n > 0 ? NewMenu(kMenuPopup, p) : NULL;
    if (m != NULL)
    {
        for (i = 0; i < n; i++) AppendLiteral(m, mcu_popup_name(&gCtl, w, i), 0);
        if (cur >= 0) CheckItem(m, (short)(cur + 1), true);
        InsertMenu(m, -1);                   /* hierMenu: where pop-ups live */
        mc_ui_wrect(&gCtl.ui, w, &k);
        PortWin();
        pt.h = k.l;
        pt.v = k.t;
        LocalToGlobal(&pt);
        mr = PopUpMenuSelect(m, pt.v, pt.h, (short)(cur >= 0 ? cur + 1 : 1));
        DeleteMenu(kMenuPopup);
        DisposeMenu(m);
    }
    (void)mcu_popup_done(&gCtl, w, (short)(mr >> 16) == kMenuPopup ? (int)(mr & 0xFFFF) - 1 : -1);
    SkinFlush();
}

/* ---------------- menus ---------------- */
#define kMenuApple 128
#define kMenuFile  129
#define kMenuEdit  130

/* =====================================================================
   (1.0) Classic Media Center 1.0: details panel + posters, Preferences,
   About (brushed metal), Credits, Help, Internet Config links, the
   new menus. Mac-only; portable halves in mc_poster.c / mc_core.c /
   mc_opts.c / mc_layout.c (host-tested, test10). NEEDS-GUEST: all of it.
   ===================================================================== */
#define kTextHelp   129            /* 'TEXT' 129: the Help text (optional)  */
#define kPictAbout  200            /* 'PICT' 200: the About art (D3)        */

/* (F10) one poster-style job = the portable state machine + the shell's
   running-fetch state. gPoJob = the poster; gMeJob = (R10#16) the NASA
   duration (metadata.json), run by the same rules (settle, cancel, never
   while a transfer/stream/our film is running) */
typedef struct PoJob
{
    McPoster mp;
    char     url[MPO_URLMAX];          /* the running fetch          */
    int      run;                      /* 1 = PosterPump must fetch  */
    int      cancel;                   /* reselected / blocked       */
} PoJob;
static PoJob     gPoJob, gMeJob;
static PoJob    *gPoCur = NULL;            /* the job whose mcf_get runs */
#define gPoster  (gPoJob.mp)
static int       gPosterSel = -2;          /* row the panel shows        */
static int       gPosterMode = -1;         /* gListMode of that row      */
static int       gMeRow = -1;              /* hit the duration job is for */
static Handle    gPosterData = NULL;       /* the answer, <= 64 KB + 1   */
static long      gPosterLen = 0;
static short     gOptBase10 = 0;           /* first 1.0 item in Options  */

/* ---- poster platform half ---- */
static int PoStart(void *r, const char *url, long max)
{
    PoJob *j = (PoJob *)r;
    (void)max;
    if (strlen(url) >= sizeof j->url) return -1;
    strcpy(j->url, url);
    j->run = 1;
    j->cancel = 0;
    return 0;
}
static void PoCancel(void *r) { PoJob *j = (PoJob *)r; j->cancel = 1; j->run = 0; }

/* (F10 R10#1) a local bounded copy (mc_copy is static in mc_core.c) */
static void CopyTo(char *dst, const char *src, long max)
{
    long n = (long)strlen(src);
    if (max <= 0) return;
    if (n >= max) n = max - 1;
    memcpy(dst, src, (size_t)n);
    dst[n] = 0;
}

/* QuickTime GraphicsImporter from a handle data ref, drawn ONCE into a
   168x112 GWorld at screen depth (0), letterboxed on #1E1E1C */
static int PoDecode0(void *r, const unsigned char *d, long n, void **img)
{
    Handle      h = NULL, ref = NULL;
    ComponentInstance gi = NULL;
    GWorldPtr   gw = NULL;
    Rect        nat, box, dst;
    CGrafPtr    sp;
    GDHandle    sd;
    RGBColor    ground = { 0x1E1E, 0x1E1E, 0x1C1C };
    long        w, hh, sw, sh;
    int         ok = 0;
    (void)r;
    *img = NULL;
    if (PtrToHand(d, &h, n) != noErr) return -1;
    if (PtrToHand(&h, &ref, (long)sizeof(Handle)) != noErr) { DisposeHandle(h); return -1; }
    {   /* (F10 R10#10) data ref extension 'fnam' = "poster.jpg": QuickTime picks
           the JPEG importer by the file name instead of trying every importer.
           Any failure: back to the plain handle data ref (the 1.0 path). */
        unsigned long ah[2];
        Str255        nm;
        CToPStr("poster.jpg", nm);
        ah[0] = 8UL + (unsigned long)nm[0] + 1UL;
        ah[1] = 0x666E616DUL;                          /* 'fnam' */
        if (PtrAndHand(ah, ref, 8L) != noErr || PtrAndHand(nm, ref, (long)nm[0] + 1L) != noErr)
            SetHandleSize(ref, (long)sizeof(Handle));
    }
    if (GetGraphicsImporterForDataRef(ref, HandleDataHandlerSubType, &gi) == noErr && gi != NULL
        && GraphicsImportGetNaturalBounds(gi, &nat) == noErr)
    {
        SetRect(&box, 0, 0, MC_POSTER_W, MC_POSTER_H);
        w = nat.right - nat.left; hh = nat.bottom - nat.top;
        if (w > 0 && hh > 0 && NewGWorld(&gw, 0, &box, NULL, NULL, 0) == noErr)
        {
            sw = MC_POSTER_W; sh = (hh * MC_POSTER_W) / w;       /* fit, letterbox */
            if (sh > MC_POSTER_H) { sh = MC_POSTER_H; sw = (w * MC_POSTER_H) / hh; }
            SetRect(&dst, (short)((MC_POSTER_W - sw) / 2), (short)((MC_POSTER_H - sh) / 2),
                    (short)((MC_POSTER_W - sw) / 2 + sw), (short)((MC_POSTER_H - sh) / 2 + sh));
            GetGWorld(&sp, &sd);
            if (LockPixels(GetGWorldPixMap(gw)))
            {
                SetGWorld(gw, NULL);
                RGBBackColor(&ground);
                EraseRect(&box);
                GraphicsImportSetGWorld(gi, gw, NULL);
                GraphicsImportSetBoundsRect(gi, &dst);
                ok = GraphicsImportDraw(gi) == noErr;
                UnlockPixels(GetGWorldPixMap(gw));
            }
            SetGWorld(sp, sd);
        }
    }
    if (gi != NULL) CloseComponent(gi);
    DisposeHandle(ref);
    DisposeHandle(h);
    if (!ok) { if (gw != NULL) DisposeGWorld(gw); return -1; }
    *img = gw;
    return 0;
}
/* (F11 F3) decode with a short log line: bytes in, ms, result */
static int PoDecode(void *r, const unsigned char *d, long n, void **img)
{
    unsigned long t0 = (unsigned long)TickCount();
    int           rc = PoDecode0(r, d, n, img);
    char          lg[100];
    sprintf(lg, "Poster: decode %ld bytes -> %s in %lu ms\n", n, rc == 0 ? "image" : "FAILED (fallback art)",
            ((unsigned long)TickCount() - t0) * 1000UL / 60UL);
    LogOnly(lg);
    return rc;
}
static void PoRelease(void *r, void *img) { (void)r; if (img != NULL) DisposeGWorld((GWorldPtr)img); }

/* mcf_get body sink: keep at most 64 KB */
static int PoBody(void *ref, const unsigned char *p, unsigned long n)
{
    (void)ref;
    if (gPoCur->cancel) return -1;
    if (gPosterLen + (long)n > MPO_MAX_BYTES) { gPosterLen = MPO_MAX_BYTES + 1; return -1; }
    BlockMoveData(p, *gPosterData + gPosterLen, (long)n);
    gPosterLen += (long)n;
    return 0;
}

/* (F10 R10#4) the fetch's idle: never freezes the app. Any pending click or
   key ends the fetch (the event stays queued for the main loop; the job goes
   back to SETTLING, mpo_cancelled); a film/transfer/stream starting ends it
   too. Otherwise update / activate / os / Apple events are served like
   CbIdle does, so the window repaints and QuickTime is polled. (The per-stage
   timeout is McfEnv.timeout_ticks = MPO_STAGE_TICKS: the smallest hook.) */
static int PoIdle(void *r, int busy)
{
    EventRecord ev;
    (void)r; (void)busy;
    if (gPoCur->cancel || mpo_block_wanted(gBusy, mcs_streaming(), mcd_playing(&gDepth))) return 1;
    if (EventAvail(mDownMask | keyDownMask | autoKeyMask, &ev)) return 1;
    OSTLS_CollectEntropy();
    (void)mcs_poll();
    DepthBackgroundPoll();
    if (WaitNextEvent(updateMask | activMask | osMask | highLevelEventMask, &ev, 0, NULL))
        SkinBusyEvent(&ev);
    mcu_idle(&gCtl, (unsigned long)TickCount());
    SkinFlush();
    return gPoCur->cancel;
}

/* one cooperative fetch of a job (the machine said "run") */
static void PoRun(PoJob *j)
{
    McfEnv e;
    int    rc;
    if (gPosterData == NULL) gPosterData = NewHandle(MPO_MAX_BYTES + 1L);
    if (gPosterData == NULL) { mpo_done(&j->mp, 0, NULL, 0); return; }
    gPosterLen = 0;
    e = gEnv;                                  /* the app's env ... */
    e.idle = PoIdle;                           /* ... with the quiet, event-serving idle */
    e.timeout_ticks = MPO_STAGE_TICKS;         /* 8 s per stage, not 30 s */
    gPoCur = j;
    {   /* (F11 F3) the host only: the URL's query string can carry addresses */
        char host[48], lg[140];
        mpo_url_host(j->url, host, (int)sizeof host);
        sprintf(lg, "Poster: fetch %s %s (%s)\n", j == &gMeJob ? "meta" : "image", host, mcp_current()->key);
        LogOnly(lg);
    }
    HLock(gPosterData);
    rc = mcf_get(&e, j->url, (HC_BodyProc)PoBody, NULL);
    gPoCur = NULL;
    if (j->cancel) { HUnlock(gPosterData); LogOnly("Poster: cancelled (reselected)\n"); return; }       /* reselected: the machine moved on */
    if (rc == MCF_ERR_CANCEL)                              /* (F10 R10#2) a click/key/blocked: SETTLING again */
    {
        LogOnly("Poster: cancelled (click, key or a film started)\n");
        HUnlock(gPosterData);
        mpo_cancelled(&j->mp, (unsigned long)TickCount());
        return;
    }
    if (gPosterLen <= MPO_MAX_BYTES) (*gPosterData)[gPosterLen] = 0;      /* the metadata parser wants a C string */
    {
        char lg[100];
        if (rc == 0) sprintf(lg, "Poster: %ld bytes received\n", gPosterLen);
        else sprintf(lg, "Poster: fallback art (fetch failed, error %d, %ld bytes)\n", rc, gPosterLen);
        LogOnly(lg);
    }
    mpo_done(&j->mp, rc == 0, (const unsigned char *)*gPosterData, gPosterLen);
    HUnlock(gPosterData);
}

/* (F10 R10#16) NASA: the duration of the selected row, once known */
static int MeDecode(void *r, const unsigned char *d, long n, void **img) { (void)r; return mpo_dur_decode(d, n, img); }
static void MeRelease(void *r, void *img) { (void)r; (void)img; }

static void DurApply(void)
{
    McUi *ui = &gCtl.ui;
    long  d;
    if (mpo_state(&gMeJob.mp) != MPO_SHOWN || gListMode != 0) return;
    if (gMeRow < 0 || gMeRow >= gSearch.count || gSearch.prov != MCP_ID_NASA) return;
    d = mpo_dur_of(mpo_image(&gMeJob.mp));
    if (d <= 0 || gSearch.hits[gMeRow].dur_s > 0) return;
    gSearch.hits[gMeRow].dur_s = d;
    { char lg[80]; sprintf(lg, "Details: row %d duration %ld s (NASA metadata)\n", gMeRow, d); LogOnly(lg); }
    if (gMeRow < ui->nrows) { mc_dur_fmt(d, ui->rows[gMeRow].size); mc_ui_dirty(ui, W_LIST); }
    if (gMeRow == gPosterSel) { mc_meta_line1(0, d, 0, 0, ui->det_meta1, sizeof ui->det_meta1); mc_ui_dirty(ui, W_DETAILS); }
}

/* from the idle path (SkinNull): at most one fetch per pass */
static void PosterPump(void)
{
    unsigned long now = (unsigned long)TickCount();
    int           blocked = mpo_block_wanted(gBusy, mcs_streaming(), mcd_playing(&gDepth));  /* (F10 R10#3) */
    int           st;
    mpo_set_blocked(&gPoster, blocked, now);
    mpo_set_blocked(&gMeJob.mp, blocked, now);
    mpo_idle(&gPoster, now);
    if (gPoJob.run) { gPoJob.run = 0; PoRun(&gPoJob); return; }
    st = mpo_state(&gPoster);
    if (st == MPO_SETTLING || st == MPO_FETCHING) return;   /* the poster first */
    mpo_idle(&gMeJob.mp, now);
    if (gMeJob.run) { gMeJob.run = 0; PoRun(&gMeJob); }
    DurApply();
}

/* the poster URL of a row (the panel follows the selected row) */
static void PosterUrlOf(int row, char *u)
{
    const McHit *h;
    u[0] = 0;
    if (gListMode == 1) row = gItem;           /* files share the item's poster */
    if (row < 0 || row >= gSearch.count) return;
    h = &gSearch.hits[row];
    switch (gSearch.prov)
    {
    case MCP_ID_YOUTUBE:   (void)mpo_url_yt(h->identifier, u, MPO_URLMAX); break;
    case MCP_ID_PEERTUBE:
    {
        char host[80];
        const char *s = strchr(h->identifier, '/');
        long k = s ? (long)(s - h->identifier) : 0;
        if (k <= 0 || k >= (long)sizeof host) return;
        memcpy(host, h->identifier, (size_t)k); host[k] = 0;
        (void)mpo_url_pt(host, mcpt_thumb(row), u, MPO_URLMAX);
        break;
    }
    case MCP_ID_NASA: (void)mpo_url_nasa(h->identifier, "", u, MPO_URLMAX); break;
    default:          (void)mpo_url_ia(h->identifier, u, MPO_URLMAX); break;
    }
}

static int MarkOfDot(int dot)
{
    switch (dot)
    {
    case MC_DOT_OK:       return MC_MARK_NOW;
    case MC_DOT_OK_GUESS: return MC_MARK_NOW_GUESS;
    case MC_DOT_WARN:     return MC_MARK_STUTTER;
    case MC_DOT_HEAVY:    return MC_MARK_HEAVY;
    default:              return MC_MARK_NO;
    }
}

/* fill the details panel for the selected row; start its poster */
static void DetailsSync(void)
{
    McUi *ui = &gCtl.ui;
    int   row = mcu_selected(&gCtl), dot;
    char  u[MPO_URLMAX];
    if (row == gPosterSel && gListMode == gPosterMode) return;
    gPosterSel = row; gPosterMode = gListMode;
    ui->det_title[0] = ui->det_meta1[0] = ui->det_meta2[0] = 0;
    ui->det_desc[0][0] = ui->det_desc[1][0] = ui->det_mark[0] = 0;
    ui->det_dot = 0;
    if (row >= 0 && row < ui->nrows)
    {
        CopyTo(ui->det_title, ui->rows[row].text, (long)sizeof ui->det_title);
        if (gListMode == 1 && row < gMeta.nfiles)
        {
            const McFile *f = &gMeta.files[row];
            mc_meta_line1(0, f->dur_s, f->width, f->height, ui->det_meta1, sizeof ui->det_meta1);
            mc_meta_line2(f->format, 0, f->size, ui->det_meta2, sizeof ui->det_meta2);
            mc_ui_wrap2(gMeta.title, mc_ui_desc_cols(), ui->det_desc[0], ui->det_desc[1], (int)sizeof ui->det_desc[0]);
        }
        else if (row < gSearch.count)
        {
            mc_meta_line1(0, gSearch.hits[row].dur_s, 0, 0, ui->det_meta1, sizeof ui->det_meta1);
            if (ui->det_meta1[0] == 0 && gSearch.prov == MCP_ID_NASA) mc_dur_or_dash(0L, ui->det_meta1);   /* (F10 R10#16) "-" until known */
            mc_ui_wrap2(gSearch.hits[row].author, mc_ui_desc_cols(), ui->det_desc[0], ui->det_desc[1], (int)sizeof ui->det_desc[0]);
        }
        dot = mc_ui_row_dot(&ui->rows[row]);
        if (dot)
        {
            ui->det_dot = (unsigned char)dot;
            mc_mark_line(MarkOfDot(dot), gCpuG3 || (MC_VARIANT_G3 && !gHasAltivec),
                         ui->det_mark, sizeof ui->det_mark);
        }
    }
    PosterUrlOf(row, u);
    {   /* (F11 F3) duration source + value of the row, cache hit / evict, fallback reason */
        long h0 = gPoster.hits, e0 = gPoster.evictions;
        char lg[120];
        if (row >= 0 && row < ui->nrows)
        {
            long ds = (gListMode == 1 && row < gMeta.nfiles) ? gMeta.files[row].dur_s
                    : (row < gSearch.count ? gSearch.hits[row].dur_s : 0L);
            if (ds > 0) sprintf(lg, "Details: row %d duration %ld s (%s)\n", row, ds, gListMode == 1 ? "file list" : mcp_current()->key);
            else sprintf(lg, "Details: row %d duration unknown (%s)\n", row, gListMode == 1 ? "file list" : mcp_current()->key);
            LogOnly(lg);
        }
        mpo_select(&gPoster, row >= 0 ? u : "", TickCount());
        if (gPoster.hits > h0) LogOnly("Poster: cache hit\n");
        if (gPoster.evictions > e0) LogOnly("Poster: cache evict (oldest)\n");
        if (row >= 0 && u[0] == 0) LogOnly("Poster: no poster URL for this row (fallback art)\n");
        else if (row >= 0 && !gOpts.posters) LogOnly("Poster: off in Preferences (fallback art)\n");
    }
    u[0] = 0; gMeRow = -1;                     /* (F10 R10#16) NASA: the duration beside the poster */
    if (gListMode == 0 && gSearch.prov == MCP_ID_NASA && row >= 0 && row < gSearch.count
        && gSearch.hits[row].dur_s <= 0)
    {
        (void)mpo_url_nasa_meta(gSearch.hits[row].identifier, u, MPO_URLMAX);
        gMeRow = row;
    }
    mpo_select(&gMeJob.mp, u, TickCount());
    mc_ui_dirty(ui, W_DETAILS);
}

/* (F10 R10#9) forget what the panel shows: a new page, a new file list or a
   probe that changed a row at the same index must not keep the stale
   title, verdict or poster */
static void DetailsReset(void)
{
    McUi *ui = &gCtl.ui;
    gPosterSel = -2;
    gMeRow = -1;
    if (!gSkin) return;
    ui->det_title[0] = ui->det_meta1[0] = ui->det_meta2[0] = 0;
    ui->det_desc[0][0] = ui->det_desc[1][0] = ui->det_mark[0] = 0;
    ui->det_dot = 0;
    mc_ui_dirty(ui, W_DETAILS);
}

/* the panel's poster state -> McUi; after SkinPaint the shell copies the
   cached GWorld over the poster rect (PosterBlit) */
static void PosterState(void)
{
    McUi *ui = &gCtl.ui;
    int   st = mpo_state(&gPoster), want;
    want = st == MPO_SHOWN ? MC_PST_IMAGE
         : (st == MPO_SETTLING || st == MPO_FETCHING) ? MC_PST_LOADING : MC_PST_FALLBACK;
    if (want != ui->poster) { ui->poster = want; mc_ui_dirty(ui, W_DETAILS); }
}

static void PosterBlit(void)
{
    GWorldPtr pg = (GWorldPtr)mpo_image(&gPoster);
    Rect      s, d;
    McRect    p;
    if (pg == NULL || gGW == NULL || gCtl.ui.poster != MC_PST_IMAGE) return;
    mc_ui_poster_rect(&p);
    SetRect(&s, 0, 0, MC_POSTER_W, MC_POSTER_H);
    SetRect(&d, p.l, p.t, p.r, p.b);
    if (!LockPixels(GetGWorldPixMap(pg))) return;
    CopyBits((BitMap *)*GetGWorldPixMap(pg), (BitMap *)*GetGWorldPixMap(gGW), &s, &d, srcCopy, NULL);
    UnlockPixels(GetGWorldPixMap(pg));
}

static void PosterInit(void)
{
    McPosterOps ops;
    memset(&gPoJob, 0, sizeof gPoJob);
    memset(&gMeJob, 0, sizeof gMeJob);
    ops.ref = &gPoJob; ops.start = PoStart; ops.cancel = PoCancel;
    ops.decode = PoDecode; ops.release = PoRelease;
    mpo_init(&gPoster, &ops);
    mpo_enable(&gPoster, gOpts.posters);
    ops.ref = &gMeJob; ops.decode = MeDecode; ops.release = MeRelease;   /* (F10 R10#16) */
    mpo_init(&gMeJob.mp, &ops);
}

/* ---- Internet Config links ---- */
static void OpenURL(const char *url)
{
    ICInstance ic;
    long       s = 0, e = (long)strlen(url);
    Str255     hint;
    hint[0] = 0;
    if ((long)ICStart != kUnresolvedCFragSymbolAddress && ICStart(&ic, 'SWMC') == noErr)
    {
        OSStatus err = ICLaunchURL(ic, hint, url, e, &s, &e);
        (void)ICStop(ic);
        if (err == noErr) return;
    }
    SysBeep(1);
    UIStatus("Internet Config is not installed: open the link in your browser.");
}

/* ---- prefs (1.0) ---- */
static void Opts10Apply(void)
{
    gCtl.ui.dl_first = gOpts.dl_first;     /* the 0.8 code paths read these */
    gCtl.ui.insecure = gOpts.insecure;
    gEnv.dl_set = gOpts.dlref;                 /* (F10 R10#5) the Downloads folder is real */
    gEnv.dl_vref = gOpts.dlvref;
    gEnv.dl_dir = gOpts.dldir;
    mpo_enable(&gPoster, gOpts.posters);
    mc_ui_dirty(&gCtl.ui, W_DETAILS);
    ApplyOpts();
    OptMenuMarks();
}

/* FSSpec of a folder (vRefNum, dirID) -> "Disk:Folder:Sub:". 0 = ok;
   -1 = refused (a path over 255 characters, or the chain did not reach the
   disk): out is "" and never a volume-less relative path (F10 R10#5) */
static int FolderPath(short vref, long dir, char *out, long max)
{
    CInfoPBRec pb;
    Str255     name;
    char       t[256], s[256];
    int        root = 0;
    t[0] = 0;
    if (max > 0) out[0] = 0;
    while (dir != 0)
    {
        memset(&pb, 0, sizeof pb);
        pb.dirInfo.ioNamePtr = name;
        pb.dirInfo.ioVRefNum = vref;
        pb.dirInfo.ioDrDirID = dir;
        pb.dirInfo.ioFDirIndex = -1;
        if (PBGetCatInfoSync(&pb) != noErr) return -1;
        if ((long)name[0] + 1 + (long)strlen(t) >= (long)sizeof s) return -1;
        memcpy(s, name + 1, name[0]); s[name[0]] = ':'; s[name[0] + 1] = 0;
        strcat(s, t); strcpy(t, s);
        if (dir == 2) { root = 1; break; }     /* fsRtDirID: the disk */
        dir = pb.dirInfo.ioDrParID;
    }
    if (!root || (long)strlen(t) >= max || !mo_dlfolder_valid(t)) return -1;
    strcpy(out, t);
    return 0;
}

/* Navigation Services folder chooser, StandardFile fallback (pick any
   file inside the folder) */
static int ChooseFolder(char *out, long max, short *ovref, long *odir)
{
    if (NavServicesAvailable())   /* (1.0 guest fix) UI 3.4: macro, checks NavLibraryVersion itself */
    {
        NavReplyRecord   rep;
        NavDialogOptions opt;
        FSSpec           fs;
        AEKeyword        kw;
        DescType         got;
        Size             sz;
        CInfoPBRec       pb;
        int              ok = 0;
        (void)NavGetDefaultDialogOptions(&opt);
        if (NavChooseFolder(NULL, &rep, &opt, NULL, NULL, NULL) == noErr && rep.validRecord)
        {
            if (AEGetNthPtr(&rep.selection, 1, typeFSS, &kw, &got, &fs, (Size)sizeof fs, &sz) == noErr)
            {
                memset(&pb, 0, sizeof pb);
                pb.dirInfo.ioNamePtr = fs.name;
                pb.dirInfo.ioVRefNum = fs.vRefNum;
                pb.dirInfo.ioDrDirID = fs.parID;
                if (PBGetCatInfoSync(&pb) == noErr
                    && FolderPath(fs.vRefNum, pb.dirInfo.ioDrDirID, out, max) == 0)
                { *ovref = fs.vRefNum; *odir = pb.dirInfo.ioDrDirID; ok = 1; }
            }
            (void)NavDisposeReply(&rep);
        }
        return ok;
    }
    {
        StandardFileReply sf;
        SFTypeList        tl;
        StandardGetFile(NULL, -1, tl, &sf);
        if (!sf.sfGood) return 0;
        if (FolderPath(sf.sfFile.vRefNum, sf.sfFile.parID, out, max) != 0) return 0;
        *ovref = sf.sfFile.vRefNum; *odir = sf.sfFile.parID;
        return 1;
    }
}

/* the modal loop of the 1.0 dialogs: like SkinAbout, QuickTime is never
   starved (StreamPass every pass) */
static short DlgLoop(DialogPtr d, short cancelItem)
{
    EventRecord ev;
    DialogPtr   dd;
    short       hit;
    int         moved = 0, ch;
    while (!gQuit)
    {
        if (!WaitNextEvent(everyEvent, &ev, mcs_sleep(moved, 15), NULL))
        {
            OSTLS_CollectEntropy();
            moved = StreamPass();
            continue;
        }
        moved = StreamPass();
        if (ev.what == updateEvt && (WindowPtr)ev.message == (WindowPtr)gWin) { DoUpdate(gWin); continue; }
        if (ev.what == kHighLevelEvent) { (void)AEProcessAppleEvent(&ev); continue; }
        if (ev.what == keyDown || ev.what == autoKey)
        {
            ch = (int)(ev.message & charCodeMask);
            if (ch == 13 || ch == 3) return 1;
            if (ch == 27 || (ch == '.' && (ev.modifiers & cmdKey) != 0)) return cancelItem;
        }
        if (IsDialogEvent(&ev) && DialogSelect(&ev, &dd, &hit) && dd == d) return hit;
    }
    return cancelItem;
}

/* (F11) Appearance controls draw in the system font; SetControlFontStyle (looked up by name like
   IsAntiAliasedTextEnabled, so no library is added) gives them MC Garamond Text 12. 1 = done. */
typedef pascal OSErr (*McCtlFontProc)(ControlHandle c, const ControlFontStyleRec *s);
static McCtlFontProc gCtlFontProc = NULL;
static int           gCtlFontTried = 0;
static int CtlFontText(ControlHandle c)
{
    ControlFontStyleRec fs;
    if (!gTextFound || c == NULL) return 0;
    if (!gCtlFontTried)
    {
        static const char *const libs[3] = { "InterfaceLib", "AppearanceLib", "ControlsLib" };
        CFragConnectionID conn; Ptr ma, sym = NULL; Str255 lib, nm, en; CFragSymbolClass cls; int i;
        gCtlFontTried = 1;
        CToPStr("SetControlFontStyle", nm);
        for (i = 0; i < 3 && sym == NULL; i++)
        {
            CToPStr(libs[i], lib);
            if (GetSharedLibrary(lib, kPowerPCCFragArch, kReferenceCFrag, &conn, &ma, en) == noErr
                && FindSymbol(conn, nm, &sym, &cls) != noErr) sym = NULL;
        }
        gCtlFontProc = (McCtlFontProc)sym;
        LogOnly(sym != NULL ? "Dialogs: controls in MC Garamond Text (body size of the layout).\n"
                            : "Dialogs: SetControlFontStyle not found; controls keep the system font.\n");
    }
    if (gCtlFontProc == NULL) return 0;
    memset(&fs, 0, sizeof fs);
    fs.flags = (short)(kControlUseFontMask | kControlUseSizeMask);
    fs.font = gFontText; fs.size = (short)mc_ui_body_pt();
    return (*gCtlFontProc)(c, &fs) == noErr;
}

static DialogPtr DlgNew(Handle ditl, const char *t, short w, short h)
{
    Rect   b, scr = qd.screenBits.bounds;
    Str255 title;
    short  l = (short)((scr.right - scr.left - w) / 2), tp = (short)((scr.bottom - scr.top - h) / 3 + 20);
    DialogPtr d;
    SetRect(&b, l, tp, l + w, tp + h);
    CToPStr(t, title);
    d = NewDialog(NULL, &b, title, false, movableDBoxProc, (WindowPtr)-1L, false, 0, ditl);   /* (F11) hidden: fonts first */
    if (d != NULL)
    {
        short n, i, ty; Handle ih; Rect ir;
        SetPort(d);
        TextFont(gFontText); TextSize((short)mc_ui_body_pt()); TextFace(0);   /* static text draws in the port's font (Compact 12, Large 14) */
        n = (short)(**(short **)ditl + 1);
        for (i = 1; i <= n; i++)
        {
            GetDialogItem(d, i, &ty, &ih, &ir);
            if ((ty & 0x7C) == ctrlItem) (void)CtlFontText((ControlHandle)ih);
        }
        ShowWindow(d);
    }
    return d;
}

static void DlgCheck(DialogPtr d, short item, int on)
{
    short t; Handle h; Rect r;
    GetDialogItem(d, item, &t, &h, &r);
    SetControlValue((ControlHandle)h, (short)(on != 0));
}
static int DlgGet(DialogPtr d, short item)
{
    short t; Handle h; Rect r;
    GetDialogItem(d, item, &t, &h, &r);
    return GetControlValue((ControlHandle)h) != 0;
}
static void DlgText(DialogPtr d, short item, const char *s)
{
    short t; Handle h; Rect r; Str255 p;
    GetDialogItem(d, item, &t, &h, &r);
    CToPStr(s, p);
    SetDialogItemText(h, p);
}

/* (F12) the Window-size button: a pop-up menu of Automatic / Large / Compact at the button (as SkinPopup) */
static void PrefsWinPopup(DialogPtr d, short item, int *pref)
{
    MenuHandle m;
    Str255     p;
    short      t; Handle h; Rect r; Point pt;
    long       mr;
    int        i;
    GetDialogItem(d, item, &t, &h, &r);
    p[0] = 0;
    m = NewMenu(kMenuPopup, p);
    if (m == NULL) return;
    for (i = 0; i < 3; i++) AppendLiteral(m, mo_winsize_name(i), 0);
    CheckItem(m, (short)(*pref + 1), true);
    InsertMenu(m, -1);
    SetPort(d);
    pt.h = r.left; pt.v = r.top;
    LocalToGlobal(&pt);
    mr = PopUpMenuSelect(m, pt.v, pt.h, (short)(*pref + 1));
    DeleteMenu(kMenuPopup);
    DisposeMenu(m);
    if ((short)(mr >> 16) == kMenuPopup && (mr & 0xFFFF) >= 1 && (mr & 0xFFFF) <= 3)
    {
        Str255 ts;
        *pref = (int)(mr & 0xFFFF) - 1;
        CToPStr(mo_winsize_name(*pref), ts);
        SetControlTitle((ControlHandle)h, ts);
    }
}

/* Preferences (Edit > Preferences... Cmd-;): standard Platinum movable
   modal dialog. Items: 1 OK, 2 Cancel, 3-7 checkboxes, 8 folder path,
   9 Choose..., 10 "Downloads folder:", 11 "Window size", 12 its pop-up button.
   (F12) geometry and the body size come from mc_dlg_geom (Compact 12 pt / Large 14 pt). */
static void DoPrefs(void)
{
    Handle    ditl = NewHandleClear(2);
    DialogPtr d;
    McOpts    o = gOpts;
    McDlgGeom g;
    short     hit;
    char      path[256];
    short     pv = 0;
    long      pd = 0;
    int       lock = !mo_choose_allowed(gBusy, mcs_streaming());   /* (F10 R10#7) */
    if (ditl == NULL || gBusy) return;
    mc_dlg_geom(MC_DLG_PREFS, mc_ui_layout_mode(), MC_VARIANT_G3, &g);
#define PIT(k) g.it[k].t, g.it[k].l, g.it[k].b, g.it[k].r
    AddItem(ditl, PIT(PI_OK), ctrlItem + btnCtrl, "OK");
    AddItem(ditl, PIT(PI_CANCEL), ctrlItem + btnCtrl, "Cancel");
    AddItem(ditl, PIT(PI_C0), ctrlItem + chkCtrl, MC_PREFS_C0);
    AddItem(ditl, PIT(PI_C1), ctrlItem + chkCtrl, MC_PREFS_C1);
    AddItem(ditl, PIT(PI_C2), ctrlItem + chkCtrl, MC_PREFS_C2);
    AddItem(ditl, PIT(PI_C3), ctrlItem + chkCtrl, MC_PREFS_C3);
    AddItem(ditl, PIT(PI_C4), ctrlItem + chkCtrl, MC_VARIANT_G3 ? MC_PREFS_C4 : "");
    AddItem(ditl, PIT(PI_FOLDER), statText, "");
    AddItem(ditl, PIT(PI_CHOOSE), ctrlItem + btnCtrl, "Choose\311");
    AddItem(ditl, PIT(PI_FLABEL), statText, MC_PREFS_FLABEL);
    AddItem(ditl, PIT(PI_WLABEL), statText, MC_PREFS_WLABEL);
    AddItem(ditl, PIT(PI_WBTN), ctrlItem + btnCtrl, mo_winsize_name(o.winsize));
#undef PIT
    d = DlgNew(ditl, "Preferences", g.w, g.h);
    if (d == NULL) return;
    (void)SetDialogDefaultItem(d, 1);
    (void)SetDialogCancelItem(d, 2);
    if (!MC_VARIANT_G3) HideDialogItem(d, 7);
    if (lock)
    {   /* (F10 R10#7) the chooser would starve the stream: say why */
        short t; Handle hh; Rect rr;
        GetDialogItem(d, 9, &t, &hh, &rr);
        HiliteControl((ControlHandle)hh, 255);
        DlgText(d, 10, "Downloads folder (locked while streaming):");
    }
    for (;;)
    {
        DlgCheck(d, 3, o.dl_first); DlgCheck(d, 4, o.insecure); DlgCheck(d, 5, !o.smooth);
        DlgCheck(d, 6, o.posters);  DlgCheck(d, 7, o.depth16);
        DlgText(d, 8, o.dlfolder[0] ? o.dlfolder : "Media Center Downloads (beside the application)");
        hit = DlgLoop(d, 2);
        if (hit == 1 || hit == 2) break;
        if (hit == 3) o.dl_first = !DlgGet(d, 3);
        if (hit == 4) o.insecure = !DlgGet(d, 4);
        if (hit == 5) o.smooth = DlgGet(d, 5);
        if (hit == 6) o.posters = !DlgGet(d, 6);
        if (hit == 7) o.depth16 = !DlgGet(d, 7);
        if (hit == 12) PrefsWinPopup(d, 12, &o.winsize);
        if (hit == 9 && !lock)
        {
            path[0] = 0;
            if (ChooseFolder(path, (long)sizeof path, &pv, &pd))
            { strcpy(o.dlfolder, path); o.dlref = 1; o.dlvref = pv; o.dldir = pd; }
            else if (path[0] == 0) { SysBeep(1); UIStatus("That folder cannot be used: its path is too long."); }
        }
    }
    DisposeDialog(d);
    PortWin();
    if (hit == 1)
    {
        int wchg = o.winsize != gOpts.winsize;
        gOpts = o;
        Opts10Apply();
        SavePrefs();
        if (wchg) UIStatus("The new window size takes effect the next time Media Center opens.");
    }
}

/* Credits / Help: a Platinum window, TextEdit + a scroll bar, OK */
static void TextWindow(const char *title, const char *text, Handle res, const McDlgGeom *dg)
{
    Rect          b, scr = qd.screenBits.bounds, vr, sr, okr;
    Str255        t;
    WindowPtr     win;
    TEHandle      te;
    ControlHandle sb, ok;
    EventRecord   ev;
    WindowPtr     ww;
    ControlHandle hc;
    Point         pt;
    short         w = dg->w, h = dg->h;
    short         part, l = (short)((scr.right - scr.left - dg->w) / 2), tp = (short)((scr.bottom - scr.top - dg->h) / 3 + 20);
    short         lines, vis, top = 0, nt;
    int           done = 0, moved = 0;
    SetRect(&b, l, tp, l + w, tp + h);
    CToPStr(title, t);
    win = NewCWindow(NULL, &b, t, true, movableDBoxProc, (WindowPtr)-1L, false, 0);
    if (win == NULL) return;
    SetPort(win);
    TextFont(gFontText); TextSize((short)dg->body_pt);          /* (F12) MC Garamond Text, Compact 12 / Large 14 */
    SetRect(&vr, dg->it[TW_VIEW].l, dg->it[TW_VIEW].t, dg->it[TW_VIEW].r, dg->it[TW_VIEW].b);
    te = TENew(&vr, &vr);
    if (te == NULL) { DisposeWindow(win); PortWin(); return; }
    if (res != NULL) { HLock(res); TESetText(*res, GetHandleSize(res), te); HUnlock(res); }
    else TESetText(text, (long)strlen(text), te);
    SetRect(&sr, dg->it[TW_SCROLL].l, dg->it[TW_SCROLL].t, dg->it[TW_SCROLL].r, dg->it[TW_SCROLL].b);
    lines = (**te).nLines; vis = (short)((vr.bottom - vr.top) / (**te).lineHeight);
    sb = NewControl(win, &sr, "\p", true, 0, 0, (short)(lines > vis ? lines - vis : 0), scrollBarProc, 0);
    SetRect(&okr, dg->it[TW_OK].l, dg->it[TW_OK].t, dg->it[TW_OK].r, dg->it[TW_OK].b);
    ok = NewControl(win, &okr, "\pOK", true, 0, 0, 1, pushButProc, 0);
    (void)CtlFontText(ok);
    while (!done && !gQuit)
    {
        if (!WaitNextEvent(everyEvent, &ev, mcs_sleep(moved, 15), NULL)) { moved = StreamPass(); continue; }
        moved = StreamPass();
        switch (ev.what)
        {
        case updateEvt:
            if ((WindowPtr)ev.message == win)
            {
                BeginUpdate(win); EraseRect(&win->portRect);
                FrameRect(&vr); TEUpdate(&vr, te); DrawControls(win); EndUpdate(win);
            }
            else if ((WindowPtr)ev.message == (WindowPtr)gWin) DoUpdate(gWin);
            break;
        case keyDown: case autoKey:
            nt = (short)(ev.message & charCodeMask);
            if (nt == 13 || nt == 3 || nt == 27 || (ev.modifiers & cmdKey)) done = 1;
            break;
        case mouseDown:
            part = FindWindow(ev.where, &ww);
            if (ww != win) { SysBeep(1); break; }
            if (part == inDrag) { DragWindow(win, ev.where, &qd.screenBits.bounds); break; }
            if (part != inContent) break;
            SetPort(win);
            pt = ev.where; GlobalToLocal(&pt);
            part = FindControl(pt, win, &hc);
            if (hc == ok && TrackControl(ok, pt, NULL)) done = 1;
            else if (hc == sb && part != 0)
            {
                if (part == kControlIndicatorPart) (void)TrackControl(sb, pt, NULL);
                else
                {
                    nt = GetControlValue(sb);
                    nt = (short)(nt + (part == kControlUpButtonPart ? -1 : part == kControlDownButtonPart ? 1
                                      : part == kControlPageUpPart ? -(vis - 1) : (vis - 1)));
                    SetControlValue(sb, nt);
                }
                nt = GetControlValue(sb);
                TEScroll(0, (short)((top - nt) * (**te).lineHeight), te);
                top = nt;
            }
            break;
        case kHighLevelEvent: (void)AEProcessAppleEvent(&ev); break;
        }
    }
    TEDispose(te);
    DisposeWindow(win);
    PortWin();
}

static void DoCredits(void)
{
    static char buf[1200];
    McDlgGeom   g;
    mc_dlg_geom(MC_DLG_CREDITS, mc_ui_layout_mode(), 0, &g);
    (void)mc_dlg_text(MC_DLG_CREDITS, buf, (long)sizeof buf);
    TextWindow("Credits", buf, NULL, &g);
}
static void DoHelp(void)
{
    static char buf[1200];
    McDlgGeom   g;
    Handle      h = GetResource('TEXT', kTextHelp);
    mc_dlg_geom(MC_DLG_HELP, mc_ui_layout_mode(), 0, &g);
    (void)mc_dlg_text(MC_DLG_HELP, buf, (long)sizeof buf);
    TextWindow("Classic Media Center Help", buf, h, &g);
}

/* About: the only brushed-metal secondary window. 400x270 GWorld, metal
   from mc_skin, art 'PICT' 200 (else the icon motif drawn here), links
   through Internet Config, Credits + OK */
static void DoAbout10(void)
{
    Rect        b, scr = qd.screenBits.bounds, all, art, cr, okr, l1, l2;
    WindowPtr   win;
    GWorldPtr   gw = NULL;
    PixMapHandle pm;
    McCanvas    cv;
    McDlgGeom   g;
    PicHandle   pic;
    Str255      t;
    EventRecord ev;
    WindowPtr   ww;
    Point       pt;
    short       l, tp, cx, bp;
    int         done = 0, moved = 0, credits = 0;
    CGrafPtr    sp;
    GDHandle    sd;
    RGBColor    ink = { 0x1E1E, 0x1E1E, 0x1C1C }, link = { 0x1F1F, 0x4F4F, 0xB8B8 },
                lcd = { 0x2424, 0x3636, 0x1A1A };
    mc_dlg_geom(MC_DLG_ABOUT, mc_ui_layout_mode(), 0, &g);     /* (F12) Compact 400x270 / Large 480x324 */
    bp = g.body_pt; cx = (short)(g.w / 2);
    l = (short)((scr.right - scr.left - g.w) / 2); tp = (short)((scr.bottom - scr.top - g.h) / 3 + 20);
    SetRect(&all, 0, 0, g.w, g.h);
    SetRect(&b, l, tp, l + g.w, tp + g.h);
    SetRect(&art, g.it[AB_ART].l, g.it[AB_ART].t, g.it[AB_ART].r, g.it[AB_ART].b);
    SetRect(&l1, g.it[AB_URL1].l, g.it[AB_URL1].t, g.it[AB_URL1].r, g.it[AB_URL1].b);
    SetRect(&l2, g.it[AB_URL2].l, g.it[AB_URL2].t, g.it[AB_URL2].r, g.it[AB_URL2].b);
    SetRect(&cr, g.it[AB_CREDITS].l, g.it[AB_CREDITS].t, g.it[AB_CREDITS].r, g.it[AB_CREDITS].b);
    SetRect(&okr, g.it[AB_OK].l, g.it[AB_OK].t, g.it[AB_OK].r, g.it[AB_OK].b);
    GetGWorld(&sp, &sd);                       /* (F10 R10#8) port AND device, restored below */
    if (NewGWorld(&gw, 32, &all, NULL, NULL, 0) != noErr) { SkinAbout(); return; }
    win = NewCWindow(NULL, &b, "\pAbout Classic Media Center", true, plainDBox, (WindowPtr)-1L, false, 0);
    if (win == NULL) { DisposeGWorld(gw); return; }
    pm = GetGWorldPixMap(gw);
    while (!done && !gQuit)
    {
        if (LockPixels(pm))
        {
            mc_canvas_init(&cv, (unsigned char *)GetPixBaseAddr(pm), (long)((**pm).rowBytes & 0x3FFF), g.w, g.h);
            pic = GetPicture(kPictAbout);
            mc_dlg_about_render(&g, &cv, pic == NULL);        /* metal, frame, close button, buttons (+ motif when no art) */
            SetGWorld(gw, NULL);
            if (pic != NULL) DrawPicture(pic, &art);
            TextFont(gFontHead); TextSize((short)g.title_pt); RGBForeColor(&lcd);
            MoveTo(g.it[AB_TITLE].l, g.it[AB_TITLE].base); CToPStr("Classic Media Center", t); DrawString(t);
            TextFont(4); TextSize((short)g.mono_pt);                         /* Monaco */
            MoveTo(g.it[AB_VERSION].l, g.it[AB_VERSION].base);
            CToPStr(MC_VARIANT_G3 ? "version 0.9.1 Beta \341 G3 build" : "version 0.9.1 Beta \341 G4 build", t); DrawString(t);
            TextFont(gFontText); TextSize(bp); RGBForeColor(&ink);   /* (F12) body size of the layout */
            CToPStr("by smithwicks-red", t); MoveTo((short)(cx - StringWidth(t) / 2), g.it[AB_BY].base); DrawString(t);
            RGBForeColor(&link); TextFace(underline);
            CToPStr("github.com/smithwicks-red", t); MoveTo((short)(cx - StringWidth(t) / 2), g.it[AB_URL1].base); DrawString(t);
            CToPStr("smithwicks.freeshell.net", t); MoveTo((short)(cx - StringWidth(t) / 2), g.it[AB_URL2].base); DrawString(t);
            TextFace(0); RGBForeColor(&ink); TextSize(bp);
            CToPStr(MC_ABOUT_LIBS, t);
            MoveTo((short)(cx - StringWidth(t) / 2), g.it[AB_LIBS].base); DrawString(t);
            CToPStr(MC_ABOUT_AI, t);
            MoveTo((short)(cx - StringWidth(t) / 2), g.it[AB_AI].base); DrawString(t);
            TextSize(bp); TextFont(gFontText);
            MoveTo((short)((cr.left + cr.right) / 2 - StringWidth("\pCredits") / 2), g.it[AB_CREDITS].base); DrawString("\pCredits");
            MoveTo((short)((okr.left + okr.right) / 2 - StringWidth("\pOK") / 2), g.it[AB_OK].base); DrawString("\pOK");
            SetPort(win);
            CopyBits((BitMap *)*pm, &win->portBits, &all, &all, srcCopy, NULL);
            UnlockPixels(pm);
        }
        SetGWorld(sp, sd);                     /* (F10 R10#8) before any WaitNextEvent / DragWindow */
        for (;;)
        {
            if (!WaitNextEvent(everyEvent, &ev, mcs_sleep(moved, 15), NULL)) { moved = StreamPass(); continue; }
            moved = StreamPass();
            if (ev.what == updateEvt && (WindowPtr)ev.message == win) { BeginUpdate(win); EndUpdate(win); break; }
            if (ev.what == updateEvt && (WindowPtr)ev.message == (WindowPtr)gWin) { DoUpdate(gWin); continue; }
            if (ev.what == kHighLevelEvent) { (void)AEProcessAppleEvent(&ev); continue; }
            if (ev.what == keyDown) { done = 1; break; }
            if (ev.what != mouseDown) continue;
            if (FindWindow(ev.where, &ww) == inDrag || ww != win) { if (ww == win) DragWindow(win, ev.where, &qd.screenBits.bounds); continue; }
            SetPort(win); pt = ev.where; GlobalToLocal(&pt);
            if (pt.v < mc_ui_title_h() && pt.h < 24) { done = 1; break; }
            if (pt.v < mc_ui_title_h()) { DragWindow(win, ev.where, &qd.screenBits.bounds); continue; }
            if (PtInRect(pt, &okr)) { done = 1; break; }
            if (PtInRect(pt, &cr)) { credits = 1; done = 1; break; }
            if (PtInRect(pt, &l1)) OpenURL("https://github.com/smithwicks-red");
            if (PtInRect(pt, &l2)) OpenURL("http://smithwicks.freeshell.net");
        }
    }
    SetGWorld(sp, sd);
    DisposeWindow(win);
    DisposeGWorld(gw);
    PortWin();
    if (credits) DoCredits();
}

/* Copy Link (Cmd-L): the selected film's page */
static void CopyLink(void)
{
    int  row = mcu_selected(&gCtl);
    char u[300];
    if (gListMode == 1) row = gItem;
    if (row < 0 || row >= gSearch.count) { SysBeep(1); return; }
    if (gSearch.prov == MCP_ID_YOUTUBE) sprintf(u, "https://www.youtube.com/watch?v=%.40s", gSearch.hits[row].identifier);
    else if (gSearch.prov == MCP_ID_PEERTUBE || gSearch.prov == MCP_ID_NASA) sprintf(u, "%.200s", gSearch.hits[row].identifier);
    else sprintf(u, "https://archive.org/details/%.200s", gSearch.hits[row].identifier);
    (void)ZeroScrap();
    (void)PutScrap((long)strlen(u), 'TEXT', u);
    UIStatus("Link copied.");
}

static void SkinMenus(void)
{
    Str255 p;
    p[0] = 1; p[1] = 0x14;                     /* the apple */
    gMenuApple = NewMenu(kMenuApple, p);
    CToPStr("About Classic Media Center\311", p); /* MacRoman ellipsis */
    AppendMenu(gMenuApple, p);
    CToPStr("(-", p);
    AppendMenu(gMenuApple, p);
    AppendResMenu(gMenuApple, 'DRVR');
    CToPStr("File", p);
    gMenuFile = NewMenu(kMenuFile, p);
    /* (1.0) File: 1 Search 2 Play 3 Stop 4 Download Selected 5 - 6 Close
       Window 7 - 8 Quit */
    CToPStr("Search/F;Play/P;Stop/.;Download Selected/D;(-;Close Window/W;(-;Quit/Q", p);
    AppendMenu(gMenuFile, p);
    CToPStr("Edit", p);
    gMenuEdit = NewMenu(kMenuEdit, p);
    /* (1.0) + 8 - 9 Copy Link 10 - 11 Preferences... (Cmd-; via SetItemCmd:
       ';' is a separator in AppendMenu strings) */
    CToPStr("Undo/Z;(-;Cut/X;Copy/C;Paste/V;Clear;Select All/A;(-;Copy Link/L;(-;Preferences\311", p);
    AppendMenu(gMenuEdit, p);
    SetItemCmd(gMenuEdit, 11, ';');
    InsertMenu(gMenuApple, 0);
    InsertMenu(gMenuFile, 0);
    InsertMenu(gMenuEdit, 0);
    /* (F11) no application Help menu: our item goes at the end of the system Help menu (Mac OS 8.5+), so
       there is one Help menu. gHelpItem = its index there (the system items come first). */
    gMenuHelp = NULL; gHelpItem = 0;
    if (HMGetHelpMenuHandle(&gMenuHelp) == noErr && gMenuHelp != NULL)
    {
        CToPStr("Classic Media Center Help\311/?", p);
        AppendMenu(gMenuHelp, p);
        gHelpItem = (short)CountMenuItems(gMenuHelp);
    }
    DrawMenuBar();
}

static void SkinMenuState(void)
{
    short i;
    int   da = FrontWindow() != gWin;      /* a desk accessory is in front */
    if (gMenuEdit == NULL) return;
    if (da) EnableItem(gMenuEdit, 1); else DisableItem(gMenuEdit, 1);
    for (i = 3; i <= 7; i++)
        if (da || !gBusy) EnableItem(gMenuEdit, i); else DisableItem(gMenuEdit, i);
    SrcMenuState(gBusy || mcs_streaming() || da);               /* (0.7) */
}

static void SkinMenu(long mr)
{
    short  menu = (short)(mr >> 16), item = (short)(mr & 0xFFFF);
    Str255 name;
    switch (menu)
    {
    case kMenuApple:
        if (item == 1) DoAbout10();             /* (1.0) metal About */
        else
        {
            GetMenuItemText(gMenuApple, item, name);
            (void)OpenDeskAcc(name);
            PortWin();
        }
        break;
    case kMenuFile:                             /* (1.0) */
        if (item == 1) (void)mcu_key(&gCtl, MC_K_TAB, 0), (void)0;
        if (item == 2) (void)mcu_key(&gCtl, 'p', MC_MOD_CMD);
        if (item == 3) (void)mcu_key(&gCtl, '.', MC_MOD_CMD);
        if (item == 4 && !gBusy)
        {   /* this one film: download first */
            int was = gOpts.dl_first;
            gOpts.dl_first = 1; Opts10Apply();
            (void)mcu_key(&gCtl, 'p', MC_MOD_CMD);
            gOpts.dl_first = was; Opts10Apply();
        }
        if (item == 6 || item == 8) (void)mcu_quit(&gCtl);   /* CbQuit -> DoQuit */
        break;
    case kHMHelpMenuID:                         /* (F11) the system Help menu */
        if (mo_help_item_hit(menu, item, gHelpItem)) DoHelp();
        break;
    case kMenuSource:                           /* (0.7) */
        SrcMenuPick(item);
        break;
    case kMenuOptions:                          /* (0.8) */
        OptMenuPick(item);
        break;
    case kMenuEdit:
        if (SystemEdit((short)(item - 1))) break;
        if (item == 3) (void)mcu_edit(&gCtl, MC_ACT_CUT);
        if (item == 4) (void)mcu_edit(&gCtl, MC_ACT_COPY);
        if (item == 5) (void)mcu_edit(&gCtl, MC_ACT_PASTE);
        if (item == 7) (void)mcu_edit(&gCtl, MC_ACT_SELALL);
        if (item == 6 && !gBusy && gTE != NULL) { TEBegin(); TEDelete(gTE); TEEnd(); }
        if (item == 9) CopyLink();              /* (1.0) */
        if (item == 11) DoPrefs();
        break;
    }
    HiliteMenu(0);
    SkinFlush();
}

/* ---------------- events ---------------- */
static int Mods(const EventRecord *ev)
{
    return ((ev->modifiers & cmdKey) ? MC_MOD_CMD : 0)
         | ((ev->modifiers & shiftKey) ? MC_MOD_SHIFT : 0);
}

static void SkinKey(EventRecord *ev)
{
    int c = (int)(ev->message & charCodeMask);
    if (ev->modifiers & cmdKey)
    {
        long mr;
        SkinMenuState();
        mr = MenuKey((char)c);
        if ((mr >> 16) != 0) { SkinMenu(mr); return; }
    }
    /* Quit: DoQuit (via the controller's cb.quit) sets gQuit itself */
    (void)mcu_key(&gCtl, c, Mods(ev));
    SkinFlush();
}

/* a pressed button: follow the mouse, keep serving, act on release */
static void SkinTrack(int w)
{
    const McRect *k = mc_ui_rect(w);
    Rect  r;
    Point pt;
    int   inside = 1, in;
    SetRect(&r, k->l, k->t, k->r, k->b);
    SkinFlush();
    while (StillDown())
    {
        GetMouse(&pt);
        in = PtInRect(pt, &r);
        if (in != inside) { inside = in; mcu_track(&gCtl, w, in); SkinFlush(); }
        (void)mcs_poll();
    }
    (void)mcu_release(&gCtl, w, inside);      /* Quit: see CbQuit */
    SkinFlush();
}

static void SkinScrollTrack(int part)
{
    Point         pt;
    unsigned long t;
    GetMouse(&pt);
    do
    {
        (void)mcu_scroll(&gCtl, part, pt.h, pt.v);
        SkinFlush();
        Delay(part == MC_PART_UP || part == MC_PART_DOWN ? 3 : 8, &t);
        (void)mcs_poll();
        GetMouse(&pt);
    } while (StillDown());
}

static void SkinThumbTrack(Point start)
{
    Point pt;
    mcu_thumb_begin(&gCtl, start.v);
    while (StillDown())
    {
        GetMouse(&pt);
        mcu_thumb_move(&gCtl, pt.v);
        SkinFlush();
        (void)mcs_poll();
    }
}

static void SkinMouse(EventRecord *ev, int busy)
{
    WindowPtr w;
    short     part = FindWindow(ev->where, &w);
    Point     pt;
    Rect      fr;
    RgnHandle sv;
    int       r, wid, prt, dbl;
    if (part == inMenuBar)
    {
        if (busy) return;          /* MenuSelect would stop the transfer */
        SkinMenuState();
        SkinMenu(MenuSelect(ev->where));
        return;
    }
    if (part == inSysWindow) { if (!busy) SystemClick(ev, w); return; }
    if (w != gWin || part == inDesk) return;
    if (w != FrontWindow()) { SelectWindow(w); return; }
    PortWin();
    pt = ev->where;
    GlobalToLocal(&pt);
    dbl = (unsigned long)ev->when - gLastClick <= (unsigned long)GetDblTime()
          && pt.h - gLastPt.h < 5 && gLastPt.h - pt.h < 5
          && pt.v - gLastPt.v < 5 && gLastPt.v - pt.v < 5;
    gLastClick = (unsigned long)ev->when;
    gLastPt = pt;
    r = mcu_click(&gCtl, pt.h, pt.v, Mods(ev), dbl, &wid, &prt);
    SkinFlush();
    switch (r)
    {
    case MCU_CLICK_DRAG:
        DragWindow(w, ev->where, &qd.screenBits.bounds);
        break;
    case MCU_CLICK_TRACK:
        SkinTrack(wid);
        break;
    case MCU_CLICK_POPUP:                       /* (0.7) */
        SkinPopup(wid);
        break;
    case MCU_CLICK_FIELD:
        if (gTE != NULL)
        {   /* TEClick tracks with GetMouse = local coordinates of the
               current port: run it in the window port (the GWorld's
               bounds start at 0,0 too, so the field rect is the same),
               clipped to the field, then repaint from the GWorld */
            FieldRect(&fr);
            sv = NewRgn();
            (**gTE).inPort = (GrafPtr)gWin;
            PortWin();
            if (sv != NULL) GetClip(sv);
            ClipRect(&fr);
            TEClick(pt, (ev->modifiers & shiftKey) != 0, gTE);
            if (sv != NULL) { SetClip(sv); DisposeRgn(sv); }
            else ClipRect(&(**GetGWorldPixMap(gGW)).bounds);
            (**gTE).inPort = (GrafPtr)gGW;
            mc_ui_dirty(&gCtl.ui, W_FIELD);
            AddCopy(fr.left, fr.top, fr.right, fr.bottom);
        }
        break;
    case MCU_CLICK_SCROLL:
        SkinScrollTrack(prt);
        break;
    case MCU_CLICK_THUMB:
        SkinThumbTrack(pt);
        break;
    default:
        break;
    }
    SkinFlush();
}

static void SkinActivate(int on)
{
    if (on) (void)TEFromScrap();
    mcu_activate(&gCtl, on);
    SkinFlush();
}

static void SkinOsEvent(EventRecord *ev)
{
    if (((ev->message >> 24) & 0xFF) == suspendResumeMessage)
    {
        int on = (ev->message & resumeFlag) != 0;
        gSuspended = !on;
        DepthSuspendResume(on);                    /* (0.8) */
        SkinActivate(on);
    }
}

/* caret blink: TEIdle draws into the GWorld; copy when it changed */
static void SkinNull(void)
{
    Rect fr;
    if (gSkin)                                  /* (1.0) details + posters */
    {
        DetailsSync();
        PosterPump();
        PosterState();
        if (!mc_rect_empty10(&gCtl.ui.dirty)) SkinFlush();
    }
    if (gTE == NULL || !gCtl.te_on) return;
    TEBegin();
    TEIdle(gTE);
    ClipRect(&(**GetGWorldPixMap(gGW)).bounds);
    PortWin();
    if ((**gTE).caretState != gCaretWas)
    {
        gCaretWas = (**gTE).caretState;
        FieldRect(&fr);
        AddCopy(fr.left, fr.top, fr.right, fr.bottom);
        SkinCopy();
    }
}

/* CbIdle (a transfer is running): only Stop, Quit, Esc/Cmd-., drag,
   updates and Apple events -- the controller's busy rules decide */
static void SkinBusyEvent(EventRecord *ev)
{
    switch (ev->what)
    {
    case kHighLevelEvent: (void)AEProcessAppleEvent(ev); break;
    case updateEvt:       DoUpdate((WindowPtr)ev->message); break;
    case activateEvt:     if ((WindowPtr)ev->message == gWin)
                              SkinActivate((ev->modifiers & activeFlag) != 0);
                          break;
    case osEvt:           SkinOsEvent(ev); break;
    case keyDown:
    case autoKey:
        /* Esc / Cmd-. -> CbStop (gCancel); Cmd-Q -> CbQuit (gQuitAsk) */
        (void)mcu_key(&gCtl, (int)(ev->message & charCodeMask), Mods(ev));
        break;
    case mouseDown:       SkinMouse(ev, 1); break;
    }
}

static void SkinEventLoop(void)
{
    EventRecord ev;
    int         moved = 0;
    while (!gQuit)
    {
        /* the sleep is 0.5u's: 0 after bytes moved, 1 while QuickTime
           has connections, else 15 (caret blink too), suspended or not */
        if (!WaitNextEvent(everyEvent, &ev, mcs_sleep(moved, 15), NULL))
        {
            SkinNull();
            moved = StreamPass();
            continue;
        }
        switch (ev.what)
        {
        case kHighLevelEvent: (void)AEProcessAppleEvent(&ev); break;
        case updateEvt:       DoUpdate((WindowPtr)ev.message); break;
        case activateEvt:     if ((WindowPtr)ev.message == gWin)
                                  SkinActivate((ev.modifiers & activeFlag) != 0);
                              break;
        case osEvt:           SkinOsEvent(&ev); break;
        case keyDown:
        case autoKey:         SkinKey(&ev); break;
        case mouseDown:       SkinMouse(&ev, 0); break;
        }
        moved = StreamPass();
    }
}

/* ---------------- the 'MCdb'/'dump' Apple event ---------------- */
static OSErr WriteDump(int n)
{
    PixMapHandle  pm = GetGWorldPixMap(gGW);
    FSSpec        app, spec;
    Str255        pname;
    char          name[32];
    unsigned char h[MC_DUMP_HDR];
    long          rb = (long)((**pm).rowBytes & 0x3FFF), cnt, y;
    short         ref;
    OSErr         err;
    Ptr           base;

    if (GetAppSpec(&app) != 0) return fnfErr;
    sprintf(name, "MC dump %d", n);
    CToPStr(name, pname);
    err = FSMakeFSSpec(app.vRefNum, app.parID, pname, &spec);
    if (err == fnfErr) err = FSpCreate(&spec, (OSType)0x3F3F3F3FUL /* '????' without a trigraph */, 'BINA', smSystemScript);
    if (err != noErr) return err;
    err = FSpOpenDF(&spec, fsRdWrPerm, &ref);
    if (err != noErr) return err;
    (void)SetEOF(ref, 0);
    if (!LockPixels(pm)) { FSClose(ref); return memFullErr; }
    base = GetPixBaseAddr(pm);
    mc_dump_header(h, mc_ui_win_w(), mc_ui_win_h(), rb);
    cnt = MC_DUMP_HDR;
    err = FSWrite(ref, &cnt, h);
    for (y = 0; y < mc_ui_win_h() && err == noErr; y++)
    {
        cnt = rb;
        err = FSWrite(ref, &cnt, base + y * rb);
    }
    FSClose(ref);
    (void)FlushVol(NULL, app.vRefNum);
    return err;
}

static int MakeGWorld(void)
{
    Rect  r;
    OSErr err;
    SetRect(&r, 0, 0, mc_ui_win_w(), mc_ui_win_h());
    err = NewGWorld(&gGW, 32, &r, NULL, NULL, useTempMem);
    if (err != noErr || gGW == NULL)
    {
        gGW = NULL;
        err = NewGWorld(&gGW, 32, &r, NULL, NULL, 0);
    }
    if (err != noErr || gGW == NULL) { gGW = NULL; return 0; }
    (void)LockPixels(GetGWorldPixMap(gGW));
    return 1;
}

static OSErr DumpScene(int n)
{
    McRect      all;
    OSErr       err;
    CGrafPtr    sp;
    GDHandle    sd;
    const char *what = mc_demo_name(n);
    if (what == NULL) return paramErr;
    if (gGW == NULL && (gSkin || !MakeGWorld())) return memFullErr;
    if (n == MC_DEMO_LIVE && !gSkin)
    {
        Say("DUMP 99: the 0.5u dialog is showing (below Thousands of colours): nothing to dump.\n");
        return errAEEventNotHandled;
    }
    GetGWorld(&sp, &sd);
    mc_rect_set(&all, 0, 0, mc_ui_win_w(), mc_ui_win_h());
    if (n == MC_DEMO_LIVE) SkinFlush();
    else if (n == MC_DEMO_FONTTEST) SkinPaint(NULL, 1, &all);
    else
    {
        (void)mc_demo_scene(n, &gDemo);
        SkinPaint(&gDemo, 0, &all);
    }
    err = WriteDump(n);
    if (gSkin && n != MC_DEMO_LIVE)
    {   /* back to the live window */
        mc_ui_dirty_all(&gCtl.ui);
        SkinFlush();
    }
    SetGWorld(sp, sd);
    Say("DUMP %d %s -> \"MC dump %d\" err %d; heading font \"%s\" (id %d)%s\n",
        n, what, n, (int)err, gFontHeadName, (int)gFontHead,
        gSkin ? "" : " [dialog mode: temporary GWorld]");
    if (n == MC_DEMO_FONTTEST)
    {
        char i1[160], i2[200];
        FontTestInfo(i1, i2);
        Say("FONTTEST %s\nFONTTEST %s\n", i1, i2);
    }
    return err;
}

/* (1.0) a demo scene may select the 0.8 layout: back to the app's */
static OSErr DumpScene10(int n)
{
    OSErr err = DumpScene(n);
    mc_ui_layout(gSkin ? gLayoutMode : 0);
    return err;
}

static pascal OSErr AEDump(const AppleEvent *e, AppleEvent *r, long refcon)
{
    long     n = -1;
    DescType t;
    Size     sz;
    OSErr    err;
    (void)r; (void)refcon;
    err = AEGetParamPtr(e, keyDirectObject, typeLongInteger, &t, &n,
                        (Size)sizeof n, &sz);
    if (err != noErr) return err;
    return DumpScene10((int)n);
}

/* ---------------- open / close ---------------- */
static int DepthOK(void)
{
    GDHandle gd = GetMainDevice();
    return gd != NULL && (**(**gd).gdPMap).pixelSize >= 16;
}

/* 1 = the skin is up; 0 = use the 0.5u dialog (logged why) */
static int SkinOpen(void)
{
    static McUiCb cb;
    Rect   b, scr = qd.screenBits.bounds, dest, view;
    Str255 title;
    short  left, top, proc;
    int    depth = 0;
    GDHandle gd = GetMainDevice();

    gAppRes = CurResFile();
    {   /* (F12) Large 760x540 on a main screen >= 1024x768, else Compact 640x460; Preferences can force either */
        char why[200];
        gLayoutMode = mo_layout_pick(gOpts.winsize, scr.right - scr.left, scr.bottom - scr.top, why, (long)sizeof why);
        mc_ui_layout(gLayoutMode);
        strcat(why, "\n");
        LogOnly(why);
    }
    if (gd != NULL) depth = (**(**gd).gdPMap).pixelSize;
    if (!DepthOK())
    {
        Say("Window: the 0.5u dialog (screen at %d bits: the skin needs "
            "Thousands of colours or more).\n", depth);
        return 0;
    }
    if (!MakeGWorld())
    {
        Say("Window: the 0.5u dialog (no memory for the window GWorld).\n");
        return 0;
    }
    SkinFonts();
    SkinSmoothing();
    left = (short)((scr.right - scr.left - mc_ui_win_w()) / 2);
    /* (1.0) 800x600: (80,80), 60 px under the menu bar; 640x480: (0,20) */
    top  = (short)(20 + (scr.bottom - scr.top - 20 - mc_ui_win_h()) / 2);
    if (top < 20 + MC_TITLE_H - 24) top = 20;
    if (left < 0) left = 0;
    SetRect(&b, left, top, left + mc_ui_win_w(), top + mc_ui_win_h());
    proc = plainDBox;
    CToPStr("Classic Media Center", title);
    gWin = NewCWindow(NULL, &b, title, false, proc, (WindowPtr)-1L, false, 0);
    if (gWin == NULL)
    {
        DisposeGWorld(gGW);
        gGW = NULL;
        Say("Window: the 0.5u dialog (NewCWindow failed).\n");
        return 0;
    }
    SetPort(gWin);
    gWinDev = GetGDevice();
    SetRect(&gCopy, 0, 0, 0, 0);

    /* the search field: one TextEdit record whose port is the GWorld */
    PortGW();
    TextFont(gFontText);             /* (F12) the search field: MC Garamond Text, Compact 12 / Large 14 */
    TextSize((short)mc_ui_body_pt());
    TextFace(0);
    FieldRect(&view);
    dest = view;
    dest.right = (short)(dest.left + 3000);   /* one line, never wraps */
    gTE = TENew(&dest, &view);
    if (gTE != NULL)
    {
        TEAutoView(true, gTE);
        TESetClickLoop(NewTEClickLoopUPP(SkinClickLoop), gTE);
    }
    PortWin();

    cb.search = CbSearch; cb.play = CbPlay; cb.back = CbBack; cb.stop = CbStop;
    cb.cancel = CbCancel; cb.quit = CbQuit; cb.te_key = CbTeKey;
    cb.te_edit = CbTeEdit; cb.te_focus = CbTeFocus; cb.flash = CbFlash;
    cb.options = NULL;
    cb.source = CbSource;                   /* (0.7) */
    mcu_init(&gCtl, &cb);
    PosterInit();                               /* (1.0) */
    Opts10Apply();
    {
        int i;
        for (i = 0; i < gNSrc; i++)
            (void)mcu_add_source(&gCtl, gSrcProv[i]->key, gSrcProv[i]->name);
        SkinSyncSource();
    }
    gSkin = 1;
    SkinMenus();
    SrcMenuBuild();
    OptMenuBuild();                  /* (0.8) */
    SkinFlush();                     /* paint the GWorld before showing */
    ShowWindow(gWin);
    SelectWindow(gWin);
    Say("Window: skin %dx%d (%d-bit screen, WDEF %d, GWorld rowBytes %d); "
        "headings \"%s\" (id %d; MC Garamond id %d%s); text font %s (id %d%s); %s.\n",
        (int)mc_ui_win_w(), (int)mc_ui_win_h(), depth,
        (int)proc, (int)((**GetGWorldPixMap(gGW)).rowBytes & 0x3FFF),
        gFontHeadName, (int)gFontHead, (int)gChainId[1],
        gChainId[1] ? (gMcgFromApp ? " from the app" : " NOT from the app") : "",
        gTextFound ? "MC Garamond Text" : "Geneva (fallback: MC Garamond Text 280 missing)", (int)gFontText,
        gTextFound ? (gTextFromApp ? ", from the app" : ", NOT from the app") : "",
        gSmooth);
    return 1;
}

static void SkinClose(void)
{
    if (gTE != NULL) { TEDispose(gTE); gTE = NULL; }
    if (gWin != NULL) { DisposeWindow(gWin); gWin = NULL; }
    if (gGW != NULL) { DisposeGWorld(gGW); gGW = NULL; }
    gSkin = 0;
}

static void DoKey(EventRecord *ev)
{
    char      c = (char)(ev->message & charCodeMask);
    short     item;
    DialogPtr d;

    if (ev->modifiers & cmdKey)
    {
        if (c == 'q' || c == 'Q') { DoQuit(); return; }
        if (c == '.') { DoBack(); return; }   /* (0.5s) never quits */
        if (c == 'x' || c == 'X')
        { DialogCut(gDlg); (void)ZeroScrap(); (void)TEToScrap(); return; }
        if (c == 'c' || c == 'C')
        { DialogCopy(gDlg); (void)ZeroScrap(); (void)TEToScrap(); return; }
        if (c == 'v' || c == 'V')
        { (void)TEFromScrap(); DialogPaste(gDlg); return; }
        if (c == 'a' || c == 'A')
        { SelectDialogItemText(gDlg, kItemTerms, 0, 32767); return; }
        if (c == 'p' || c == 'P') { FlashButton(kItemPlay); DoPlay(); return; }
        if (c == '[') { FlashButton(kItemBack); DoBack(); return; }
        if (c >= '1' && c <= '9' && (c - '0') <= gNSrc)   /* (0.7, F5) sources only: 6..9 would pick collections */
        { SrcMenuPick((short)(c - '0')); return; }
        return;
    }
    if (c == 0x0D) { FlashButton(kItemSearch); DoSearchBusy(0); return; }
    if (c == 0x03) { FlashButton(kItemPlay); DoPlay(); return; } /* Enter */
    if (c == 0x1B) { DoBack(); return; }      /* (0.5s) Esc: back, never quit */
    (void)DialogSelect(ev, &d, &item);
}

static void DoMouse(EventRecord *ev)
{
    WindowPtr w;
    DialogPtr d;
    short     item;
    Point     pt;

    switch (FindWindow(ev->where, &w))
    {
    case inDrag:
        DragWindow(w, ev->where, &qd.screenBits.bounds);
        break;
    case inContent:
        if (w != FrontWindow()) { SelectWindow(w); break; }
        SetPort(gDlg);
        pt = ev->where;
        GlobalToLocal(&pt);
        if (gList != NULL && PtInRect(pt, &gListRect))
        {
            if (LClick(pt, ev->modifiers, gList)) DoPlay();  /* dbl-click */
            break;
        }
        if (DialogSelect(ev, &d, &item))
        {
            if (item == kItemSearch) DoSearchBusy(0);
            if (item == kItemMore)   DoSearchBusy(1);
            if (item == kItemPlay)   DoPlay();
            if (item == kItemBack)   DoBack();
            if (item == kItemQuit)   DoQuit();
            if (item == kItemStop)   DoStopStreaming();   /* (0.5s) */
            if (item == kItemDlFirst || item == kItemInsecure)
                SetCheck(item, !GetCheck(item));
        }
        break;
    case inSysWindow:
        SystemClick(ev, w);
        break;
    case inMenuBar:                         /* (0.7) the Source menu */
        {
            long mr;
            SrcMenuState(gBusy || mcs_streaming());   /* (F5) */
            mr = MenuSelect(ev->where);
            if ((short)(mr >> 16) == kMenuSource) SrcMenuPick((short)(mr & 0xFFFF));
            if ((short)(mr >> 16) == kMenuOptions) OptMenuPick((short)(mr & 0xFFFF));   /* (0.8) */
            HiliteMenu(0);
        }
        break;
    }
}

/* (0.5s) one pass of streaming work after every event or null event */
static int StreamPass(void)
{
    int moved = mcs_poll();
    mcs_status_tick();
    DepthPoll();                                   /* (0.8) a streamed film ended */
    DepthBackgroundPoll();                         /* (fix 1+2) who is in front, is QuickTime Player alive */
    if (gStopStream) DoStopStreaming();
    if (gQuitAsk)
    {
        if (gSkin) { gQuitAsk = 0; (void)mcu_quit(&gCtl); }  /* (0.6) LCD warning */
        else DoQuit();
    }
    if (mcs_quit_ready()) gQuit = 1;
    UpdateStop();
    if (gSkin)
    {
        mcu_idle(&gCtl, (unsigned long)TickCount());
        SkinFlush();
    }
    return moved;
}

static void EventLoop(void)
{
    EventRecord ev;
    DialogPtr   d;
    short       item;
    int         moved = 0;

    if (gSkin) { SkinEventLoop(); return; }     /* (0.6) */
    while (!gQuit)
    {
        if (!WaitNextEvent(everyEvent, &ev, mcs_sleep(moved, 15), NULL))
        {
            if (FrontWindow() == gDlg) (void)DialogSelect(&ev, &d, &item);
            moved = StreamPass();
            continue;
        }
        switch (ev.what)
        {
        case kHighLevelEvent:
            (void)AEProcessAppleEvent(&ev);
            break;
        case updateEvt:
            DoUpdate((WindowPtr)ev.message);
            break;
        case activateEvt:
            if (gList != NULL)
                LActivate((ev.modifiers & activeFlag) != 0, gList);
            (void)DialogSelect(&ev, &d, &item);
            break;
        case keyDown:
        case autoKey:
            DoKey(&ev);
            break;
        case mouseDown:
            DoMouse(&ev);
            break;
        case osEvt:
            if (((ev.message >> 24) & 0xFF) == suspendResumeMessage)
            {
                EventRecord a = ev;
                int on = (ev.message & resumeFlag) != 0;
                DepthSuspendResume(on);                    /* (0.8) */
                a.what = activateEvt;
                a.message = (long)gDlg;
                a.modifiers = (short)(on ? activeFlag : 0);
                if (on) (void)TEFromScrap();
                if (gList != NULL) LActivate(on, gList);
                (void)DialogSelect(&a, &d, &item);
            }
            break;
        default:
            if (IsDialogEvent(&ev)) (void)DialogSelect(&ev, &d, &item);
            break;
        }
        moved = StreamPass();
    }
}

/* (0.7c) YouTube: seconds for the signed-URL age (TickCount wraps after
   ~2 years of uptime: harmless) */
static unsigned long YtClock(void)
{
    return (unsigned long)TickCount() / 60UL;
}

/* (0.7c) "Media Center YouTube" beside the app: key=value lines that
   replace the built-in innertube client strings (BUILD_NOTES_07C.md),
   so a new client version needs no rebuild. Absent = built-in values. */
static void ReadYouTubeFile(void)
{
    FSSpec app, spec;
    Str255 pname;
    short  ref;
    long   n;
    int    used;
    static char text[4096];

    if (GetAppSpec(&app) != 0) return;
    CToPStr(kYouTubeFileName, pname);
    if (FSMakeFSSpec(app.vRefNum, app.parID, pname, &spec) != noErr) return;
    if (FSpOpenDF(&spec, fsRdPerm, &ref) != noErr) return;
    n = (long)sizeof(text) - 1;
    (void)FSRead(ref, &n, text);
    FSClose(ref);
    if (n < 0) n = 0;
    text[n] = 0;
    used = mc_yt_cfg_text(text, n);
    Say("YouTube: %d setting(s) taken from \"%s\".\n", used, kYouTubeFileName);
}

/* (0.7d) "Media Center Collections" beside the app: lines "id|Display
   name" that replace the built-in Archive Collections pick list
   (BUILD_NOTES_07D.md). Absent or empty = the built-in table. */
static void ReadCollectionsFile(void)
{
    FSSpec app, spec;
    Str255 pname;
    short  ref;
    long   n;
    int    used;
    static char text[2048];

    if (GetAppSpec(&app) != 0) return;
    CToPStr(kCollectionsFileName, pname);
    if (FSMakeFSSpec(app.vRefNum, app.parID, pname, &spec) != noErr) return;
    if (FSpOpenDF(&spec, fsRdPerm, &ref) != noErr) return;
    n = (long)sizeof(text) - 1;
    (void)FSRead(ref, &n, text);
    FSClose(ref);
    if (n < 0) n = 0;
    text[n] = 0;
    used = mc_iac_cfg_text(text, n);
    Say("Collections: %d entr(ies) in use (file \"%s\").\n", used, kCollectionsFileName);
}

/* Test hook: a file "Media Center Query" beside the app. Line 1 = the
   search; later lines: download, insecure, confirm, list, file N
   (mc_hook_parse). 1 = found and has a query. */
static int ReadQueryFile(McHook *h)
{
    FSSpec app, spec;
    Str255 pname;
    short  ref;
    long   n;
    static char text[1024];

    if (GetAppSpec(&app) != 0) return 0;
    CToPStr(kQueryFileName, pname);
    if (FSMakeFSSpec(app.vRefNum, app.parID, pname, &spec) != noErr) return 0;
    if (FSpOpenDF(&spec, fsRdPerm, &ref) != noErr) return 0;
    n = (long)sizeof(text) - 1;
    (void)FSRead(ref, &n, text);
    FSClose(ref);
    if (n < 0) n = 0;
    text[n] = 0;
    return mc_hook_parse(text, h);
}

/* Unattended run (mcf_hook_run): search; then "list" (log the files of
   hit 1), "file N" (play file N of hit 1) or, as in 0.2, play hit 1.
   Never an alert; a big download needs the keyword "confirm". */
static void HookRun(void)
{
    int rc;
    Say("(Query taken from the file \"%s\")\n", kQueryFileName);
    SetCheck(kItemDlFirst, gHookSpec.download);
    SetCheck(kItemInsecure, gHookSpec.insecure);
    gEnv.confirm_how = "Add a line \"confirm\" to the query file to "
                       "allow it.";
    Busy(1);
    gCancel = 0;
    mcs_set_insecure(gHookSpec.insecure);
    rc = mcf_hook_run(&gEnv, &gHookSpec, &gSearch, &gMeta, gUrls);
    Busy(0);
    Say(rc == 0 ? "\nDone.\n" : "\nFAILED.\n");
    if (gHookSpec.stay)
    {   /* (0.7) "stay": the hook's source and results in the window,
           nothing played; only a Quit (Apple event, menu) ends it */
        char msg[160];
        if (gSkin) SkinSyncSource();
        SrcMenuBuild();
        SrcLabel();
        sprintf(gTerms, "%.250s", gHookSpec.query);
        gPage = 1;
        gListMode = 0;
        gItem = -1;
        if (rc == 0 && gSearch.count > 0)
        {
            FillResults(-1);
            msg[0] = 0;
            if (gSearch.numFound >= 0) sprintf(msg, "%ld items found; ", gSearch.numFound);
            sprintf(msg + strlen(msg), "showing 1-%d.%s", gSearch.count,
                    gSkin ? "" : " Pick one and click Play to see its videos.");
            Tell(msg);
            if (gSkin)
            {
                mcu_detail(&gCtl, "Pick one and click Play (or press Enter) to see its videos.");
                if (gHookSpec.select > 0 && gHookSpec.select <= gSearch.count)
                {   /* (F11 F4) "select N": the row selected as by a click: details + poster */
                    char lg[60];
                    SelectRow(gHookSpec.select - 1);
                    DetailsSync();
                    sprintf(lg, "Hook: select %d\n", gHookSpec.select);
                    LogOnly(lg);
                }
                SkinFlush();
            }
        }
        else if (rc == 0 && gSkin) { SkinSyncSource(); SkinFlush(); }  /* empty: the source's LCD */
        LogOnly("Hook: stay (the window waits for Quit).\n");
        EventLoop();
        return;
    }
    if (mcs_streaming())
    {   /* (0.5s) QuickTime reads the film from us: keep serving */
        Say("Serving the film to QuickTime Player (hook: serve %ld s, "
            "stop %ld s; Quit twice or Stop ends it).\n",
            gHookSpec.serve, gHookSpec.stop);
        mcs_hook_timers((unsigned long)gHookSpec.serve,
                        (unsigned long)gHookSpec.stop);
        EventLoop();
    }
}

int main(void)
{
    MaxApplZone();
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    FlushEvents(everyEvent, 0);
    InstallAEHandlers();
    OpenLog();                  /* truncates the old log (see the diff) */
    Say("Classic Media Center " MC_VERSION_FULL " -- Internet Archive films in "
        "QuickTime Player 6. https via macTLS (BearSSL), streamed through "
        "a local proxy.\n");
    {
        long ver = 0;
        int  lib = 0;
        int  lvl = DecoderLevel(&ver, &lib);
        mc_set_decoder_level(lvl);
        Say("Decoder: 'avc1' version 0x%08lX, AVCDecLib %s -> %s.\n",
            (unsigned long)ver, lib ? "found" : "not found",
            lvl ? "Main/High (B-frame rewrite on)" : "Baseline only");
    }
    if (InitOpenTransport() != noErr)
    {
        Say("Open Transport is not available.\n");
        SysBeep(10);
        return 1;
    }
    gOTReady = 1;
    SetupEnv();
    SetupStreaming();          /* (0.5s) */
    SrcCollect();              /* (0.7) the sources offered */
    LoadPrefs();               /* (0.7) source= / sub= */
    mcd_init(&gDepth, gOpts.depth16);   /* (0.8) options came with the prefs file */
    ApplyOpts();

    /* (0.6) the skin at Thousands of colours or more, else 0.5u's dialog */
    gSkin = SkinOpen();
    if (!gSkin)
    {
    gDlg = MakeDialog();
    if (gDlg == NULL) { Say("No dialog.\n"); SysBeep(10); return 1; }
    SetPort(gDlg);
    MakeList();
    if (gList == NULL) { SysBeep(10); return 1; }
    EnableDlgItem(kItemPlay, 0);
    EnableDlgItem(kItemMore, 0);
    EnableDlgItem(kItemStop, 0);
    EnableDlgItem(kItemBack, 0);
    SetCheck(kItemDlFirst, gOpts.dl_first);        /* (F10 R10#13) the LOADED options, not the dialog's defaults */
    SetCheck(kItemInsecure, gOpts.insecure);
    SelectDialogItemText(gDlg, kItemTerms, 0, 32767);
    SrcMenuBuild();            /* (0.7) Source menu + Cmd-1..: the dialog too */
    OptMenuBuild();            /* (0.8) */
    SrcLabel();
    }
    gHook = ReadQueryFile(&gHookSpec);
    if (gHook) HookRun();
    else
    {
        if (gDlNote) Tell("The Downloads folder was not found: using Media Center Downloads.");   /* (F10 R10#5) */
        else Tell("Type a word or two (e.g. popeye) and press Return.");
        ShowVariantNote();                              /* (0.8) */
        if (gOpts.insecure)                             /* (F10 R10#13) said once, at launch */
        {
            Say("Certificate checks are off (Preferences).\n");
            if (gSkin) mcu_detail(&gCtl, "Certificate checks are off (Preferences).");
        }
        Say("Event loop.\n");
        EventLoop();
    }

    gPlayKind = 0;
    DepthEvent(MCD_EV_QUIT, 0);       /* (0.8) the screen goes back, whatever happened */
    if (gSkin) SkinClose();
    else
    {
    LDispose(gList);
    gList = NULL;
    DisposeDialog(gDlg);
    gDlg = NULL;
    }
    mcs_shutdown();            /* (0.5s) listener, connections, upstreams */
    Say("Exit.\n");
    OSTLS_SaveSeed();
    if (gOTReady) CloseOpenTransport();
    if (gLog) { fclose(gLog); gLog = NULL; }
    return 0;
}
