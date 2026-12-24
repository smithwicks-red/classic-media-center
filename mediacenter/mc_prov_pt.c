/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_prov_pt.c -- (0.7b) provider "peertube": SepiaSearch + PeerTube.

    Strict C89, portable, no malloc. Search: SepiaSearch (the PeerTube
    search engine, https://sepiasearch.org/api/v1/search/videos). Each hit
    names the instance that serves the video; the item id packs both:
        "<instance host[:port]>/<video uuid>"   e.g. vod.newellijay.tv/57340f77-...
    Item: https://<host>/api/v1/videos/<uuid>. Its files[] are plain MP4
    web videos (fileUrl, resolution.id, size, fps): direct, static, Range
    capable, https. streamingPlaylists[] (HLS) are NOT used: their files
    are fragmented MP4 parts, not whole films.

    Verified against real answers recorded on the OS 9 VM (fixtures/
    pt_sepia_search.json, pt_video_popeye_pres.json). Not read: the
    descriptions and thumbnails (McJson cuts strings at 255 chars; the
    longest URL we keep is ~90 chars, so McJson and the 8 KB URL pool
    are unchanged).

    File order (McMeta.cand, "Play the item"): G4/other: the tallest file
    of at most 480 lines first (360p, 480p preferred), then the taller
    ones, smallest first. G3: the tallest file that mc_g3_verdict calls
    "plays" at the CPU's MHz, then the rest. McMeta.files[] keeps the
    server's order. On a G3 a file over budget still goes through
    mc_g3_lighter (PeerTube files of one film share one key).

    allow_host: only hosts that an item request or a file URL of an item
    named (small ring of MCPT_HOSTS), never a fixed list.
*/
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "mc_provider.h"

const char *mc_pt_search_base = "https://sepiasearch.org";

#define MCPT_PAGE   25            /* hits per search page (= MC_MAXHITS) */
#define MCPT_HOSTS  8
#define MCPT_HOSTMAX 100

/* ---------------- small helpers ---------------- */

static void Cpy(char *d, const char *s, long cap)
{
    long n = (long)strlen(s);
    if (n > cap - 1) n = cap - 1;
    memcpy(d, s, (size_t)n);
    d[n] = 0;
}

static int Lc(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int HostChar(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
           || (c >= '0' && c <= '9') || c == '.' || c == '-';
}

/* host[:port] at s (up to / ? # or end) -> out lower-case; 0 ok */
static int GetHost(const char *s, char *out, long cap, char *bare)
{
    long n = 0, nb = 0;
    int  colon = 0;
    while (*s && *s != '/' && *s != '?' && *s != '#')
    {
        if (*s == ':' && !colon && n > 0) colon = 1;
        else if (colon && !(*s >= '0' && *s <= '9')) return -1;
        else if (!colon && !HostChar((unsigned char)*s)) return -1;
        if (n >= cap - 1) return -1;
        out[n++] = (char)Lc((unsigned char)*s);
        if (!colon)
        {
            if (nb >= MCPT_HOSTMAX - 1) return -1;   /* (M70-F3) bound bare */
            bare[nb++] = (char)Lc((unsigned char)*s);
        }
        s++;
    }
    out[n] = 0;
    bare[nb] = 0;
    return (n > 0 && nb > 0 && nb < MCPT_HOSTMAX) ? 0 : -1;
}

/* the part after "scheme://": NULL if not http(s) */
static const char *After(const char *url, int *https)
{
    if (strncmp(url, "https://", 8) == 0) { *https = 1; return url + 8; }
    if (strncmp(url, "http://", 7) == 0) { *https = 0; return url + 7; }
    return NULL;
}

/* ---------------- allow_host ---------------- */

static char gHosts[MCPT_HOSTS][MCPT_HOSTMAX];
static int  gHostN, gHostNext;

void mc_pt_forget_hosts(void)
{
    gHostN = 0;
    gHostNext = 0;
}

static void AllowAdd(const char *bare)
{
    int i;
    for (i = 0; i < gHostN; i++)
        if (strcmp(gHosts[i], bare) == 0) return;
    Cpy(gHosts[gHostNext], bare, MCPT_HOSTMAX);
    gHostNext = (gHostNext + 1) % MCPT_HOSTS;
    if (gHostN < MCPT_HOSTS) gHostN++;
}

static int PT_AllowHost(const char *host)
{
    int  i;
    char b[MCPT_HOSTMAX];
    long n = 0;
    for (; host[n] && n < MCPT_HOSTMAX - 1; n++) b[n] = (char)Lc((unsigned char)host[n]);
    b[n] = 0;
    for (i = 0; i < gHostN; i++)
        if (strcmp(gHosts[i], b) == 0) return 1;
    return 0;
}

/* ---------------- item id "host[:port]/uuid" ---------------- */

/* 0 ok: host (with port), bare host, uuid */
static int SplitId(const char *id, char *host, char *bare, char *uuid)
{
    const char *sl = strchr(id, '/');
    long n, i;
    char tmp[MC_IDMAX];
    if (sl == NULL || sl == id) return -1;
    n = (long)(sl - id);
    if (n >= (long)sizeof tmp) return -1;
    memcpy(tmp, id, (size_t)n);
    tmp[n] = 0;
    if (GetHost(tmp, host, MCPT_HOSTMAX + 8, bare) != 0) return -1;
    sl++;
    n = (long)strlen(sl);
    if (n < 8 || n > 40) return -1;
    for (i = 0; i < n; i++)
    {
        int c = (unsigned char)sl[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
              || (c >= '0' && c <= '9') || c == '-' || c == '_'))
            return -1;
    }
    strcpy(uuid, sl);
    return 0;
}

/* ---------------- search ---------------- */

static long gStart;

static int PT_SearchReq(const McProvider *p, const char *terms, int scope,
                        int page, McReq *r)
{
    char esc[400], tt[210];
    const char *t;
    long tn;
    (void)p;
    (void)scope;
    for (t = terms; *t == ' '; t++) {}
    if (*t == 0) return -1;
    if (strlen(t) >= 200) return -2;
    Cpy(tt, t, (long)sizeof tt);
    for (tn = (long)strlen(tt); tn > 0 && tt[tn - 1] == ' '; tn--) tt[tn - 1] = 0;
    t = tt;
    if (page < 1) page = 1;
    if (mc_query_escape(t, esc, (long)sizeof esc) != 0) return -2;
    gStart = (long)(page - 1) * MCPT_PAGE;
    if (strlen(mc_pt_search_base) + strlen(esc) + 80 >= (unsigned long)MC_URLMAX)
        return -2;
    sprintf(r->url, "%s/api/v1/search/videos?search=%s&start=%ld&count=%d"
            "&nsfw=false", mc_pt_search_base, esc, gStart, MCPT_PAGE);
    Cpy(r->logq, t, MCP_LOGQMAX);
    r->canned = NULL;
    r->cannedLen = 0;
    r->headers = NULL;
    return 0;
}

static struct
{
    char uuid[48], url[MC_URLMAX > 300 ? 300 : MC_URLMAX], ahost[MCPT_HOSTMAX];
    char thumb[MC_THUMBMAX];   /* (1.0) thumbnailUrl, else thumbnailPath */
    char title[MC_TITLEMAX], acc[MC_AUTHMAX], chan[MC_AUTHMAX];
    long dur;
    int  nsfw, live, urlBad;
} gH;
/* (1.0) the poster path of hit i of the last SepiaSearch answer */
static char gThumb[MC_MAXHITS][MC_THUMBMAX];
const char *mcpt_thumb(int i)
{
    return (i >= 0 && i < MC_MAXHITS) ? gThumb[i] : "";
}

static void search_cb(void *user, const McJson *j, int kind, const char *val,
                      long len)
{
    McSearch *s = (McSearch *)user;
    (void)len;
    if (j->depth == 1 && kind == MC_J_NUM && strcmp(j->key[0], "total") == 0)
    {
        s->numFound = atol(val);
        return;
    }
    if (j->depth == 3 && j->kind[2] == 'o' && strcmp(j->key[0], "data") == 0)
    {
        if (kind == MC_J_OBJ_BEGIN) { memset(&gH, 0, sizeof gH); return; }
        if (kind == MC_J_OBJ_END)
        {
            char host[MCPT_HOSTMAX + 8], bare[MCPT_HOSTMAX];
            const char *a;
            int  https;
            long n;
            host[0] = 0;
            if (gH.url[0] && !gH.urlBad && (a = After(gH.url, &https)) != NULL)
                if (GetHost(a, host, sizeof host, bare) != 0) host[0] = 0;
            if (host[0] == 0 && gH.ahost[0])
                if (GetHost(gH.ahost, host, sizeof host, bare) != 0) host[0] = 0;
            if (host[0] == 0 || gH.uuid[0] == 0 || gH.nsfw || gH.live) return;
            n = (long)strlen(host) + 1 + (long)strlen(gH.uuid);
            if (n >= MC_IDMAX || s->count >= MC_MAXHITS) return;
            memset(&s->tmp, 0, sizeof s->tmp);
            {
                long hn = (long)strlen(host);
                memcpy(s->tmp.identifier, host, (size_t)hn);
                s->tmp.identifier[hn] = '/';
                strcpy(s->tmp.identifier + hn + 1, gH.uuid);
            }
            Cpy(s->tmp.title, gH.title[0] ? gH.title : gH.uuid, MC_TITLEMAX);
            Cpy(s->tmp.author, gH.acc[0] ? gH.acc : gH.chan, MC_AUTHMAX);
            s->tmp.dur_s = gH.dur;
            Cpy(gThumb[s->count], gH.thumb, MC_THUMBMAX);  /* (1.0) */
            s->hits[s->count++] = s->tmp;
            return;
        }
        if (kind == MC_J_STR)
        {
            if (strcmp(j->key[2], "uuid") == 0) Cpy(gH.uuid, val, (long)sizeof gH.uuid);
            else if (strcmp(j->key[2], "thumbnailUrl") == 0 && !j->truncated
                     && strlen(val) < (size_t)MC_THUMBMAX)   /* (F10 R10#12) too long: dropped */
                Cpy(gH.thumb, val, MC_THUMBMAX);           /* (1.0) poster */
            else if (strcmp(j->key[2], "thumbnailPath") == 0 && !j->truncated
                     && strlen(val) < (size_t)MC_THUMBMAX
                     && strncmp(gH.thumb, "http", 4) != 0)
                Cpy(gH.thumb, val, MC_THUMBMAX);
            else if (strcmp(j->key[2], "name") == 0) Cpy(gH.title, val, MC_TITLEMAX);
            else if (strcmp(j->key[2], "url") == 0)
            {
                if (j->truncated) gH.urlBad = 1;
                else Cpy(gH.url, val, (long)sizeof gH.url);
            }
        }
        else if (kind == MC_J_NUM && strcmp(j->key[2], "duration") == 0)
            gH.dur = atol(val);
        else if (kind == MC_J_LIT)
        {
            if (strcmp(j->key[2], "nsfw") == 0) gH.nsfw = strcmp(val, "true") == 0;
            else if (strcmp(j->key[2], "isLive") == 0) gH.live = strcmp(val, "true") == 0;
        }
        return;
    }
    if (j->depth == 4 && j->kind[3] == 'o' && kind == MC_J_STR
        && strcmp(j->key[0], "data") == 0 && j->kind[2] == 'o')
    {
        if (strcmp(j->key[2], "account") == 0)
        {
            if (strcmp(j->key[3], "displayName") == 0) Cpy(gH.acc, val, MC_AUTHMAX);
            else if (strcmp(j->key[3], "host") == 0) Cpy(gH.ahost, val, MCPT_HOSTMAX);
        }
        else if (strcmp(j->key[2], "channel") == 0
                 && strcmp(j->key[3], "displayName") == 0)
            Cpy(gH.chan, val, MC_AUTHMAX);
    }
}

static void PT_SearchBegin(McSearch *s)
{
    memset(s, 0, sizeof(*s));
    s->numFound = -1;
    s->more = -1;
    mc_json_init(&s->j, search_cb, s);
}

static int PT_SearchFeed(McSearch *s, const char *buf, long n)
{
    return mc_json_feed(&s->j, buf, n);
}

static int PT_SearchEnd(McSearch *s)
{
    if (mc_json_finish(&s->j) != 0) return -1;
    if (s->numFound < 0) return -1;            /* not a SepiaSearch answer */
    s->more = (gStart + MCPT_PAGE < s->numFound) ? 1 : 0;
    return s->count;
}

/* ---------------- item ---------------- */

static int PT_ItemReq(const McProvider *p, const char *id, McReq *r)
{
    char host[MCPT_HOSTMAX + 8], bare[MCPT_HOSTMAX], uuid[48];
    (void)p;
    if (SplitId(id, host, bare, uuid) != 0) return -1;
    AllowAdd(bare);                       /* the instance the item names */
    sprintf(r->url, "https://%s/api/v1/videos/%s", host, uuid);
    r->logq[0] = 0;
    r->canned = NULL;
    r->cannedLen = 0;
    r->headers = NULL;
    return 0;
}

static struct
{
    char fileUrl[300], dlUrl[300], label[16];
    int  furlBad, dlBad, resId, has;
    unsigned long size;
} gF;
static long gAspK;
static int  gIsLive;

/* "1.3685" -> 1368 (thousandths, truncated) */
static long Thou(const char *s)
{
    long v = atol(s) * 1000L, mul = 100L;
    const char *d = strchr(s, '.');
    if (d != NULL)
        for (d++; *d >= '0' && *d <= '9' && mul > 0; d++, mul /= 10L)
            v += (*d - '0') * mul;
    return v;
}

/* the last path component, without ?query */
static void BaseName(const char *url, char *out, long cap)
{
    const char *q = strchr(url, '?');
    long n = q ? (long)(q - url) : (long)strlen(url), i = n;
    while (i > 0 && url[i - 1] != '/') i--;
    n -= i;
    if (n > cap - 1) n = cap - 1;
    memcpy(out, url + i, (size_t)n);
    out[n] = 0;
}

static int IsMp4(const char *name)
{
    long n = (long)strlen(name);
    if (n < 5) return 0;
    return (Lc((unsigned char)name[n - 4]) == '.' && Lc((unsigned char)name[n - 3]) == 'm'
            && Lc((unsigned char)name[n - 2]) == 'p' && name[n - 1] == '4')
           || (Lc((unsigned char)name[n - 4]) == '.' && Lc((unsigned char)name[n - 3]) == 'm'
               && Lc((unsigned char)name[n - 2]) == '4' && Lc((unsigned char)name[n - 1]) == 'v');
}

static void FileDone(McMeta *m)
{
    McFile *f;
    const char *u;
    char name[MC_NAMEMAX], bare[MCPT_HOSTMAX], host[MCPT_HOSTMAX + 8];
    const char *a;
    int  https, i;
    if (!gF.has) return;
    u = (!gF.furlBad && gF.fileUrl[0]) ? gF.fileUrl
        : ((!gF.dlBad && gF.dlUrl[0]) ? gF.dlUrl : "");
    if (m->nfiles >= MC_MAXFILES || u[0] == 0 || gF.resId <= 0
        || (a = After(u, &https)) == NULL || GetHost(a, host, sizeof host, bare) != 0
        || strlen(u) >= (unsigned long)MC_URLMAX)
    {
        m->droppedFiles++;
        return;
    }
    BaseName(u, name, (long)sizeof name);
    if (!IsMp4(name))                       /* webm etc.: not for us */
    {
        m->droppedFiles++;
        return;
    }
    for (i = 0; i < m->nfiles; i++)
        if (strcmp(m->files[i].name, name) == 0) return;   /* files+webVideoFiles */
    f = &m->files[m->nfiles];
    memset(f, 0, sizeof *f);
    f->uoff = mcp_pool_add(m, u);
    if (f->uoff == 0) { m->droppedFiles++; return; }
    AllowAdd(bare);
    Cpy(f->name, name, MC_NAMEMAX);
    Cpy(f->format, "h.264", MC_FMTMAX);          /* the moov decides */
    Cpy(f->codec, "avc1", 5);
    Cpy(f->title, gF.label[0] ? gF.label : "", MC_TITLEMAX);
    f->size = gF.size;
    f->height = gF.resId;
    f->width = 0;                                /* item_end: needs aspect */
    f->hint = mc_format_hint(f->format);
    f->state = MC_STATE_HINT;
    m->nfiles++;
}

static void item_cb(void *user, const McJson *j, int kind, const char *val,
                    long len)
{
    McMeta *m = (McMeta *)user;
    (void)len;
    if (j->depth == 1)
    {
        if (kind == MC_J_STR && strcmp(j->key[0], "name") == 0)
            Cpy(m->title, val, MC_TITLEMAX);
        else if (kind == MC_J_NUM && strcmp(j->key[0], "duration") == 0)
            m->dur_s = atol(val);
        else if (kind == MC_J_NUM && strcmp(j->key[0], "aspectRatio") == 0)
            gAspK = Thou(val);
        else if (kind == MC_J_LIT && strcmp(j->key[0], "isLive") == 0)
            gIsLive = strcmp(val, "true") == 0;
        return;
    }
    if (j->depth == 2 && j->kind[1] == 'o' && kind == MC_J_STR
        && strcmp(j->key[0], "account") == 0
        && strcmp(j->key[1], "displayName") == 0)
    {
        Cpy(m->author, val, MC_AUTHMAX);
        return;
    }
    if (!(j->kind[0] == 'o' && j->depth >= 3 && j->kind[1] == 'a'
          && (strcmp(j->key[0], "files") == 0
              || strcmp(j->key[0], "webVideoFiles") == 0)))
        return;                       /* incl. streamingPlaylists[]: skipped */
    if (j->depth == 3 && j->kind[2] == 'o')
    {
        if (kind == MC_J_OBJ_BEGIN) { memset(&gF, 0, sizeof gF); gF.has = 1; return; }
        if (kind == MC_J_OBJ_END) { FileDone(m); gF.has = 0; return; }
        if (kind == MC_J_STR)
        {
            if (strcmp(j->key[2], "fileUrl") == 0)
            {
                if (j->truncated) gF.furlBad = 1;
                else Cpy(gF.fileUrl, val, (long)sizeof gF.fileUrl);
            }
            else if (strcmp(j->key[2], "fileDownloadUrl") == 0)
            {
                if (j->truncated) gF.dlBad = 1;
                else Cpy(gF.dlUrl, val, (long)sizeof gF.dlUrl);
            }
        }
        else if (kind == MC_J_NUM && strcmp(j->key[2], "size") == 0)
        {
            unsigned long v = 0;
            const char *d;
            for (d = val; *d >= '0' && *d <= '9'; d++)
            {
                if (v > 429496729UL) { v = 0xFFFFFFFFUL; break; }
                v = v * 10UL + (unsigned long)(*d - '0');
            }
            gF.size = v;
        }
    }
    else if (j->depth == 4 && j->kind[3] == 'o' && j->kind[2] == 'o'
             && strcmp(j->key[2], "resolution") == 0)
    {
        if (kind == MC_J_NUM && strcmp(j->key[3], "id") == 0) gF.resId = (int)atol(val);
        else if (kind == MC_J_STR && strcmp(j->key[3], "label") == 0)
            Cpy(gF.label, val, (long)sizeof gF.label);
    }
}

static void PT_ItemBegin(McMeta *m)
{
    memset(m, 0, sizeof(*m));
    memset(&gF, 0, sizeof gF);
    gAspK = 0;
    gIsLive = 0;
    mc_json_init(&m->j, item_cb, m);
}

static int PT_ItemFeed(McMeta *m, const char *buf, long n)
{
    return mc_json_feed(&m->j, buf, n);
}

/* does file i (height h) play on this CPU at 100% rank? */
static int Plays(int h, int w, long mhz)
{
    return mc_g3_verdict(mhz, w, h, 0L, MC_PCLASS_MAIN, 0, NULL) == MC_G3_PLAYS;
}

/* order key: lower plays first */
static long RankClassic(const McFile *f, int g3, long mhz)
{
    long h = f->height;
    int  good = g3 ? Plays(f->height, f->width, mhz) : (h <= 480);
    return good ? 100000L - h : 100000L + h;     /* good: tall first; else small first */
}

/* (0.8) smooth-first (mc_smooth) = lowest/lightest first; else the 0.7b order */
static long Rank(const McFile *f, int g3, long mhz)
{
    if (mc_smooth()) return (long)f->height;
    return RankClassic(f, g3, mhz);
}

static int PT_ItemEnd(McMeta *m)
{
    int  i, j, g3 = mc_cpu_g3();
    long mhz = mc_cpu_mhz();
    long asp = (gAspK >= 500 && gAspK <= 3000) ? gAspK : 1778L;
    unsigned long key = 5381UL;
    int  order[MC_MAXFILES];
    const char *t;

    if (mc_json_finish(&m->j) != 0) return -1;
    if (m->title[0] == 0 && m->nfiles == 0) return -2;      /* not found */
    if (gIsLive) m->nfiles = 0, m->ncand = 0;
    for (t = m->title; *t; t++) key = (key * 33UL + (unsigned char)*t) & 0x7FFFFFFFUL;
    for (i = 0; i < m->nfiles; i++)
    {
        McFile *f = &m->files[i];
        f->width = (int)(((f->height * asp + 500L) / 1000L + 1L) & ~1L);
        if (f->width < 2) f->width = 2;
        if (m->dur_s > 0 && f->size > 0)
        {
            unsigned long k = f->size / 125UL / (unsigned long)m->dur_s;
            f->kbps = (unsigned short)(k > 65535UL ? 65535UL : k);
        }
        f->key = key;           /* one film per item */
        f->skey = key ^ (unsigned long)(f->height * 7 + 1);
        order[i] = i;
    }
    /* insertion sort by Rank (stable) */
    for (i = 1; i < m->nfiles; i++)
    {
        int v = order[i];
        long rv = Rank(&m->files[v], g3, mhz);
        for (j = i - 1; j >= 0 && Rank(&m->files[order[j]], g3, mhz) > rv; j--)
            order[j + 1] = order[j];
        order[j + 1] = v;
    }
    m->ncand = 0;
    for (i = 0; i < m->nfiles && m->ncand < MC_MAXCAND; i++)
        mc_file_cand(&m->files[order[i]], &m->cand[m->ncand++]);
    m->droppedCand = m->nfiles - m->ncand;
    return 0;
}

/* ---------------- media URLs ---------------- */

static int PT_MediaUrls(const McProvider *p, const char *id, const McMeta *m,
                        const McCand *c, char urls[][MC_URLMAX], int maxUrls)
{
    const char *u = mcp_pool_get(m, c->uoff);
    (void)p;
    (void)id;
    if (maxUrls < 1 || u[0] == 0 || strlen(u) >= (unsigned long)MC_URLMAX)
        return -1;
    strcpy(urls[0], u);
    return 1;
}

const McProvider mc_prov_peertube =
{
    MCP_ID_PEERTUBE, "peertube", "PeerTube (SepiaSearch)",
    MCP_F_HTTPS | MCP_F_VIA_PROXY, 0,
    "The answer was not what PeerTube usually sends.",
    "SepiaSearch sent something that is not a search result.",
    "That PeerTube server has no video by that name.",
    PT_SearchReq, PT_SearchBegin, PT_SearchFeed, PT_SearchEnd,
    PT_ItemReq, PT_ItemBegin, PT_ItemFeed, PT_ItemEnd,
    NULL, NULL, NULL,
    PT_MediaUrls, mc_g3_lighter, PT_AllowHost, NULL, NULL, NULL, NULL
};
