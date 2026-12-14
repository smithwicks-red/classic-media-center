/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_opts.c -- (0.8) options, prefs lines, variant notes. See mc_opts.h.
*/
#include <stdio.h>
#include <string.h>
#include "mc_variant.h"
#include "mc_opts.h"

void mo_defaults(McOpts *o, int variant_g3)
{
    o->depth16 = variant_g3 ? 1 : 0;
    o->smooth = 1;
    o->skip_never = 0;
    o->hint_shown = 0;
    o->dl_first = 0;            /* (1.0) */
    o->insecure = 0;
    o->posters = 1;
    o->winsize = MO_WIN_AUTO;   /* (F12) */
    o->dlfolder[0] = 0;
    o->dlref = 0; o->dlvref = 0; o->dldir = 0L;
}

int mo_dlfolder_valid(const char *path)
{
    const char *c;
    if (path == NULL || strlen(path) > 255) return 0;
    c = strchr(path, ':');
    if (c == NULL || c == path) return 0;                  /* no volume name */
    if (strchr(path, '\015') != NULL || strchr(path, '\012') != NULL) return 0;
    return 1;
}

int mo_dlfolder_resolve(McOpts *o, int (*resolve)(void *ref, const char *path, short *vref, long *dir), void *ref)
{
    short v = 0; long d = 0;
    o->dlref = 0;
    if (o->dlfolder[0] == 0) return 0;
    if (mo_dlfolder_valid(o->dlfolder) && resolve != NULL && resolve(ref, o->dlfolder, &v, &d) == 0)
    {
        o->dlref = 1; o->dlvref = v; o->dldir = d;
        return 1;
    }
    o->dlfolder[0] = 0;
    return -1;
}

int mo_choose_allowed(int busy, int streaming) { return !busy && !streaming; }

long mo_prefs10_text(const McOpts *o, char *out, long outMax)
{
    char t[400];
    t[0] = 0;
    strcat(t, o->dl_first ? "download_first=on\015" : "download_first=off\015");
    strcat(t, o->insecure ? "skip_cert_checks=on\015" : "skip_cert_checks=off\015");
    strcat(t, o->posters ? "posters=on\015" : "posters=off\015");
    if (o->winsize == MO_WIN_LARGE) strcat(t, "window_size=large\015");        /* (F12) only when not Automatic */
    else if (o->winsize == MO_WIN_COMPACT) strcat(t, "window_size=compact\015");
    if (o->dlfolder[0] && mo_dlfolder_valid(o->dlfolder))
    {
        strcat(t, "downloads_folder=");
        strcat(t, o->dlfolder);
        strcat(t, "\015");
    }
    if (outMax <= 0) return 0;
    if ((long)strlen(t) >= outMax) t[0] = 0;
    strcpy(out, t);
    return (long)strlen(out);
}

static int OnOff(const char *v, long vn, int *dst)
{
    if (vn == 2 && strncmp(v, "on", 2) == 0) { *dst = 1; return 1; }
    if (vn == 3 && strncmp(v, "off", 3) == 0) { *dst = 0; return 1; }
    return 0;
}

long mo_prefs_text(const McOpts *o, int variant_g3, char *out, long outMax)
{
    char t[160];
    (void)variant_g3;           /* (fix round 1) the lines no longer depend on the build */
    t[0] = 0;
    /* ALWAYS written, both builds, so the other build never reads a missing
       line as "my default" and erases the user's choice */
    strcat(t, o->depth16 ? "depth16=on\015" : "depth16=off\015");
    strcat(t, o->smooth ? "order=smooth\015" : "order=sharp\015");
    strcat(t, o->skip_never ? "decoder_skip=never\015" : "decoder_skip=auto\015");
    if (o->hint_shown) strcat(t, "g4_hint=shown\015");
    if (outMax <= 0) return 0;
    if ((long)strlen(t) >= outMax) t[0] = 0;
    strcpy(out, t);
    return (long)strlen(out);
}

static int Eq(const char *a, long n, const char *b)
{
    return (long)strlen(b) == n && strncmp(a, b, (size_t)n) == 0;
}

static int OneLine(McOpts *o, const char *l, long n)
{
    const char *eq = NULL, *v;
    long k, vn, i;
    while (n > 0 && (l[n - 1] == ' ' || l[n - 1] == '\t')) n--;
    while (n > 0 && (*l == ' ' || *l == '\t')) { l++; n--; }
    for (i = 0; i < n; i++) if (l[i] == '=') { eq = l + i; break; }
    if (eq == NULL) return 0;
    k = (long)(eq - l);
    v = eq + 1;
    vn = n - k - 1;
    if (Eq(l, k, "depth16"))
    {
        if (Eq(v, vn, "on")) { o->depth16 = 1; return 1; }
        if (Eq(v, vn, "off")) { o->depth16 = 0; return 1; }
    }
    else if (Eq(l, k, "order"))
    {
        if (Eq(v, vn, "smooth")) { o->smooth = 1; return 1; }
        if (Eq(v, vn, "sharp")) { o->smooth = 0; return 1; }
    }
    else if (Eq(l, k, "decoder_skip"))
    {
        if (Eq(v, vn, "never")) { o->skip_never = 1; return 1; }
        if (Eq(v, vn, "auto")) { o->skip_never = 0; return 1; }
    }
    else if (Eq(l, k, "g4_hint"))
    {
        if (Eq(v, vn, "shown")) { o->hint_shown = 1; return 1; }
    }
    else if (Eq(l, k, "download_first")) return OnOff(v, vn, &o->dl_first);   /* (1.0) */
    else if (Eq(l, k, "skip_cert_checks")) return OnOff(v, vn, &o->insecure);
    else if (Eq(l, k, "posters")) return OnOff(v, vn, &o->posters);
    else if (Eq(l, k, "window_size"))                                   /* (F12) */
    {
        if (Eq(v, vn, "auto")) { o->winsize = MO_WIN_AUTO; return 1; }
        if (Eq(v, vn, "large")) { o->winsize = MO_WIN_LARGE; return 1; }
        if (Eq(v, vn, "compact")) { o->winsize = MO_WIN_COMPACT; return 1; }
    }
    else if (Eq(l, k, "downloads_folder"))
    {
        char tmp[256];
        if (vn <= 0 || vn >= (long)sizeof tmp) return 0;
        memcpy(tmp, v, (size_t)vn);
        tmp[vn] = 0;
        if (!mo_dlfolder_valid(tmp)) return 0;      /* (F10) no volume-less paths */
        strcpy(o->dlfolder, tmp);
        return 1;
    }
    return 0;
}

int mo_prefs_apply(McOpts *o, const char *text)
{
    const char *p = text, *s;
    int used = 0;
    while (*p)
    {
        s = p;
        while (*p && *p != '\015' && *p != '\012') p++;
        used += OneLine(o, s, (long)(p - s));
        while (*p == '\015' || *p == '\012') p++;
    }
    return used;
}

int mo_smooth_active(const McOpts *o, int variant_g3, int cpu_g3)
{
    (void)cpu_g3;               /* (fix round 1) the G4 build never reorders: 0.7b behaviour */
    return o->smooth && variant_g3;
}

int mcv_note(int variant_g3, int cpu_g3, int has_altivec)
{
    if (variant_g3 && has_altivec) return MCV_NOTE_G3_ON_G4;
    if (!variant_g3 && cpu_g3 && !has_altivec) return MCV_NOTE_G4_ON_G3;
    return MCV_NOTE_NONE;
}

void mcv_banner(int variant_g3, int cpu_g3, int has_altivec, char *out, long outMax)
{
    char t[64];
    sprintf(t, "%s %s%s", MC_VERSION, variant_g3 ? "G3" : "G4",
            mcv_note(variant_g3, cpu_g3, has_altivec) == MCV_NOTE_G3_ON_G4
            ? " (G3 build on a G4)" : "");
    if (outMax <= 0) return;
    if ((long)strlen(t) >= outMax) t[outMax - 1] = 0;
    strcpy(out, t);
}

int mcv_altivec_from_ppcf(unsigned long ppcf)
{
    return (ppcf & (1UL << 4)) != 0;      /* gestaltPowerPCHasVectorInstructions */
}

short mo_text_font(short id280, short fallback) { return id280 != 0 ? id280 : fallback; }
int   mo_help_item_hit(int menu, int item, int helpItem)
{
    return menu == MO_HELP_MENU_ID && helpItem > 0 && item == helpItem;
}

const char *mo_winsize_name(int pref)
{
    return pref == MO_WIN_LARGE ? "Large" : pref == MO_WIN_COMPACT ? "Compact" : "Automatic";
}

int mo_layout_pick(int pref, int scr_w, int scr_h, char *why, long whyMax)
{
    char t[200];
    int  mode, fits = scr_w >= MO_LARGE_MIN_W && scr_h >= MO_LARGE_MIN_H;
    if (pref == MO_WIN_LARGE)
    {
        mode = fits ? 2 : 1;
        sprintf(t, fits ? "Window: Large (760x540), chosen in Preferences; screen %dx%d."
                        : "Window: Compact (640x460): Large was chosen in Preferences but does not fit a %dx%d screen.", scr_w, scr_h);
    }
    else if (pref == MO_WIN_COMPACT)
    {
        mode = 1;
        sprintf(t, "Window: Compact (640x460), chosen in Preferences; screen %dx%d.", scr_w, scr_h);
    }
    else
    {
        mode = (scr_w >= MO_AUTO_MIN_W && scr_h >= MO_AUTO_MIN_H) ? 2 : 1;
        sprintf(t, mode == 2 ? "Window: Large (760x540), automatic: screen %dx%d is at least 1024x768."
                             : "Window: Compact (640x460), automatic: screen %dx%d is smaller than 1024x768.", scr_w, scr_h);
    }
    if (why != NULL && whyMax > 0) { if ((long)strlen(t) >= whyMax) t[whyMax - 1] = 0; strcpy(why, t); }
    return mode;
}
