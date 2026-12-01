/*
    DepthSwitch.c -- (0.8) tiny tool: set the main screen's colour depth,
    log it, quit. No windows, no menus, no dialogs, no alerts.

    On launch (beside the application, same folder):
      1. reads the one-line text file "Depth Switch Mode": "16" or "32".
         Missing, empty or anything else -> TOGGLE: deeper than 16 goes
         to 16, otherwise to 32;
      2. SetDepth on the MAIN device (mc_depth_mac.c: HasDepth first,
         the resolution is never touched);
      3. appends one line to "Depth Switch Log" beside it (created if
         missing): "YYYY-MM-DD HH:MM:SS before B after A (mode file: N)"
         or "(toggle)", CR line end, " SetDepth failed" on an error;
      4. quits.
    Shares mc_depth_mac.c (Toolbox) and mc_depth.c (parse, target, time
    format, log line; host-tested in test08) with Media Center.

    CodeWarrior: see ../../mediacenter/BUILD_NOTES_08.md, "Depth Switch".
*/
#include <Types.h>
#include <Memory.h>
#include <Quickdraw.h>
#include <Fonts.h>
#include <Windows.h>
#include <Menus.h>
#include <TextEdit.h>
#include <Dialogs.h>
#include <Events.h>
#include <Files.h>
#include <Script.h>   /* (guest fix) smSystemScript */
#include <Processes.h>
#include <OSUtils.h>
#include <DateTimeUtils.h>
#include <string.h>
#include <stdio.h>
#include "mc_depth.h"
#include "mc_depth_mac.h"

#define kModeName "Depth Switch Mode"
#define kLogName  "Depth Switch Log"

static void CToP(const char *c, Str255 p)
{
    long n = (long)strlen(c);
    if (n > 255) n = 255;
    p[0] = (unsigned char)n;
    memcpy(p + 1, c, (size_t)n);
}

static int AppSpec(FSSpec *app)
{
    ProcessSerialNumber psn;
    ProcessInfoRec      info;
    Str255              pname;
    if (GetCurrentProcess(&psn) != noErr) return -1;
    memset(&info, 0, sizeof info);
    info.processInfoLength = sizeof info;
    info.processName = pname;
    info.processAppSpec = app;
    return GetProcessInformation(&psn, &info) == noErr ? 0 : -1;
}

/* the mode file's text; returns the byte count (0 = none) */
static long ReadMode(const FSSpec *app, char *text, long max)
{
    FSSpec spec;
    Str255 name;
    short  ref;
    long   n = max - 1;
    CToP(kModeName, name);
    if (FSMakeFSSpec(app->vRefNum, app->parID, name, &spec) != noErr) return 0;
    if (FSpOpenDF(&spec, fsRdPerm, &ref) != noErr) return 0;
    if (FSRead(ref, &n, text) != noErr && n <= 0) n = 0;
    FSClose(ref);
    if (n < 0) n = 0;
    text[n] = 0;
    return n;
}

static void AppendLog(const FSSpec *app, const char *line)
{
    FSSpec spec;
    Str255 name;
    short  ref;
    long   n = (long)strlen(line);
    OSErr  err;
    CToP(kLogName, name);
    err = FSMakeFSSpec(app->vRefNum, app->parID, name, &spec);
    if (err == fnfErr) err = FSpCreate(&spec, 'ttxt', 'TEXT', smSystemScript);
    if (err != noErr) return;
    if (FSpOpenDF(&spec, fsRdWrPerm, &ref) != noErr) return;
    if (SetFPos(ref, fsFromLEOF, 0) == noErr) (void)FSWrite(ref, &n, line);
    FSClose(ref);
}

int main(void)
{
    FSSpec   app;
    char     text[32], line[160];
    int      have = 0, mode = 0, before, target, err = 0;
    long     n = 0;
    GDHandle gd;
    UInt32   now;

    /* (fix 9) the standard init BEFORE SetDepth: the Display Manager redraws
       the menu bar and the desktop, which may touch the Window/Menu Managers */
    MaxApplZone();
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();
    FlushEvents(everyEvent, 0);
    gd = mdm_main();
    before = mdm_depth(gd);
    if (AppSpec(&app) == 0) n = ReadMode(&app, text, (long)sizeof text);
    if (n > 0) have = mcd_parse_mode(text, n, &mode);
    target = mcd_tool_target(have, mode, before);
    if (target != before)
    {
        if (!mdm_has(gd, (short)target)) err = 1;
        else if (mdm_set(gd, (short)target) != 0) err = 1;
    }
    {   /* (fix 9) ~30 ticks of events so the Finder can redraw before we quit */
        EventRecord ev;
        UInt32      t0 = (UInt32)TickCount();
        while ((UInt32)TickCount() - t0 < 30UL)
            (void)WaitNextEvent(everyEvent, &ev, 5, NULL);
    }
    GetDateTime(&now);
    mcd_log_line((unsigned long)now, before, mdm_depth(gd), have, mode, err, line, (long)sizeof line);
    if (AppSpec(&app) == 0) AppendLog(&app, line);
    return 0;
}
