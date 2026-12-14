/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_dlg.h -- (F12) geometry and text of the secondary windows (Preferences, Help, Credits, About) for BOTH 1.0 layouts,
    one table per layout, shared by the Mac shell (MediaCenter.c) and the host renderer (test10/mc_dlg_render.c).
    Portable C89, no Toolbox calls. Body text is the layout's body size (Compact 12 pt, Large 14 pt).
*/
#ifndef MC_DLG_H
#define MC_DLG_H

#include "mc_layout.h"

#define MC_DLG_PREFS   0
#define MC_DLG_HELP    1
#define MC_DLG_CREDITS 2
#define MC_DLG_ABOUT   3

typedef struct { short l, t, r, b, base; } McDlgItem;      /* a box and (text) baseline */
typedef struct
{
    short     w, h;                 /* content size */
    short     body_pt, head_pt, mono_pt, title_pt;
    McDlgItem it[16];
} McDlgGeom;

/* Preferences items = DITL items 1..12 in this order (index + 1) */
enum { PI_OK, PI_CANCEL, PI_C0, PI_C1, PI_C2, PI_C3, PI_C4, PI_FOLDER, PI_CHOOSE, PI_FLABEL, PI_WLABEL, PI_WBTN, PI_COUNT };
/* Help / Credits */
enum { TW_VIEW, TW_SCROLL, TW_OK, TW_COUNT };
/* About: AB_ART art rect; AB_URL1/2 link hit boxes + baselines; AB_CREDITS/AB_OK buttons (base = label baseline);
   AB_TITLE/AB_VERSION left-aligned lines (l = x); AB_BY/AB_LIBS/AB_AI centred lines */
enum { AB_ART, AB_URL1, AB_URL2, AB_CREDITS, AB_OK, AB_TITLE, AB_VERSION, AB_BY, AB_LIBS, AB_AI, AB_COUNT };

/* mode = MC_LAYOUT_COMPACT / MC_LAYOUT_LARGE; g3 = the G3 build (one more Preferences checkbox) */
void mc_dlg_geom(int kind, int mode, int g3, McDlgGeom *g);

/* Preferences strings (the pop-up's three choices are mo_winsize_name) */
#define MC_PREFS_C0 "Download first (save, then play)"
#define MC_PREFS_C1 "Skip certificate checks (unsafe)"
#define MC_PREFS_C2 "Sharp first (larger pictures first)"
#define MC_PREFS_C3 "Show posters"
#define MC_PREFS_C4 "Switch to Thousands while playing"
#define MC_PREFS_FLABEL "Downloads folder:"
#define MC_PREFS_WLABEL "Window size (next launch):"
/* Credits / Help text: paragraphs joined by two CRs (C89 limits a string literal to 509 characters) */
int  mc_dlg_text(int kind, char *out, long max);      /* MC_DLG_HELP / MC_DLG_CREDITS; returns the length */
#define MC_ABOUT_LIBS "macTLS \341 BearSSL \341 EB Garamond \341 H264 Classic \341 h264bsd"
#define MC_ABOUT_AI   "Built with AI assistance (Claude)"

/* About window pixels (metal, frame, close button, buttons; the motif when no_art), same primitives as 0.8 */
void mc_dlg_about_render(const McDlgGeom *g, McCanvas *cv, int no_art);
/* host mock-ups (the Mac draws the real thing): text runs of a dialog, window pixels of Preferences/Help/Credits.
   Runs: out[] gets <= max McRuns. */
int  mc_dlg_runs(int kind, int mode, int g3, const char *win_choice, McRun *out, int max);
void mc_dlg_render(int kind, int mode, int g3, McCanvas *cv);

#endif
