/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_opts.h -- (0.8) variant-dependent options and CPU/variant notes.
    Strict C89, portable (no Mac headers): host-tested.

    PREFS. "Media Center Prefs" keeps its 0.7 lines (source=, sub=, see
    mcp_prefs_text) and gets up to four more, key=value, CR line ends,
    written ONLY when different from the build's default (so a G4 build
    with default options writes exactly the 0.7b file):
        depth16=on|off          Thousands of colours while playing
                                (default: on in the G3 build, off in the G4)
        order=smooth|sharp      rendition order (default smooth)
        decoder_skip=auto|never the decoder's frame-skip level (default auto)
        g4_hint=shown           the one-time "G3 build plays better" hint
    PLANNED reader of decoder_skip (NOT built; the decoder is untouched):
    Media Center will mirror the value into a one-line text file
    "H264 Decoder Prefs" ("skip=auto" or "skip=never" CR) in the
    Preferences folder, which the QuickTime component reads when a movie
    opens; absent file = auto. Until then the line is only stored.
*/
#ifndef MC_OPTS_H
#define MC_OPTS_H

typedef struct McOpts
{
    int depth16;        /* 1 = switch to Thousands while playing        */
    int smooth;         /* 1 = smooth first, 0 = sharp first            */
    int skip_never;     /* 1 = decoder_skip=never, 0 = auto             */
    int hint_shown;     /* 1 = the G4-on-G3 hint was shown before       */
    /* (1.0) the Preferences window (the checkboxes left the main window) */
    int dl_first;       /* download_first=on|off   (default off)        */
    int insecure;       /* skip_cert_checks=on|off (default off)        */
    int posters;        /* posters=on|off          (default on)         */
    int winsize;        /* (F12) window_size=auto|large|compact (default auto) */
    char dlfolder[256]; /* downloads_folder=<HFS path>; "" = default
                           "Media Center Downloads" beside the app      */
    /* (F10 R10#5) the folder the path resolved to (not in the file) */
    int   dlref;        /* 1 = dlvref/dldir are valid                    */
    short dlvref;
    long  dldir;
} McOpts;

/* (F10 R10#5) a usable folder path: "Disk:Folder:" -- has a volume name
   (a colon after at least one character), < 256 bytes, no CR/LF */
int  mo_dlfolder_valid(const char *path);
/* resolve(ref, path, &vref, &dir) = 0 when the folder exists. 1 = the
   folder is set (o->dlref, dlvref, dldir), 0 = no folder set (default
   beside the app), -1 = the folder is gone: o->dlfolder cleared (the app
   shows a note and uses "Media Center Downloads") */
int  mo_dlfolder_resolve(McOpts *o, int (*resolve)(void *ref, const char *path, short *vref, long *dir), void *ref);
/* (F10 R10#7) Choose... in Preferences: not while a stream is live or a
   download is running */
int  mo_choose_allowed(int busy, int streaming);

/* (F12) the window layout: Automatic picks Large on a main screen >= 1024x768, else Compact; Large/Compact force
   it (Large only when the 760x540 window fits under the 20-px menu bar: screen >= 760x560, else Compact is used and
   the reason says so). Returns 1 = Compact, 2 = Large (the mc_ui_layout() values); why gets one log sentence. */
#define MO_WIN_AUTO    0
#define MO_WIN_LARGE   1
#define MO_WIN_COMPACT 2
#define MO_AUTO_MIN_W  1024
#define MO_AUTO_MIN_H  768
#define MO_LARGE_MIN_W 760     /* window 760 wide */
#define MO_LARGE_MIN_H 560     /* window 540 high + menu bar 20 */
int  mo_layout_pick(int pref, int scr_w, int scr_h, char *why, long whyMax);
const char *mo_winsize_name(int pref);   /* "Automatic" / "Large" / "Compact" */

void mo_defaults(McOpts *o, int variant_g3);
/* the 0.8 lines for the prefs file (not the source=/sub= lines). Empty
   string when everything is at its default. Returns the length. */
long mo_prefs_text(const McOpts *o, int variant_g3, char *out, long outMax);
/* (1.0) the 1.0 lines, appended by the app after mo_prefs_text's:
   download_first=, skip_cert_checks=, posters= (always written) and
   downloads_folder= (only when set). A 0.8 file has none of them: every
   1.0 option then keeps its default, and a 0.8 build reading a 1.0 file
   ignores them (unknown keys). Returns the length; "" if it won't fit */
long mo_prefs10_text(const McOpts *o, char *out, long outMax);
/* every line of text (CR/LF/CRLF); unknown lines and keys are ignored.
   Returns how many lines were used. */
int  mo_prefs_apply(McOpts *o, const char *text);

/* rendition order really applied: smooth only when asked for AND the
   CPU is a G3 or this is the G3 build (G4 build on a G4: never) */
int  mo_smooth_active(const McOpts *o, int variant_g3, int cpu_g3);

/* ---- CPU facts and the variant ---- */
#define MCV_NOTE_NONE      0
#define MCV_NOTE_G3_ON_G4  1   /* G3 build, AltiVec present: runs normally */
#define MCV_NOTE_G4_ON_G3  2   /* G4 build on a G3: one-time hint          */
/* has_altivec: Gestalt 'ppcf' bit 4 (gestaltPowerPCHasVectorInstructions) */
int  mcv_note(int variant_g3, int cpu_g3, int has_altivec);
/* "0.9 G4" / "0.9 G3" / "0.9 G3 (G3 build on a G4)" */
void mcv_banner(int variant_g3, int cpu_g3, int has_altivec, char *out, long outMax);
/* the one-time hint (G4 build on a G3), a status/LCD line, not an alert */
#define MCV_HINT_G4_ON_G3 "This is the G4 build; the G3 build plays better on this Mac."
/* 'ppcf' value -> AltiVec bit */
int  mcv_altivec_from_ppcf(unsigned long ppcf);

/* (F11) the text font: MC Garamond Text (FOND 280) if the Font Manager has it, else the fallback (Geneva) */
short mo_text_font(short id280, short fallback);
/* (F11) the app's item in the system Help menu: menu id kHMHelpMenuID (-16490) and our item index (> 0) */
#define MO_HELP_MENU_ID (-16490)
int   mo_help_item_hit(int menu, int item, int helpItem);

#endif
