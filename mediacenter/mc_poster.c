/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_poster.c -- (1.0) poster state machine and URLs. See mc_poster.h.
*/
#include <string.h>
#include "mc_poster.h"
#include "mc_core.h"

static void scpy(char *d, const char *s, long n)
{
    long k = (long)strlen(s);
    if (k >= n) k = n - 1;
    memcpy(d, s, (size_t)k);
    d[k] = 0;
}

void mpo_init(McPoster *p, const McPosterOps *ops)
{
    memset(p, 0, sizeof *p);
    p->ops = *ops;
    p->enabled = 1;
    p->state = MPO_IDLE;
}

static void cache_clear(McPoster *p)
{
    int i;
    for (i = 0; i < MPO_CACHE; i++)
        if (p->c[i].img != NULL)
        {
            if (p->ops.release) p->ops.release(p->ops.ref, p->c[i].img);
            p->c[i].img = NULL;
            p->c[i].url[0] = 0;
        }
    p->img = NULL;
}

static void stop_fetch(McPoster *p)
{
    if (p->state == MPO_FETCHING)
    {
        if (p->ops.cancel) p->ops.cancel(p->ops.ref);
        p->cancels++;
    }
}

void mpo_free(McPoster *p)
{
    stop_fetch(p);
    cache_clear(p);
    p->state = MPO_IDLE;
}

static int lookup(McPoster *p, const char *url)
{
    int i;
    for (i = 0; i < MPO_CACHE; i++)
        if (p->c[i].img != NULL && strcmp(p->c[i].url, url) == 0)
        {
            p->c[i].used = ++p->clock;
            return i;
        }
    return -1;
}

/* settle or show from the cache */
static void retarget(McPoster *p, unsigned long now)
{
    int i;
    p->img = NULL;
    p->since = now;
    p->tries = 0;
    if (!p->enabled || p->want[0] == 0) { p->state = p->want[0] ? MPO_FALLBACK : MPO_IDLE; return; }
    i = lookup(p, p->want);
    if (i >= 0) { p->img = p->c[i].img; p->state = MPO_SHOWN; p->hits++; return; }
    p->state = p->blocked ? MPO_BLOCKED : MPO_SETTLING;
}

void mpo_enable(McPoster *p, int on)
{
    on = on != 0;
    if (on == p->enabled) return;
    stop_fetch(p);
    p->enabled = on;
    if (!on) cache_clear(p);
    retarget(p, p->since);
}

void mpo_select(McPoster *p, const char *url, unsigned long now)
{
    if (url == NULL) url = "";
    if (strcmp(url, p->want) == 0 && p->state != MPO_IDLE) return;  /* same row */
    stop_fetch(p);
    scpy(p->want, url, MPO_URLMAX);
    retarget(p, now);
}

void mpo_set_blocked(McPoster *p, int on, unsigned long now)
{
    on = on != 0;
    if (on == p->blocked) return;
    p->blocked = on;
    if (on)
    {
        if (p->state == MPO_FETCHING || p->state == MPO_SETTLING)
        {
            stop_fetch(p);
            p->state = MPO_BLOCKED;
        }
    }
    else if (p->state == MPO_BLOCKED)
    {
        p->state = MPO_SETTLING;
        p->since = now;
    }
}

void mpo_cancelled(McPoster *p, unsigned long now)
{
    if (p->state != MPO_FETCHING) return;
    p->cancels++;
    if (++p->tries >= MPO_RETRIES) { p->fails++; p->state = MPO_FALLBACK; return; }
    p->state = p->blocked ? MPO_BLOCKED : MPO_SETTLING;
    p->since = now;
}

int mpo_block_wanted(int busy, int streaming, int film_playing)
{
    return busy != 0 || streaming != 0 || film_playing != 0;
}

void mpo_idle(McPoster *p, unsigned long now)
{
    if (p->state != MPO_SETTLING || p->blocked) return;
    if (now - p->since < MPO_SETTLE_TICKS) return;
    if (p->ops.start == NULL || p->ops.start(p->ops.ref, p->want, MPO_MAX_BYTES) != 0)
    {
        p->fails++;
        p->state = MPO_FALLBACK;
        return;
    }
    p->fetches++;
    p->state = MPO_FETCHING;
}

static int slot(McPoster *p)
{
    int i, best = 0;
    for (i = 0; i < MPO_CACHE; i++)
        if (p->c[i].img == NULL) return i;
    for (i = 1; i < MPO_CACHE; i++)
        if (p->c[i].used < p->c[best].used) best = i;
    if (p->ops.release) p->ops.release(p->ops.ref, p->c[best].img);
    p->c[best].img = NULL;
    p->evictions++;
    return best;
}

void mpo_done(McPoster *p, int ok, const unsigned char *data, long n)
{
    void *img = NULL;
    int   i;
    if (p->state != MPO_FETCHING) return;           /* stale answer */
    if (!ok || data == NULL || n <= 0 || n > MPO_MAX_BYTES
        || p->ops.decode == NULL || p->ops.decode(p->ops.ref, data, n, &img) != 0
        || img == NULL)
    {
        p->fails++;
        p->state = MPO_FALLBACK;
        return;
    }
    p->decodes++;
    i = slot(p);
    scpy(p->c[i].url, p->want, MPO_URLMAX);
    p->c[i].img = img;
    p->c[i].used = ++p->clock;
    p->img = img;
    p->state = MPO_SHOWN;
}

int mpo_state(const McPoster *p) { return p->state; }
void *mpo_image(const McPoster *p) { return p->state == MPO_SHOWN ? p->img : NULL; }

/* ---------------- URLs ---------------- */
static int safe(const char *s, const char *extra)
{
    if (s == NULL || *s == 0) return 0;
    for (; *s; s++)
    {
        char c = *s;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            continue;
        if (strchr(extra, c) == NULL) return 0;
    }
    return 1;
}

static int join(char *out, long max, const char *a, const char *b, const char *c)
{
    if ((long)(strlen(a) + strlen(b) + strlen(c)) >= max) { if (max > 0) out[0] = 0; return -1; }
    strcpy(out, a); strcat(out, b); strcat(out, c);
    return 0;
}

int mpo_url_ia(const char *identifier, char *out, long max)
{
    if (!safe(identifier, "-_.")) { if (max > 0) out[0] = 0; return -1; }
    return join(out, max, "https://archive.org/services/img/", identifier, "");
}

int mpo_url_yt(const char *id, char *out, long max)
{
    if (!safe(id, "-_") || strlen(id) > 16) { if (max > 0) out[0] = 0; return -1; }
    return join(out, max, "https://i.ytimg.com/vi/", id, "/mqdefault.jpg");
}

int mpo_url_pt(const char *host, const char *thumb, char *out, long max)
{
    if (thumb != NULL && (strncmp(thumb, "https://", 8) == 0 || strncmp(thumb, "http://", 7) == 0)
        && safe(thumb, ":/-_.~%?=&"))
        return join(out, max, thumb, "", "");
    if (!safe(host, "-.:") || thumb == NULL || thumb[0] != '/' || !safe(thumb, "/-_.~"))
    { if (max > 0) out[0] = 0; return -1; }
    return join(out, max, "https://", host, thumb);
}

int mpo_url_nasa(const char *nasa_id, const char *link, char *out, long max)
{
    char t[MPO_URLMAX];
    long n;
    if (link != NULL && link[0])
    {
        n = (long)strlen(link);
        if (n > 10 && strcmp(link + n - 10, "~thumb.jpg") == 0 && safe(link, ":/-_.~%")
            && (strncmp(link, "https://", 8) == 0 || strncmp(link, "http://", 7) == 0))
        {
            if (strncmp(link, "http://", 7) == 0)   /* NASA: http -> https (the proxy path) */
                return join(out, max, "https://", link + 7, "");
            return join(out, max, link, "", "");
        }
    }
    if (!safe(nasa_id, "-_.") || strlen(nasa_id) * 2 + 48 >= sizeof t) { if (max > 0) out[0] = 0; return -1; }
    strcpy(t, "/"); strcat(t, nasa_id); strcat(t, "~thumb.jpg");
    {
        char u[MPO_URLMAX];
        if (join(u, (long)sizeof u, "https://images-assets.nasa.gov/video/", nasa_id, t) != 0)
        { if (max > 0) out[0] = 0; return -1; }
        return join(out, max, u, "", "");
    }
}

/* ---- (F10 R10#16) NASA duration ---- */
int mpo_url_nasa_meta(const char *nasa_id, char *out, long max)
{
    if (max > 0) out[0] = 0;
    if (nasa_id == NULL || !safe(nasa_id, "-_.") || strlen(nasa_id) * 2 + 64 >= (size_t)MPO_URLMAX) return -1;
    return join(out, max, "https://images-assets.nasa.gov/video/", nasa_id, "/metadata.json");
}

void *mpo_dur_img(long seconds) { return (void *)(unsigned long)(seconds + 1L); }
long  mpo_dur_of(const void *img) { return img == NULL ? 0L : (long)((unsigned long)img - 1UL); }

int mpo_dur_decode(const unsigned char *data, long n, void **img)
{
    long d;
    *img = NULL;
    if (data == NULL || n <= 0 || data[n] != 0) return -1;
    d = mc_dur_nasa_meta((const char *)data);
    if (d <= 0) return -1;
    *img = mpo_dur_img(d);
    return 0;
}

void mpo_url_host(const char *url, char *out, int max)
{
    const char *p = strstr(url, "://");
    int n = 0;
    if (max <= 0) return;
    p = p != NULL ? p + 3 : url;
    {   /* skip user:pass@ (before the first / ? #) */
        const char *q = p, *at = NULL;
        while (*q != 0 && *q != '/' && *q != '?' && *q != '#') { if (*q == '@') at = q; q++; }
        if (at != NULL) p = at + 1;
    }
    while (*p != 0 && *p != '/' && *p != '?' && *p != '#' && *p != ':' && n < max - 1) out[n++] = *p++;
    out[n] = 0;
}
