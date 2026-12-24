/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_prov_nasa.c -- (0.7d) provider "nasa": NASA Image and Video Library.

    Strict C89, portable, no malloc. No key. Shapes are NASA's published
    API (https://images.nasa.gov/docs/images.nasa.gov_api_docs.pdf) and
    are NOT yet recorded from the real service (NEEDS-GUEST):

    search  GET https://images-api.nasa.gov/search?q=WORDS&media_type=video
                &page=N&page_size=25
      { "collection": { "version":"1.0", "href":"..",
          "items":[ { "href":"https://images-assets.nasa.gov/video/ID/collection.json",
                      "data":[ { "nasa_id":"..", "title":"..", "center":"JSC",
                                 "date_created":"1969-07-20T00:00:00Z",
                                 "media_type":"video", "description":"..",
                                 "keywords":[..] } ],
                      "links":[ { "href":"..~thumb.jpg", "rel":"preview",
                                  "render":"image" } ] } ],
          "metadata": { "total_hits": 123 },
          "links":[ { "rel":"next", "prompt":"Next", "href":".." } ] } }
      -> McHit identifier = data[0].nasa_id, title, author = "<center>,
         <year>"; more = a rel:next link or page*25 < total_hits.
         Descriptions / keywords / thumbnails are not read.
    item    GET https://images-api.nasa.gov/asset/<nasa_id>
      { "collection": { "version":"1.0", "href":"..",
          "items":[ { "href":"http://images-assets.nasa.gov/video/ID/ID~orig.mp4" },
                    { "href":"..ID~medium.mp4" }, ~small.mp4, ~mobile.mp4,
                    ~large.mp4, ID.srt, ID~thumb.jpg, metadata.json ... ] } }
      The answer has no title and no sizes: the title is the nasa_id.
      Only .mp4 / .m4v / .mov hrefs on images-assets.nasa.gov (or the test
      host) are kept; .srt .vtt .jpg .json .mp3 ... are ignored. An
      "http://" href on NASA's host is used as "https://" (the proxy path).
      Rendition by name suffix (heights ASSUMED, the moov decides):
        ~mobile 270, ~small 360, ~medium 540, ~large 720, ~orig 1080,
        other .mp4 480, .mov 1080 (after everything else).
    Order (cand): G4/unknown: medium first, then small, mobile, then the
    taller ones smallest first (large, orig, other .mov); G3: the tallest
    that mc_g3_verdict calls "plays" at the CPU MHz, then the rest.
    allow_host: images-api.nasa.gov, images-assets.nasa.gov (+ the test host).
*/
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "mc_provider.h"

const char *mc_nasa_api_base = "https://images-api.nasa.gov";
const char *mc_nasa_test_host = NULL;

#define NASA_PAGE 25
#define NASA_ASSETS "images-assets.nasa.gov"
#define NASA_API    "images-api.nasa.gov"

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

static int EqI(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (Lc((unsigned char)*a) != Lc((unsigned char)*b)) return 0;
        a++;
        b++;
    }
    return *a == 0 && *b == 0;
}

/* does name end with suffix (case-blind)? */
static int EndsI(const char *name, const char *suf)
{
    long n = (long)strlen(name), k = (long)strlen(suf);
    return n >= k && EqI(name + n - k, suf);
}

/* bare lower-case host of "host[:port]" (host chars only), 0 ok */
static int BareHost(const char *s, long n, char *out, long cap)
{
    long i = 0;
    while (i < n && s[i] != ':')
    {
        int c = Lc((unsigned char)s[i]);
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return -1;
        if (i >= cap - 1) return -1;
        out[i] = (char)c;
        i++;
    }
    out[i] = 0;
    if (i == 0) return -1;
    for (i++; i < n; i++)             /* port: digits only */
        if (s[i] < '0' || s[i] > '9') return -1;
    return 0;
}

static int NASA_AllowHost(const char *host)
{
    if (host == NULL) return 0;
    if (EqI(host, NASA_API) || EqI(host, NASA_ASSETS)) return 1;
    if (mc_nasa_test_host != NULL && mc_nasa_test_host[0] && EqI(host, mc_nasa_test_host))
        return 1;
    return 0;
}

/* assets may move between NASA hosts; nothing else */
static int NASA_RedirectOk(const char *from, const char *to, int tls)
{
    if (!NASA_AllowHost(from)) return -1;
    return (NASA_AllowHost(to) && tls) ? 1 : 0;
}

/* a usable nasa_id: printable (bytes >= 0x80 = UTF-8, percent-encoded by
   mc_path_escape; spaces, commas, en-dashes occur in real ids), no / ? # % " \ , no leading dot */
static int GoodId(const char *id)
{
    long n = (long)strlen(id), i;
    if (n < 1 || n >= MC_IDMAX || id[0] == '.') return 0;
    for (i = 0; i < n; i++)
    {
        int c = (unsigned char)id[i];
        if (c < 0x20 || c == 0x7F || c == '/' || c == '?' || c == '#'
            || c == '%' || c == '"' || c == '\\')
            return 0;
    }
    return 1;
}

/* ---------------- search ---------------- */

static long gPage;

static int NASA_SearchReq(const McProvider *p, const char *terms, int scope,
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
    if (page < 1) page = 1;
    if (mc_query_escape(tt, esc, (long)sizeof esc) != 0) return -2;
    if (strlen(mc_nasa_api_base) + strlen(esc) + 80 >= (unsigned long)MC_URLMAX)
        return -2;
    gPage = page;
    sprintf(r->url, "%s/search?q=%s&media_type=video&page=%d&page_size=%d",
            mc_nasa_api_base, esc, page, NASA_PAGE);
    Cpy(r->logq, tt, MCP_LOGQMAX);
    r->canned = NULL;
    r->cannedLen = 0;
    r->headers = NULL;
    return 0;
}

static struct
{
    char id[MC_IDMAX + 8], title[MC_TITLEMAX], center[16], date[16], who[MC_AUTHMAX];
    int  idBad, has, notVideo;
} gH;

static void search_cb(void *user, const McJson *j, int kind, const char *val,
                      long len)
{
    McSearch *s = (McSearch *)user;
    (void)len;
    if (j->kind[0] != 'o' || strcmp(j->key[0], "collection") != 0) return;
    if (j->depth == 3 && j->kind[2] == 'o' && kind == MC_J_NUM
        && strcmp(j->key[1], "metadata") == 0 && strcmp(j->key[2], "total_hits") == 0)
    {
        s->numFound = atol(val);
        return;
    }
    if (j->depth == 4 && j->kind[3] == 'o' && j->kind[2] == 'a'
        && strcmp(j->key[1], "items") == 0)
    {
        if (kind == MC_J_OBJ_BEGIN) { memset(&gH, 0, sizeof gH); return; }
        if (kind == MC_J_OBJ_END)
        {
            long n;
            char yr[8];
            if (gH.id[0] == 0 || gH.idBad || gH.notVideo || !GoodId(gH.id)) return;
            if (s->count >= MC_MAXHITS) return;
            memset(&s->tmp, 0, sizeof s->tmp);
            n = (long)strlen(gH.id);
            memcpy(s->tmp.identifier, gH.id, (size_t)n + 1);
            Cpy(s->tmp.title, gH.title[0] ? gH.title : gH.id, MC_TITLEMAX);
            yr[0] = 0;
            if (strlen(gH.date) >= 4 && gH.date[0] >= '0' && gH.date[0] <= '9'
                && gH.date[1] >= '0' && gH.date[1] <= '9'
                && gH.date[2] >= '0' && gH.date[2] <= '9'
                && gH.date[3] >= '0' && gH.date[3] <= '9')
            {
                memcpy(yr, gH.date, 4);
                yr[4] = 0;
            }
            if (gH.who[0] || gH.center[0])
                sprintf(s->tmp.author, "%.20s%s%.4s", gH.who[0] ? gH.who : gH.center,
                        yr[0] ? ", " : "", yr);
            else Cpy(s->tmp.author, yr, MC_AUTHMAX);
            s->hits[s->count++] = s->tmp;
        }
        return;
    }
    if (j->depth == 6 && j->kind[5] == 'o' && j->kind[4] == 'a' && j->index[4] == 0
        && strcmp(j->key[1], "items") == 0 && strcmp(j->key[3], "data") == 0
        && kind == MC_J_STR)
    {
        if (strcmp(j->key[5], "nasa_id") == 0)
        {
            if (j->truncated) gH.idBad = 1;
            else Cpy(gH.id, j->raw, (long)sizeof gH.id);   /* (F5) unfolded: en-dash kept */
        }
        else if (strcmp(j->key[5], "title") == 0) Cpy(gH.title, val, MC_TITLEMAX);
        else if (strcmp(j->key[5], "center") == 0) Cpy(gH.center, val, (long)sizeof gH.center);
        else if (strcmp(j->key[5], "date_created") == 0) Cpy(gH.date, val, (long)sizeof gH.date);
        else if (strcmp(j->key[5], "secondary_creator") == 0 && !gH.who[0])
            Cpy(gH.who, val, MC_AUTHMAX);
        else if (strcmp(j->key[5], "media_type") == 0)
            gH.notVideo = (strcmp(val, "video") != 0);
    }
}

static void NASA_SearchBegin(McSearch *s)
{
    memset(s, 0, sizeof(*s));
    s->numFound = -1;
    s->more = -1;
    memset(&gH, 0, sizeof gH);
    mc_json_init(&s->j, search_cb, s);
    s->j.wantRaw = 1;                 /* (F5) exact UTF-8 nasa_id bytes */
}

static int NASA_SearchFeed(McSearch *s, const char *buf, long n)
{
    return mc_json_feed(&s->j, buf, n);
}

static int NASA_SearchEnd(McSearch *s)
{
    if (mc_json_finish(&s->j) != 0) return -1;
    if (s->numFound < 0) return -1;            /* not a NASA answer */
    /* (F5) the next page is built by search_req (page=N+1), never from the
       answer's http next link */
    s->more = (gPage * NASA_PAGE < s->numFound) ? 1 : 0;
    return s->count;
}

/* ---------------- item ---------------- */

static char gItemId[MC_IDMAX + 8];

static int NASA_ItemReq(const McProvider *p, const char *id, McReq *r)
{
    char esc[520];
    (void)p;
    if (!GoodId(id)) return -1;
    if (mc_path_escape(id, esc, (long)sizeof esc) != 0) return -1;
    if (strlen(mc_nasa_api_base) + strlen(esc) + 20 >= (unsigned long)MC_URLMAX) return -1;
    Cpy(gItemId, id, (long)sizeof gItemId);
    sprintf(r->url, "%s/asset/%s", mc_nasa_api_base, esc);
    r->logq[0] = 0;
    r->canned = NULL;
    r->cannedLen = 0;
    r->headers = NULL;
    return 0;
}

/* tier of a file name: height (assumed), rank label; 0 = not a video */
static int Tier(const char *name, int *h, const char **label)
{
    int mov = EndsI(name, ".mov");
    if (!(EndsI(name, ".mp4") || EndsI(name, ".m4v") || mov)) return 0;
    *label = "";
    *h = mov ? 1080 : 480;
    if (EndsI(name, "~mobile.mp4")) { *h = 270; *label = "mobile"; }
    else if (EndsI(name, "~small.mp4")) { *h = 360; *label = "small"; }
    else if (EndsI(name, "~medium.mp4")) { *h = 540; *label = "medium"; }
    else if (EndsI(name, "~large.mp4")) { *h = 720; *label = "large"; }
    else if (EndsI(name, "~preview.mp4")) { *h = 180; *label = "preview"; }  /* (F5) last resort */
    else if (EndsI(name, "~orig.mp4")) { *h = 1080; *label = "original"; }
    else if (mov) *label = "QuickTime";
    return 1;
}

static void FileDone(McMeta *m, const char *href)
{
    McFile *f;
    char url[MC_URLMAX > 400 ? 400 : MC_URLMAX], name[MC_NAMEMAX], bare[80];
    const char *rest, *q;
    long i, o = 0, hn;
    int  tls, h, i2;
    const char *label;

    if (strncmp(href, "https://", 8) == 0) { rest = href + 8; tls = 1; }
    else if (strncmp(href, "http://", 7) == 0) { rest = href + 7; tls = 0; }
    else return;
    for (hn = 0; rest[hn] && rest[hn] != '/' && rest[hn] != '?' && rest[hn] != '#'; hn++) {}
    if (BareHost(rest, hn, bare, (long)sizeof bare) != 0) return;
    if (!NASA_AllowHost(bare) || EqI(bare, NASA_API)) return;  /* files: assets host */
    /* the file name = last path component without ?query */
    q = strchr(rest, '?');
    {
        long end = q ? (long)(q - rest) : (long)strlen(rest);
        i = end;
        while (i > 0 && rest[i - 1] != '/') i--;
        end -= i;
        if (end <= 0 || end >= MC_NAMEMAX) return;
        memcpy(name, rest + i, (size_t)end);
        name[end] = 0;
    }
    if (!Tier(name, &h, &label)) return;                    /* srt, jpg, json ... */
    if (m->nfiles >= MC_MAXFILES) { m->droppedFiles++; return; }
    /* the URL: https on NASA's own host; spaces -> %20; no other odd bytes */
    if (EqI(bare, NASA_ASSETS)) tls = 1;
    if (strlen(href) + 12 >= sizeof url) { m->droppedFiles++; return; }
    strcpy(url, tls ? "https://" : "http://");
    o = (long)strlen(url);
    for (i = 0; rest[i]; i++)
    {
        int c = (unsigned char)rest[i];
        if (c == ' ') { url[o++] = '%'; url[o++] = '2'; url[o++] = '0'; }
        else if (c >= 0x80)               /* (F5) UTF-8 in a file path: percent-encode */
        {
            static const char hx[] = "0123456789ABCDEF";
            url[o++] = '%'; url[o++] = hx[c >> 4]; url[o++] = hx[c & 15];
        }
        else if (c < 0x21 || c == 0x7F || c == '"' || c == '\\') { m->droppedFiles++; return; }
        else url[o++] = (char)c;
        if (o >= (long)sizeof url - 4) { m->droppedFiles++; return; }
    }
    url[o] = 0;
    for (i2 = 0; i2 < m->nfiles; i2++)
        if (strcmp(m->files[i2].name, name) == 0) return;   /* duplicate href */
    f = &m->files[m->nfiles];
    memset(f, 0, sizeof *f);
    f->uoff = mcp_pool_add(m, url);
    if (f->uoff == 0) { m->droppedFiles++; return; }
    Cpy(f->name, name, MC_NAMEMAX);
    Cpy(f->format, "h.264", MC_FMTMAX);               /* the moov decides */
    Cpy(f->codec, "avc1", 5);
    Cpy(f->title, label, MC_TITLEMAX);
    f->size = 0;                                      /* not in the answer */
    f->height = h;
    f->width = ((h * 16 + 4) / 9 + 1) & ~1;           /* 16:9 assumed */
    f->hint = mc_format_hint(f->format);
    f->state = MC_STATE_HINT;
    m->nfiles++;
}

static void item_cb(void *user, const McJson *j, int kind, const char *val,
                    long len)
{
    McMeta *m = (McMeta *)user;
    (void)len;
    if (kind == MC_J_STR && j->depth == 4 && j->kind[3] == 'o' && j->kind[2] == 'a'
        && j->kind[0] == 'o' && strcmp(j->key[0], "collection") == 0
        && strcmp(j->key[1], "items") == 0 && strcmp(j->key[3], "href") == 0)
    {
        if (j->truncated) { m->droppedFiles++; return; }
        FileDone(m, val);
    }
}

static void NASA_ItemBegin(McMeta *m)
{
    memset(m, 0, sizeof(*m));
    mc_json_init(&m->j, item_cb, m);
}

static int NASA_ItemFeed(McMeta *m, const char *buf, long n)
{
    return mc_json_feed(&m->j, buf, n);
}

static int Plays(int h, int w, long mhz)
{
    return mc_g3_verdict(mhz, w, h, 0L, MC_PCLASS_MAIN, 0, NULL) == MC_G3_PLAYS;
}

/* (0.8) smooth-first: ~small, ~mobile, ~medium, then the other mp4
   (480 assumed), ~large, ~orig.mp4, the .mov master, ~preview last.
   Never ~orig / ~large before the three light ones. */
static long SmoothRank(const McFile *f)
{
    const char *t = f->title;
    if (strcmp(t, "small") == 0) return 0L;
    if (strcmp(t, "mobile") == 0) return 1L;
    if (strcmp(t, "medium") == 0) return 2L;
    if (strcmp(t, "large") == 0) return 4L;
    if (strcmp(t, "original") == 0) return 5L;
    if (strcmp(t, "QuickTime") == 0) return 6L;
    if (strcmp(t, "preview") == 0) return 7L;
    return 3L;
}

static long RankClassic(const McFile *f, int g3, long mhz)
{
    long h = f->height;
    int  good = g3 ? Plays(f->height, f->width, mhz) : (h <= 540);
    /* .mov (label QuickTime) always after the mp4 of the same side */
    long mov = (strcmp(f->title, "QuickTime") == 0) ? 1L : 0L;
    return (good ? 100000L - h : 100000L + h) + mov;
}

/* (0.8) smooth-first (mc_smooth) = lowest/lightest first; else the 0.7b order */
static long Rank(const McFile *f, int g3, long mhz)
{
    if (mc_smooth()) return SmoothRank(f);
    return RankClassic(f, g3, mhz);
}

static int NASA_ItemEnd(McMeta *m)
{
    int  i, j, g3 = mc_cpu_g3();
    long mhz = mc_cpu_mhz();
    unsigned long key = 5381UL;
    int  order[MC_MAXFILES];
    const char *t;

    if (mc_json_finish(&m->j) != 0) return -1;
    if (m->nfiles == 0) return -2;                      /* no video file */
    {   /* (F5) the ~orig.mov is a huge master: only when no mp4 exists */
        int anyMp4 = 0, w = 0;
        for (i = 0; i < m->nfiles; i++)
            if (strcmp(m->files[i].title, "QuickTime") != 0) anyMp4 = 1;
        if (anyMp4)
        {
            for (i = 0; i < m->nfiles; i++)
                if (strcmp(m->files[i].title, "QuickTime") != 0) m->files[w++] = m->files[i];
            m->nfiles = w;
        }
    }
    Cpy(m->title, gItemId, MC_TITLEMAX);
    for (i = 0; m->title[i]; i++)                    /* (F5) UTF-8 ids: show '?' */
        if ((unsigned char)m->title[i] >= 0x80) m->title[i] = '?';
    for (t = m->title; *t; t++) key = (key * 33UL + (unsigned char)*t) & 0x7FFFFFFFUL;
    for (i = 0; i < m->nfiles; i++)
    {
        McFile *f = &m->files[i];
        f->key = key;                                    /* one film per item */
        f->skey = key ^ (unsigned long)(f->height * 7 + 1);
        order[i] = i;
    }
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

static int NASA_MediaUrls(const McProvider *p, const char *id, const McMeta *m,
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

const McProvider mc_prov_nasa =
{
    MCP_ID_NASA, "nasa", "NASA Image and Video Library",
    MCP_F_HTTPS | MCP_F_VIA_PROXY, 0,
    "The answer was not what NASA usually sends.",
    "NASA sent something that is not a search result.",
    "NASA has no video by that id.",
    NASA_SearchReq, NASA_SearchBegin, NASA_SearchFeed, NASA_SearchEnd,
    NASA_ItemReq, NASA_ItemBegin, NASA_ItemFeed, NASA_ItemEnd,
    NULL, NULL, NULL,
    NASA_MediaUrls, mc_g3_lighter, NASA_AllowHost, NULL, NASA_RedirectOk, NULL, NULL
};
