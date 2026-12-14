/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_depth.c -- (0.8) screen-depth state machine + Depth Switch helpers.
    Strict C89, portable. See mc_depth.h.
*/
#include <stdio.h>
#include <string.h>
#include "mc_depth.h"

void mcd_init(McDepth *d, int enabled)
{
    memset(d, 0, sizeof *d);
    d->enabled = enabled != 0;
}

/* at 16 bits or less nothing to do; deeper and 16 is offered: switch */
static McDepthAct Consider(McDepth *d, int cur, int has16)
{
    McDepthAct a;
    a.act = MCD_A_NONE;
    a.depth = 0;
    if (!d->enabled || !d->playing || d->suspended || d->switched) return a;
    if (cur > MCD_DEPTH_TARGET && has16)
    {
        d->saved = cur;
        d->switched = 1;
        d->sets++;
        a.act = MCD_A_SET;
        a.depth = MCD_DEPTH_TARGET;
    }
    return a;
}

static McDepthAct Restore(McDepth *d, int cur)
{
    McDepthAct a;
    a.act = MCD_A_NONE;
    a.depth = 0;
    if (d->switched)
    {
        d->switched = 0;
        if (cur != MCD_DEPTH_TARGET) return a;   /* the user changed it: forget */
        d->restores++;
        a.act = MCD_A_RESTORE;
        a.depth = d->saved;
    }
    return a;
}

McDepthAct mcd_event(McDepth *d, int ev, int cur, int has16, int to_player)
{
    McDepthAct a;
    a.act = MCD_A_NONE;
    a.depth = 0;
    switch (ev)
    {
    case MCD_EV_PLAY:
        if (!d->playing) d->player_seen = 0;
        d->playing = 1;                 /* a second PLAY never re-saves */
        if (d->suspended && !d->switched) d->bg_restored = 1;  /* wait for the player in front */
        return Consider(d, cur, has16);
    case MCD_EV_STOP:
    case MCD_EV_CLOSE:
    case MCD_EV_QUIT:                   /* suspended or not */
        d->playing = 0;
        d->player_seen = 0;
        d->bg_restored = 0;
        return Restore(d, cur);
    case MCD_EV_SUSPEND:                /* a hint only: mcd_front decides */
        (void)to_player;
        d->suspended = 1;
        return a;
    case MCD_EV_RESUME:
        d->suspended = 0;
        d->bg_restored = 0;
        if (d->playing && d->switched && cur > MCD_DEPTH_TARGET && has16)
        {   /* kept at 16 over the suspend, but someone raised it */
            d->sets++;
            a.act = MCD_A_SET;
            a.depth = MCD_DEPTH_TARGET;
            return a;
        }
        return Consider(d, cur, has16);
    case MCD_EV_ENABLE:
        d->enabled = 1;
        return Consider(d, cur, has16);
    case MCD_EV_DISABLE:
        d->enabled = 0;
        d->bg_restored = 0;
        return Restore(d, cur);
    }
    return a;
}

McDepthAct mcd_front(McDepth *d, int cur, int has16, int front_is_player,
                     int front_is_self, int player_running)
{
    McDepthAct a;
    a.act = MCD_A_NONE;
    a.depth = 0;
    if (!d->playing || !d->suspended) return a;
    if (player_running) d->player_seen = 1;
    if (!player_running && d->player_seen)
    {   /* QuickTime Player quit: the film is over */
        d->playing = 0;
        d->player_seen = 0;
        d->bg_restored = 0;
        return Restore(d, cur);
    }
    if (front_is_player || front_is_self)
    {
        if (d->switched && cur != 0 && cur != MCD_DEPTH_TARGET)
        {   /* the user set another depth: let go, never fight it */
            d->switched = 0;
            d->bg_restored = 0;
            return a;
        }
        if (!d->switched && d->bg_restored && front_is_player && player_running
            && d->enabled && cur > MCD_DEPTH_TARGET && has16)
        {
            d->saved = cur;
            d->switched = 1;
            d->bg_restored = 0;
            d->sets++;
            a.act = MCD_A_SET;
            a.depth = MCD_DEPTH_TARGET;
        }
        return a;
    }
    if (d->switched)
    {   /* any other app in front */
        a = Restore(d, cur);
        d->bg_restored = (a.act == MCD_A_RESTORE);
    }
    return a;
}

int mcd_active(const McDepth *d)
{
    return d->switched != 0;
}

/* ---------------- Depth Switch tool ---------------- */

int mcd_parse_mode(const char *text, long n, int *target)
{
    long i = 0;
    int  v = 0, digits = 0;
    if (text == NULL || n <= 0) return 0;
    while (i < n && (text[i] == ' ' || text[i] == '\t' || text[i] == '\015'
                     || text[i] == '\012')) i++;
    while (i < n && text[i] >= '0' && text[i] <= '9' && digits < 4)
    {
        v = v * 10 + (text[i] - '0');
        digits++;
        i++;
    }
    while (i < n && (text[i] == ' ' || text[i] == '\t' || text[i] == '\015'
                     || text[i] == '\012')) i++;
    if (i < n && text[i] != 0) return 0;      /* trailing junk */
    if (v != 16 && v != 32) return 0;
    *target = v;
    return 1;
}

int mcd_tool_target(int have_mode, int mode, int cur)
{
    if (have_mode && (mode == 16 || mode == 32)) return mode;
    return cur > 16 ? 16 : 32;
}

void mcd_fmt_time(unsigned long secs, char *out)
{
    unsigned long days = secs / 86400UL, rem = secs % 86400UL;
    long z, era, doe, yoe, y, doy, mp, d, m;
    /* civil-from-days (H. Hinnant) with the epoch moved to 1904-01-01:
       1970-01-01 is 24107 days after 1904-01-01, and the algorithm's
       day 0 is 1970-01-01 */
    z = (long)days - 24107L;
    z += 719468L;
    era = (z >= 0 ? z : z - 146096L) / 146097L;
    doe = z - era * 146097L;
    yoe = (doe - doe / 1460L + doe / 36524L - doe / 146096L) / 365L;
    y = yoe + era * 400L;
    doy = doe - (365L * yoe + yoe / 4L - yoe / 100L);
    mp = (5L * doy + 2L) / 153L;
    d = doy - (153L * mp + 2L) / 5L + 1L;
    m = mp < 10L ? mp + 3L : mp - 9L;
    if (m <= 2L) y++;
    sprintf(out, "%04ld-%02ld-%02ld %02ld:%02ld:%02ld", y, m, d,
            (long)(rem / 3600UL), (long)((rem / 60UL) % 60UL), (long)(rem % 60UL));
}

void mcd_log_line(unsigned long secs, int before, int after, int have_mode,
                  int mode, int err, char *out, long outMax)
{
    char t[24], line[120];
    mcd_fmt_time(secs, t);
    if (have_mode)
        sprintf(line, "%s before %d after %d (mode file: %d)%s\015", t, before, after,
                mode, err ? " SetDepth failed" : "");
    else
        sprintf(line, "%s before %d after %d (toggle)%s\015", t, before, after,
                err ? " SetDepth failed" : "");
    if ((long)strlen(line) >= outMax) line[outMax > 0 ? outMax - 1 : 0] = 0;
    if (outMax > 0) strcpy(out, line);
}

int mcd_playing(const McDepth *d) { return d->playing != 0; }

int mcd_play_depth(int enabled, int cur, int has16)
{
    if (cur <= 0) return MCD_DEPTH_TARGET;
    if (enabled && has16 && cur > MCD_DEPTH_TARGET) return MCD_DEPTH_TARGET;
    return cur;
}
