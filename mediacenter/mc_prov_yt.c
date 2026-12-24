/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_prov_yt.c -- (0.7c) provider "youtube": YouTube's own innertube API.

    Strict C89, portable, no malloc. No JavaScript, no cookies, no PO
    token: what the OS 9 VM proved on 2026-11-27 (ID1/ID1B reports):
      SEARCH  POST https://www.youtube.com/youtubei/v1/search?prettyPrint=false
              WEB client (answer ~340 KB; the ANDROID one is ~3.3 MB).
              {"context":{"client":{WEB..}},"query":"WORDS"[,"params":P]}
              next page: {"context":..,"continuation":TOKEN}
              hits: ..itemSectionRenderer.contents[].videoRenderer
                    {videoId, title.runs[0].text, ownerText.runs[0].text,
                     lengthText.simpleText (none = live: skipped),
                     publishedTimeText, viewCountText}
              token: ..continuationItemRenderer.continuationEndpoint
                     .continuationCommand.token (~850 chars)
              The ANDROID shapes (compactVideoRenderer; longBylineText;
              runs[0].text everywhere; continuations[0]
              .nextContinuationData.continuation) are read by the SAME
              matcher (fallback; nothing selects that client today).
      ITEM    POST https://www.youtube.com/youtubei/v1/player?prettyPrint=false
              ANDROID client (21.26.364, sdk 30, Android 11) with headers
              Content-Type, User-Agent, X-YouTube-Client-Name/-Version.
              playabilityStatus.status OK -> streamingData.formats[] =
              [itag 18] with a direct signed "url" (~1130 chars, bound to
              the Mac's IP, expires in ~6 h). adaptiveFormats carry no url
              for this client. LOGIN_REQUIRED / UNPLAYABLE / no
              url -> MCP_ITEM_REFUSED + one short LCD sentence.
    Every answer is scanned as it arrives (McJson push scanner with
    deepSkip: YouTube nests 39 deep; lsink: the long URL / token).

    itag 18 = MP4 480x360 (or 640x360) H.264 + AAC, moov at the front;
    its avcC says Main (0x4D) whatever mimeType claims: the moov verdict
    decides as for every provider (decoder 17d plays it; on a G3 the
    0.6.1 budget gives "may stutter").

    (0.9.1) SECOND CLIENT. In December 2026 ANDROID often gets no itag 18
    at all. Then the same video is asked for at once as IOS_PRODUCER
    (fallback_* below), whose adaptiveFormats do carry direct links: the
    picture (H.264: 134 = 360p, 133 = 240p, 160 = 144p) and the sound
    (140 = AAC-LC) as two fragmented MP4 files. YT_Split hands both to
    mc_fetch.c, which downloads and joins them (mc_frag.c). An answer that
    has itag 18 is used exactly as before.

    The signed URL expires (MCP_F_EXPIRING): resolve_req asks /player
    again when the URL is older than url_max_age (5 h; less if YouTube
    says it expires sooner) or when mc_fetch.c saw a 403 (mcp_mark_stale).

    Client strings: ONE table (gCfg), overridable without a rebuild by
    the text file "Media Center YouTube" beside the app: key=value lines
    (BUILD_NOTES_07C.md lists the keys).
*/
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "mc_provider.h"

unsigned long (*mc_yt_clock)(void) = NULL;

#define MCYT_HOSTS   8
#define MCYT_HOSTMAX 100
#define MCYT_TOKS    6           /* continuation tokens kept (pages 2..7) */
#define MCYT_TOKMAX  1024
#define MCYT_FMTS    8           /* formats[] entries kept per answer    */
#define MCYT_ADAPT   3           /* (0.9.1) itags 134, 133, 160           */
#define MCYT_BODYMAX 2048

/* ================================================================
   client strings (one place; "Media Center YouTube" overrides)
   ================================================================ */

#define MCYT_VALMAX 200
typedef struct { const char *key; const char *def; char val[MCYT_VALMAX]; } YtCfg;

static YtCfg gCfg[] =
{
    { "api_base", "https://www.youtube.com", "" },
    { "media_host_suffix", ".googlevideo.com", "" },
    { "retry_secs", "15", "" },            /* (M70-F4) 0 = never retry a refusal */   /* (M70-F3) tests: "localhost" */
    { "player_client_name", "ANDROID", "" },
    { "player_client_version", "21.26.364", "" },
    { "player_client_number", "3", "" },
    { "player_user_agent",
      "com.google.android.youtube/21.26.364 (Linux; U; Android 11) gzip", "" },
    { "player_sdk", "30", "" },
    { "player_os_name", "Android", "" },
    { "player_os_version", "11", "" },
    { "player_device_make", "", "" },      /* (0.9.1) sent only when not empty */
    { "player_device_model", "", "" },
    /* (0.9.1) asked when the client above gives no usable file.
       fallback_client_name empty = never */
    { "fallback_client_name", "IOS_PRODUCER", "" },
    { "fallback_client_version", "0.147.945", "" },
    { "fallback_client_number", "92", "" },
    { "fallback_user_agent",
      "com.google.ios.youtubeproducer/0.147.945 "
      "(iPhone16,2; U; CPU iOS 18_3_2 like Mac OS X;)", "" },
    { "fallback_sdk", "", "" },
    { "fallback_os_name", "iPhone", "" },
    { "fallback_os_version", "18.3.2.22D82", "" },
    { "fallback_device_make", "Apple", "" },
    { "fallback_device_model", "iPhone16,2", "" },
    { "search_client_name", "WEB", "" },
    { "search_client_version", "2.20260708.00.00", "" },
    { "search_client_number", "1", "" },
    { "search_user_agent",
      "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/138.0.0.0 Safari/537.36", "" },
    { "search_params", "", "" },
    { "hl", "en", "" },
    { "gl", "US", "" },
    { "url_max_age", "18000", "" }
};
#define NCFG ((int)(sizeof gCfg / sizeof gCfg[0]))
static int gCfgInit;
static int gAskFallback;         /* (0.9.1) the next request for gReqId
                                    goes out as the fallback client */

void mc_yt_cfg_reset(void)
{
    int i;
    for (i = 0; i < NCFG; i++)
    {
        strncpy(gCfg[i].val, gCfg[i].def, MCYT_VALMAX - 1);
        gCfg[i].val[MCYT_VALMAX - 1] = 0;
    }
    gCfgInit = 1;
}

static const char *Cfg(const char *key)
{
    int i;
    if (!gCfgInit) mc_yt_cfg_reset();
    for (i = 0; i < NCFG; i++)
        if (strcmp(gCfg[i].key, key) == 0) return gCfg[i].val;
    return "";
}

const char *mc_yt_cfg_get(const char *key)
{
    int i;
    if (!gCfgInit) mc_yt_cfg_reset();
    for (i = 0; i < NCFG; i++)
        if (strcmp(gCfg[i].key, key) == 0) return gCfg[i].val;
    return NULL;
}

/* a value goes into JSON bodies and header lines: refuse quotes,
   backslashes and control characters */
static int ValOk(const char *v, long n)
{
    long i;
    for (i = 0; i < n; i++)
    {
        unsigned char c = (unsigned char)v[i];
        if (c < 0x20 || c == '"' || c == '\\' || c >= 0x7F) return 0;
    }
    return 1;
}

int mc_yt_cfg_line(const char *line)
{
    const char *k, *ke, *v, *ve;
    int  i;
    if (!gCfgInit) mc_yt_cfg_reset();
    for (k = line; *k == ' ' || *k == '\t'; k++) {}
    if (*k == 0 || *k == '#' || *k == '\015' || *k == '\012') return 0;
    for (ke = k; *ke && *ke != '=' && *ke != '\015' && *ke != '\012'; ke++) {}
    if (*ke != '=') return -1;
    v = ke + 1;
    while (ke > k && (ke[-1] == ' ' || ke[-1] == '\t')) ke--;
    while (*v == ' ' || *v == '\t') v++;
    for (ve = v; *ve && *ve != '\015' && *ve != '\012'; ve++) {}
    while (ve > v && (ve[-1] == ' ' || ve[-1] == '\t')) ve--;
    for (i = 0; i < NCFG; i++)
    {
        if ((long)strlen(gCfg[i].key) == (long)(ke - k)
            && strncmp(gCfg[i].key, k, (size_t)(ke - k)) == 0)
        {
            if (ve - v >= MCYT_VALMAX || !ValOk(v, (long)(ve - v))) return -1;
            memcpy(gCfg[i].val, v, (size_t)(ve - v));
            gCfg[i].val[ve - v] = 0;
            gAskFallback = 0;
            return 1;
        }
    }
    return -1;
}

int mc_yt_cfg_text(const char *text, long n)
{
    char line[400];
    long i = 0, L;
    int  used = 0;
    while (i < n)
    {
        L = 0;
        while (i < n && text[i] != '\015' && text[i] != '\012')
        {
            if (L < (long)sizeof line - 1) line[L++] = text[i];
            i++;
        }
        while (i < n && (text[i] == '\015' || text[i] == '\012')) i++;
        line[L] = 0;
        if (mc_yt_cfg_line(line) == 1) used++;
    }
    return used;
}

/* ================================================================
   small helpers
   ================================================================ */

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

/* host (no port) of an http(s) URL, lower-case; 0 ok */
static int UrlHost(const char *u, char *out, long cap)
{
    long n = 0;
    if (strncmp(u, "https://", 8) == 0) u += 8;
    else if (strncmp(u, "http://", 7) == 0) u += 7;
    else return -1;
    while (*u && *u != '/' && *u != '?' && *u != '#' && *u != ':')
    {
        int c = (unsigned char)*u++;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
              || (c >= '0' && c <= '9') || c == '.' || c == '-')) return -1;
        if (n >= cap - 1) return -1;
        out[n++] = (char)Lc(c);
    }
    out[n] = 0;
    return n > 0 ? 0 : -1;
}

/* (0.9.1) which client the open item was asked as: 0 = player_*, 1 =
   fallback_* */
static int gClient;

static const char *PCfg(const char *what)
{
    char k[40];
    strcpy(k, gClient ? "fallback_" : "player_");
    strcat(k, what);
    return Cfg(k);
}

/* (M70-F3) the player UA (0.9.1: of the client that answered), for the
   moov/media GETs to googlevideo */
static const char *YT_MediaUa(void)
{
    const char *u = PCfg("user_agent");
    return u[0] != 0 ? u : NULL;
}

/* (M70-F3) media URLs only on https://HOST.googlevideo.com (exact suffix of
   the host part, case-insensitive; "evilgooglevideo.com" fails) */
static int GvUrlOk(const char *u)
{
    char host[MCYT_HOSTMAX];
    long n;
    const char *suf = Cfg("media_host_suffix");
    long ls = (long)strlen(suf);
    if (ls == 0) return 0;
    if (strncmp(u, "https://", 8) != 0) return 0;
    if (UrlHost(u, host, (long)sizeof host) != 0) return 0;
    n = (long)strlen(host);
    return (suf[0] == '.' ? n > ls : n >= ls) && strcmp(host + n - ls, suf) == 0;
}

/* allow_host ring: the API host and the googlevideo hosts of URLs we
   issued (never a fixed list of *.googlevideo.com) */
static char gHosts[MCYT_HOSTS][MCYT_HOSTMAX];
static int  gHostNext;

static void AllowAdd(const char *host)
{
    int i;
    for (i = 0; i < MCYT_HOSTS; i++)
        if (strcmp(gHosts[i], host) == 0) return;
    Cpy(gHosts[gHostNext], host, MCYT_HOSTMAX);
    gHostNext = (gHostNext + 1) % MCYT_HOSTS;
}

static int YT_AllowHost(const char *host)
{
    int i;
    char h[MCYT_HOSTMAX];
    long n = 0;
    while (host[n] && n < MCYT_HOSTMAX - 1) { h[n] = (char)Lc((unsigned char)host[n]); n++; }
    h[n] = 0;
    if (n == 0) return 0;
    for (i = 0; i < MCYT_HOSTS; i++)
        if (gHosts[i][0] && strcmp(gHosts[i], h) == 0) return 1;
    return 0;
}

/* (M70-F4) googlevideo answers 302 from one node (rr2---sn-x) to another
   (rr5---sn-y): a redirect from a media host (or one we issued a URL for)
   may go to any host that passes the media suffix, over https only */
static int YT_RedirectOk(const char *from, const char *to, int tls)
{
    char u[MCYT_HOSTMAX + 16];
    strcpy(u, "https://");
    if (strlen(from) >= MCYT_HOSTMAX) return -1;
    strcat(u, from);
    strcat(u, "/");
    if (!GvUrlOk(u)) return -1;              /* not a media host: no opinion */
    if (!tls || strlen(to) >= MCYT_HOSTMAX) return 0;
    strcpy(u, "https://");
    strcat(u, to);
    strcat(u, "/");
    return GvUrlOk(u) ? 1 : 0;
}

/* append s to the body; JSON-escaped when esc. 0 ok, -1 full */
static int Put(char *b, long *n, long cap, const char *s, int esc)
{
    for (; *s; s++)
    {
        unsigned char c = (unsigned char)*s;
        char tmp[8];
        const char *t = tmp;
        if (!esc) { tmp[0] = (char)c; tmp[1] = 0; }
        else if (c == '"' || c == '\\') { tmp[0] = '\\'; tmp[1] = (char)c; tmp[2] = 0; }
        else if (c < 0x20) t = " ";
        else if (c >= 0x80) t = "?";     /* MacRoman: not mapped yet */
        else { tmp[0] = (char)c; tmp[1] = 0; }
        if (*n + (long)strlen(t) >= cap) return -1;
        strcpy(b + *n, t);
        *n += (long)strlen(t);
    }
    return 0;
}

static char gBody[MCYT_BODYMAX];
static char gHdr[400];

/* the "context":{"client":{..}} of the player (gClient) or search (WEB) */
static int Context(char *b, long *n, int player)
{
    int bad = 0;
    bad |= Put(b, n, MCYT_BODYMAX, "{\"context\":{\"client\":{\"clientName\":\"", 0);
    bad |= Put(b, n, MCYT_BODYMAX, player ? PCfg("client_name") : Cfg("search_client_name"), 0);
    bad |= Put(b, n, MCYT_BODYMAX, "\",\"clientVersion\":\"", 0);
    bad |= Put(b, n, MCYT_BODYMAX, player ? PCfg("client_version") : Cfg("search_client_version"), 0);
    if (player)
    {
        if (PCfg("device_make")[0])                              /* (0.9.1) */
        {
            bad |= Put(b, n, MCYT_BODYMAX, "\",\"deviceMake\":\"", 0);
            bad |= Put(b, n, MCYT_BODYMAX, PCfg("device_make"), 0);
        }
        if (PCfg("device_model")[0])
        {
            bad |= Put(b, n, MCYT_BODYMAX, "\",\"deviceModel\":\"", 0);
            bad |= Put(b, n, MCYT_BODYMAX, PCfg("device_model"), 0);
        }
        if (PCfg("sdk")[0])
        {
            bad |= Put(b, n, MCYT_BODYMAX, "\",\"androidSdkVersion\":", 0);
            bad |= Put(b, n, MCYT_BODYMAX, PCfg("sdk"), 0);
            bad |= Put(b, n, MCYT_BODYMAX, ",\"osName\":\"", 0);
        }
        else bad |= Put(b, n, MCYT_BODYMAX, "\",\"osName\":\"", 0);
        bad |= Put(b, n, MCYT_BODYMAX, PCfg("os_name"), 0);
        bad |= Put(b, n, MCYT_BODYMAX, "\",\"osVersion\":\"", 0);
        bad |= Put(b, n, MCYT_BODYMAX, PCfg("os_version"), 0);
        bad |= Put(b, n, MCYT_BODYMAX, "\",\"userAgent\":\"", 0);
        bad |= Put(b, n, MCYT_BODYMAX, PCfg("user_agent"), 0);
        bad |= Put(b, n, MCYT_BODYMAX, "\",\"hl\":\"", 0);
        bad |= Put(b, n, MCYT_BODYMAX, Cfg("hl"), 0);
    }
    else
    {
        bad |= Put(b, n, MCYT_BODYMAX, "\",\"hl\":\"", 0);
        bad |= Put(b, n, MCYT_BODYMAX, Cfg("hl"), 0);
        bad |= Put(b, n, MCYT_BODYMAX, "\",\"gl\":\"", 0);
        bad |= Put(b, n, MCYT_BODYMAX, Cfg("gl"), 0);
    }
    bad |= Put(b, n, MCYT_BODYMAX, "\",\"timeZone\":\"UTC\",\"utcOffsetMinutes\":0}}", 0);
    return bad;
}

static int Headers(int player)
{
    long n = 0;
    int  bad = 0;
    gHdr[0] = 0;
    bad |= Put(gHdr, &n, (long)sizeof gHdr, "Content-Type: application/json\015\012"
               "X-YouTube-Client-Name: ", 0);
    bad |= Put(gHdr, &n, (long)sizeof gHdr, player ? PCfg("client_number") : Cfg("search_client_number"), 0);
    bad |= Put(gHdr, &n, (long)sizeof gHdr, "\015\012X-YouTube-Client-Version: ", 0);
    bad |= Put(gHdr, &n, (long)sizeof gHdr, player ? PCfg("client_version") : Cfg("search_client_version"), 0);
    bad |= Put(gHdr, &n, (long)sizeof gHdr, "\015\012", 0);
    return bad;
}

static int ApiUrl(McReq *r, const char *ep)
{
    const char *b = Cfg("api_base");
    char host[MCYT_HOSTMAX];
    if (strlen(b) + strlen(ep) + 40 >= (unsigned long)MC_URLMAX) return -1;
    sprintf(r->url, "%s/youtubei/v1/%s?prettyPrint=false", b, ep);
    if (UrlHost(b, host, (long)sizeof host) == 0) AllowAdd(host);
    return 0;
}

static int IdOk(const char *id)
{
    long n = 0;
    for (; id[n]; n++)
    {
        int c = (unsigned char)id[n];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
              || (c >= '0' && c <= '9') || c == '-' || c == '_')) return 0;
    }
    return n >= 6 && n <= 20;
}

/* ================================================================
   search
   ================================================================ */

static struct { int page; char terms[200]; char tok[MCYT_TOKMAX]; } gTok[MCYT_TOKS];
static int  gTokNext;
static char gSearchTerms[200];
static int  gSearchPage;

static const char *FindTok(const char *terms, int page)
{
    int i;
    for (i = 0; i < MCYT_TOKS; i++)
        if (gTok[i].page == page && gTok[i].tok[0] && strcmp(gTok[i].terms, terms) == 0)
            return gTok[i].tok;
    return NULL;
}

static void KeepTok(const char *terms, int page, const char *tok)
{
    int i;
    for (i = 0; i < MCYT_TOKS; i++)
        if (gTok[i].page == page && strcmp(gTok[i].terms, terms) == 0) break;
    if (i == MCYT_TOKS) { i = gTokNext; gTokNext = (gTokNext + 1) % MCYT_TOKS; }
    gTok[i].page = page;
    Cpy(gTok[i].terms, terms, (long)sizeof gTok[i].terms);
    Cpy(gTok[i].tok, tok, MCYT_TOKMAX);
}

static int YT_SearchReq(const McProvider *p, const char *terms, int scope,
                        int page, McReq *r)
{
    char tt[200];
    const char *t, *tok = NULL;
    long tn, n = 0;
    int  bad;
    (void)p;
    (void)scope;
    for (t = terms; *t == ' '; t++) {}
    if (*t == 0) return -1;
    if (strlen(t) >= 190) return -2;
    Cpy(tt, t, (long)sizeof tt);
    for (tn = (long)strlen(tt); tn > 0 && tt[tn - 1] == ' '; tn--) tt[tn - 1] = 0;
    if (page < 1) page = 1;
    if (page > 1) tok = FindTok(tt, page);
    if (page > 1 && tok == NULL) page = 1;    /* no token: start again */
    if (ApiUrl(r, "search") != 0) return -2;
    bad = Context(gBody, &n, 0);
    if (tok != NULL)
    {
        bad |= Put(gBody, &n, MCYT_BODYMAX, ",\"continuation\":\"", 0);
        bad |= Put(gBody, &n, MCYT_BODYMAX, tok, 1);
    }
    else
    {
        bad |= Put(gBody, &n, MCYT_BODYMAX, ",\"query\":\"", 0);
        bad |= Put(gBody, &n, MCYT_BODYMAX, tt, 1);
        if (Cfg("search_params")[0])
        {
            bad |= Put(gBody, &n, MCYT_BODYMAX, "\",\"params\":\"", 0);
            bad |= Put(gBody, &n, MCYT_BODYMAX, Cfg("search_params"), 1);
        }
    }
    bad |= Put(gBody, &n, MCYT_BODYMAX, "\"}", 0);
    bad |= Headers(0);
    if (bad) return -2;
    Cpy(gSearchTerms, tt, (long)sizeof gSearchTerms);
    gSearchPage = page;
    Cpy(r->logq, tt, MCP_LOGQMAX);
    r->body = gBody;
    r->bodyLen = n;
    r->headers = gHdr;
    r->ua = Cfg("search_user_agent");
    return 0;
}

/* one hit being read */
#define MCYT_TXT 64
static struct
{
    int  R;                          /* level of the renderer object, 0 = none */
    char id[MC_IDMAX], title[MC_TITLEMAX], owner[MC_AUTHMAX], lbyline[MC_AUTHMAX],
         sbyline[MC_AUTHMAX], len[16], pub[MCYT_TXT], views[MCYT_TXT];
} gH;
static char gPub[MC_MAXHITS][MCYT_TXT], gViews[MC_MAXHITS][MCYT_TXT];
static char gTokSink[MCYT_TOKMAX], gNextTok[MCYT_TOKMAX];
static int  gSawList;

const char *mc_yt_hit_published(int i)
{
    return (i >= 0 && i < MC_MAXHITS) ? gPub[i] : "";
}

const char *mc_yt_hit_views(int i)
{
    return (i >= 0 && i < MC_MAXHITS) ? gViews[i] : "";
}

static int K(const McJson *j, int lv, const char *k)
{
    return lv >= 0 && lv < j->depth && j->kind[lv] == 'o' && strcmp(j->key[lv], k) == 0;
}

static int IsRenderer(const char *k)
{
    return strcmp(k, "videoRenderer") == 0 || strcmp(k, "compactVideoRenderer") == 0;
}

/* "6:16", "1:02:03" -> seconds, -1 bad */
static long Dur(const char *s)
{
    long v = 0, part = 0;
    int  digits = 0;
    for (; *s; s++)
    {
        if (*s >= '0' && *s <= '9') { part = part * 10 + (*s - '0'); digits++; if (part > 100000L) return -1; }
        else if (*s == ':' && digits) { v = v * 60 + part; part = 0; digits = 0; }
        else return -1;
    }
    if (!digits) return -1;
    return v * 60 + part;
}

static void HitDone(McSearch *s)
{
    McHit *h;
    long d = Dur(gH.len);
    if (gH.id[0] == 0 || d < 0 || s->count >= MC_MAXHITS) return;   /* live: no length */
    h = &s->hits[s->count];
    memset(h, 0, sizeof *h);
    Cpy(h->identifier, gH.id, MC_IDMAX);
    Cpy(h->title, gH.title[0] ? gH.title : gH.id, MC_TITLEMAX);
    Cpy(h->author, gH.owner[0] ? gH.owner : gH.lbyline[0] ? gH.lbyline : gH.sbyline, MC_AUTHMAX);
    h->dur_s = d;
    Cpy(gPub[s->count], gH.pub, MCYT_TXT);
    Cpy(gViews[s->count], gH.views, MCYT_TXT);
    s->count++;
}

/* a text field F inside the renderer at level R: F.simpleText or
   F.runs[0].text; returns the field name or NULL */
static const char *TextField(const McJson *j, int R)
{
    int d = j->depth;
    if (d == R + 2 && K(j, R + 1, "simpleText") && j->kind[R] == 'o') return j->key[R];
    if (d == R + 4 && K(j, R + 1, "runs") && j->kind[R + 2] == 'a'
        && j->index[R + 2] == 0 && K(j, R + 3, "text") && j->kind[R] == 'o')
        return j->key[R];
    return NULL;
}

static void search_cb(void *user, const McJson *j, int kind, const char *val,
                      long len)
{
    McSearch *s = (McSearch *)user;
    int d = j->depth;
    (void)len;
    if (kind == MC_J_OBJ_BEGIN || kind == MC_J_ARR_BEGIN)
    {
        if (d == 2 && (K(j, 0, "contents") || K(j, 0, "onResponseReceivedCommands")
                       || K(j, 0, "continuationContents")))
            gSawList = 1;
        /* the renderer object: d-1 = its level; key[d-2] its name; the
           array of itemSectionRenderer.contents[] just above */
        if (kind == MC_J_OBJ_BEGIN && gH.R == 0 && d >= 5 && j->kind[d - 2] == 'o'
            && IsRenderer(j->key[d - 2]) && j->kind[d - 3] == 'a'
            && K(j, d - 4, "contents") && K(j, d - 5, "itemSectionRenderer"))
        {
            memset(&gH, 0, sizeof gH);
            gH.R = d - 1;
        }
        return;
    }
    if (kind == MC_J_OBJ_END)
    {
        if (gH.R != 0 && d == gH.R + 1) { HitDone(s); gH.R = 0; }
        return;
    }
    if (d == 1 && kind == MC_J_STR && K(j, 0, "estimatedResults"))
    {
        s->numFound = atol(val);
        return;
    }
    if (kind != MC_J_STR) return;
    if (gH.R != 0 && d > gH.R)
    {
        const char *f;
        int R = gH.R;
        if (d == R + 1 && K(j, R, "videoId"))
        {
            if (!j->truncated) Cpy(gH.id, val, MC_IDMAX);
            return;
        }
        f = TextField(j, R);
        if (f == NULL) return;
        if (strcmp(f, "title") == 0) Cpy(gH.title, val, MC_TITLEMAX);
        else if (strcmp(f, "ownerText") == 0) Cpy(gH.owner, val, MC_AUTHMAX);
        else if (strcmp(f, "longBylineText") == 0) Cpy(gH.lbyline, val, MC_AUTHMAX);
        else if (strcmp(f, "shortBylineText") == 0) Cpy(gH.sbyline, val, MC_AUTHMAX);
        else if (strcmp(f, "lengthText") == 0) Cpy(gH.len, val, (long)sizeof gH.len);
        else if (strcmp(f, "publishedTimeText") == 0) Cpy(gH.pub, val, MCYT_TXT);
        else if (strcmp(f, "viewCountText") == 0) Cpy(gH.views, val, MCYT_TXT);
        return;
    }
    if (gNextTok[0] == 0 && j->lsinkLen < j->lsinkMax && d >= 5
        && (K(j, 0, "contents") || K(j, 0, "onResponseReceivedCommands")
            || K(j, 0, "continuationContents")))
    {
        if ((K(j, d - 1, "token") && K(j, d - 2, "continuationCommand")
             && K(j, d - 3, "continuationEndpoint") && K(j, d - 4, "continuationItemRenderer"))
            || (K(j, d - 1, "continuation") && K(j, d - 2, "nextContinuationData")
                && j->kind[d - 3] == 'a' && K(j, d - 4, "continuations")))
            Cpy(gNextTok, j->lsink, MCYT_TOKMAX);
    }
}

static void YT_SearchBegin(McSearch *s)
{
    memset(s, 0, sizeof(*s));
    memset(&gH, 0, sizeof gH);
    memset(gPub, 0, sizeof gPub);
    memset(gViews, 0, sizeof gViews);
    gNextTok[0] = 0;
    gSawList = 0;
    s->numFound = -1;
    s->more = -1;
    mc_json_init(&s->j, search_cb, s);
    s->j.deepSkip = 1;
    s->j.deepMax = MC_JSON_DEPTH;
    s->j.lsink = gTokSink;
    s->j.lsinkMax = MCYT_TOKMAX;
}

static int YT_SearchFeed(McSearch *s, const char *buf, long n)
{
    return mc_json_feed(&s->j, buf, n);
}

static int YT_SearchEnd(McSearch *s)
{
    if (mc_json_finish(&s->j) != 0 || !gSawList) return -1;
    s->more = gNextTok[0] ? 1 : 0;
    if (gNextTok[0]) KeepTok(gSearchTerms, gSearchPage + 1, gNextTok);
    return s->count;
}

/* ================================================================
   item = /player
   ================================================================ */

typedef struct
{
    int  itag, width, height, fps, cipher, mp4, avc;
    int  aac, adef;              /* (0.9.1) audio/mp4 AAC-LC; default track */
    int  snd;                    /* any audio/... type */
    long bitrate;
    unsigned long clen;
    long durMs;
    long uoff;                   /* in m->upool, 0 = no url            */
    char label[16];
} YtFmt;

static struct
{
    char status[32], reason[120], vid[MC_IDMAX];
    long lenS, expires;
    int  live, sabr, nadapt, sawStatus;
    int  nf;
    YtFmt f[MCYT_FMTS];
    YtFmt cur;
    int  inFmt, poolFull;
    /* (0.9.1) the separate halves: H.264 360p/240p/144p and AAC-LC */
    YtFmt ad[MCYT_ADAPT];
    int  nad, naudio, split;    /* split: f[] = ad[] (PlayerVerdict) */
    YtFmt aud;
} gP;
static char gUrlSink[MC_URLMAX];
static McJson gRJ;               /* the re-request's scanner (resolve) */
static unsigned long gUrlTime;   /* mc_yt_clock() when the URLs came  */
static long gUrlMaxAge;

void mc_yt_forget(void)
{
    memset(gTok, 0, sizeof gTok);
    gTokNext = 0;
    memset(gHosts, 0, sizeof gHosts);
    gHostNext = 0;
    gUrlTime = 0;
    gUrlMaxAge = 0;
    gClient = 0;
    gAskFallback = 0;
    memset(&gP, 0, sizeof gP);
    mcp_set_refusal("");
    (void)mcp_take_stale();
}

static unsigned long ULong(const char *v)
{
    unsigned long x = 0;
    for (; *v >= '0' && *v <= '9'; v++)
    {
        if (x > 429496729UL) return 0xFFFFFFFFUL;
        x = x * 10UL + (unsigned long)(*v - '0');
    }
    return x;
}

static int Has(const char *s, const char *w)
{
    return strstr(s, w) != NULL;
}

/* (0.9.1) the picture-only itags we use: H.264 at 360p, 240p, 144p, with a
   30 fps ceiling (298/299 and up are 60 fps or HD: out of reach here) */
static int WantVideo(int itag)
{
    return itag == 134 || itag == 133 || itag == 160;
}

static int HaveAdapt(int itag)
{
    int i;
    for (i = 0; i < gP.nad; i++) if (gP.ad[i].itag == itag) return 1;
    return 0;
}

/* one adaptiveFormats entry is complete: keep it if it is one of ours.
   Only then does its link go into the pool (dubbed films list dozens) */
static char gAdUrl[MC_URLMAX];

static void AdaptEnd(McMeta *m)
{
    YtFmt *x = &gP.cur;
    if (x->snd) gP.naudio++;
    if (gAdUrl[0] == 0 || x->clen == 0 || x->clen == 0xFFFFFFFFUL) return;
    if (WantVideo(x->itag) && x->mp4 && x->avc && !HaveAdapt(x->itag)
        && gP.nad < MCYT_ADAPT)
    {
        x->uoff = mcp_pool_add(m, gAdUrl);
        if (x->uoff != 0) gP.ad[gP.nad++] = *x;
    }
    else if (x->itag == 140 && x->aac
             && (gP.aud.uoff == 0 || (x->adef && !gP.aud.adef)))
    {                             /* dubbed films: the default sound track */
        x->uoff = mcp_pool_add(m, gAdUrl);
        if (x->uoff != 0) gP.aud = *x;
    }
}

static void player_cb(void *user, const McJson *j, int kind, const char *val,
                      long len)
{
    McMeta *m = (McMeta *)user;
    int d = j->depth;
    (void)len;
    if (d == 5 && gP.inFmt == 2 && kind == MC_J_LIT && K(j, 3, "audioTrack")
        && K(j, 4, "audioIsDefault"))
    {
        gP.cur.adef = strcmp(val, "true") == 0;
        return;
    }
    if (d == 4 && j->kind[3] == 'o' && j->kind[2] == 'a' && K(j, 0, "streamingData")
        && (K(j, 1, "formats") || K(j, 1, "adaptiveFormats")))
    {
        int prog = K(j, 1, "formats");
        if (kind == MC_J_OBJ_BEGIN)
        {
            memset(&gP.cur, 0, sizeof gP.cur);
            gAdUrl[0] = 0;
            gP.inFmt = prog ? 1 : 2;
            if (!prog) gP.nadapt++;
            return;
        }
        if (!gP.inFmt) return;
        if (kind == MC_J_OBJ_END && !prog) { AdaptEnd(m); gP.inFmt = 0; return; }
        if (kind == MC_J_OBJ_END)
        {
            if (gP.nf < MCYT_FMTS) gP.f[gP.nf++] = gP.cur;
            gP.inFmt = 0;
            return;
        }
        if (kind == MC_J_NUM)
        {
            if (K(j, 3, "itag")) gP.cur.itag = (int)atol(val);
            else if (K(j, 3, "width")) gP.cur.width = (int)atol(val);
            else if (K(j, 3, "height")) gP.cur.height = (int)atol(val);
            else if (K(j, 3, "fps")) gP.cur.fps = (int)atol(val);
            else if (K(j, 3, "bitrate")) gP.cur.bitrate = atol(val);
            return;
        }
        if (kind != MC_J_STR) return;
        if (K(j, 3, "url"))
        {
            char host[MCYT_HOSTMAX];
            if (j->lsinkLen >= j->lsinkMax || j->lsinkLen >= MC_URLMAX
                || UrlHost(j->lsink, host, (long)sizeof host) != 0
                || !GvUrlOk(j->lsink))
                return;                                   /* unusable */
            if (!prog)
            {   /* (0.9.1) AdaptEnd decides whether it goes into the pool */
                strcpy(gAdUrl, j->lsink);
                return;
            }
            gP.cur.uoff = mcp_pool_add(m, j->lsink);
            if (gP.cur.uoff == 0) gP.poolFull = 1;
        }
        else if (K(j, 3, "signatureCipher") || K(j, 3, "cipher")) gP.cur.cipher = 1;
        else if (K(j, 3, "mimeType"))
        {
            gP.cur.mp4 = strncmp(val, "video/mp4", 9) == 0;
            gP.cur.avc = Has(val, "avc1");
            gP.cur.snd = strncmp(val, "audio/", 6) == 0;
            gP.cur.aac = strncmp(val, "audio/mp4", 9) == 0 && Has(val, "mp4a.40.2");
        }
        else if (K(j, 3, "contentLength")) gP.cur.clen = ULong(val);
        else if (K(j, 3, "approxDurationMs")) gP.cur.durMs = (long)(ULong(val) / 1000UL);
        else if (K(j, 3, "qualityLabel")) Cpy(gP.cur.label, val, (long)sizeof gP.cur.label);
        return;
    }
    if (d == 2 && K(j, 0, "playabilityStatus"))
    {
        if (kind == MC_J_STR && K(j, 1, "status")) { Cpy(gP.status, val, (long)sizeof gP.status); gP.sawStatus = 1; }
        else if (kind == MC_J_STR && K(j, 1, "reason")) Cpy(gP.reason, val, (long)sizeof gP.reason);
        return;
    }
    if (d == 2 && K(j, 0, "videoDetails"))
    {
        if (kind == MC_J_STR && K(j, 1, "videoId")) Cpy(gP.vid, val, MC_IDMAX);
        else if (kind == MC_J_STR && K(j, 1, "title") && m != NULL) Cpy(m->title, val, MC_TITLEMAX);
        else if (kind == MC_J_STR && K(j, 1, "author") && m != NULL) Cpy(m->author, val, MC_AUTHMAX);
        else if (kind == MC_J_STR && K(j, 1, "lengthSeconds")) gP.lenS = (long)ULong(val);
        else if (kind == MC_J_LIT && K(j, 1, "isLive")) gP.live = strcmp(val, "true") == 0;
        return;
    }
    if (d == 2 && K(j, 0, "streamingData") && kind == MC_J_STR)
    {
        if (K(j, 1, "expiresInSeconds")) gP.expires = (long)ULong(val);
        else if (K(j, 1, "serverAbrStreamingUrl")) gP.sabr = 1;
    }
}

static void PlayerStart(McJson *j, McMeta *m)
{
    memset(&gP, 0, sizeof gP);
    mc_json_init(j, player_cb, m);
    j->deepSkip = 1;
    j->deepMax = MC_JSON_DEPTH;
    j->lsink = gUrlSink;
    j->lsinkMax = (long)sizeof gUrlSink;
}

static int gNeedRenew;           /* (M70-F3) set while the pool is empty */
static char gReqId[MC_IDMAX];    /* the id asked for: names the files */

static int PlayerReq(const char *id, McReq *r)
{
    long n = 0;
    int  bad;
    if (!IdOk(id) || ApiUrl(r, "player") != 0) return -1;
    Cpy(gReqId, id, MC_IDMAX);
    bad = Context(gBody, &n, 1);
    bad |= Put(gBody, &n, MCYT_BODYMAX, ",\"videoId\":\"", 0);
    bad |= Put(gBody, &n, MCYT_BODYMAX, id, 1);
    bad |= Put(gBody, &n, MCYT_BODYMAX, "\",\"contentCheckOk\":true,\"racyCheckOk\":true}", 0);
    bad |= Headers(1);
    if (bad) return -1;
    Cpy(r->logq, id, MCP_LOGQMAX);
    r->body = gBody;
    r->bodyLen = n;
    r->headers = gHdr;
    r->ua = PCfg("user_agent");
    return 0;
}

static int YT_ItemReq(const McProvider *p, const char *id, McReq *r)
{
    (void)p;
    gClient = gAskFallback && strcmp(id, gReqId) == 0;
    gAskFallback = 0;
    return PlayerReq(id, r);
}

static void YT_ItemBegin(McMeta *m)
{
    memset(m, 0, sizeof(*m));
    gNeedRenew = 0;
    PlayerStart(&m->j, m);
}

static int YT_ItemFeed(McMeta *m, const char *buf, long n)
{
    return mc_json_feed(&m->j, buf, n);
}

static void Refuse(const char *why)
{
    char t[160];
    sprintf(t, "YouTube refused this video: %.120s", why);
    mcp_set_refusal(t);
}

/* (M70-F4) the refusal just set may be temporary: allow a pause + retry */
static void Retryable(void)
{
    mcp_set_refusal_retry((long)ULong(Cfg("retry_secs")));
}

/* (0.9.1) no combined file: use the separate picture and sound, if both
   have direct links. 1 = f[] now holds the pictures */
static int TakeSplit(void)
{
    int i;
    if (gP.nad == 0) return 0;
    if (gP.aud.uoff == 0 && gP.naudio > 0) return 0;   /* it HAS sound */
    gP.nf = 0;
    for (i = 0; i < gP.nad; i++) gP.f[gP.nf++] = gP.ad[i];
    gP.split = 1;
    return 1;
}

/* after a /player answer: 0 = usable formats in gP, else refusal set */
static int PlayerVerdict(void)
{
    int i, usable = 0;
    if (gP.sawStatus && strcmp(gP.status, "OK") != 0)
    {
        if (gP.reason[0]) Refuse(gP.reason);
        else Refuse(gP.status);                  /* LOGIN_REQUIRED, ... */
        if (strcmp(gP.status, "LOGIN_REQUIRED") == 0) Retryable();
        return -1;
    }
    if (gP.live) { Refuse("live streams cannot be played."); return -1; }
    for (i = 0; i < gP.nf; i++)
        if (gP.f[i].uoff != 0 && gP.f[i].mp4) usable++;
    if (usable) return 0;
    if (TakeSplit()) return 0;
    if (gP.poolFull) Refuse("too many links (pool full).");
    else if (gP.nf > 0) Refuse("its files need a signature (no direct link).");
    else if (gP.nadapt > 0 || gP.sabr)      /* (0.9.1) was "only SABR ..." */
        mcp_set_refusal("YouTube gave no direct link for this video. "
                        "Try again later.");
    else Refuse("no playable file.");
    if (!gP.poolFull) Retryable();           /* (M70-F4) it came back later */
    return -1;
}

static void UrlsArrived(void)
{
    long lim = (long)ULong(Cfg("url_max_age"));
    if (lim <= 0) lim = 18000L;
    if (gP.expires > 1200L && gP.expires - 600L < lim) lim = gP.expires - 600L;
    gUrlMaxAge = lim;
    gUrlTime = mc_yt_clock != NULL ? mc_yt_clock() : 0UL;
}

static long RankClassic(const McFile *f, int g3, long mhz)
{
    long h = f->height;
    int  good = g3 ? (mc_g3_verdict(mhz, f->width, h, 0L, MC_PCLASS_MAIN, 0, NULL)
                      == MC_G3_PLAYS) : (h <= 480);
    return good ? 100000L - h : 100000L + h;
}

/* (0.8) smooth-first (mc_smooth) = lowest/lightest first; else the 0.7b order */
static long Rank(const McFile *f, int g3, long mhz)
{
    if (gP.split)
    {   /* (0.9.1) 240p on a G3 (or smooth-first), else 360p; then the
           smaller ones, then the larger ones */
        long want = (g3 || mc_smooth()) ? 240L : 360L;
        long h = f->width > 0 && f->width < f->height ? f->width : f->height;
                                      /* upright films: 360p is 360 wide */
        return h <= want ? want - h : 1000L + h;
    }
    if (mc_smooth()) return (long)f->height;
    return RankClassic(f, g3, mhz);
}

static int YT_ItemEnd(McMeta *m)
{
    int  i, k, g3 = mc_cpu_g3();
    long mhz = mc_cpu_mhz();
    unsigned long key = 5381UL;
    int  order[MCYT_FMTS];
    const char *t;

    if (mc_json_finish(&m->j) != 0) return -1;
    if (!gP.sawStatus && gP.nf == 0) return -1;      /* not a /player answer */
    if (PlayerVerdict() != 0)
    {   /* (0.9.1) ask once more as the fallback client */
        if (gClient == 0 && !gP.live && Cfg("fallback_client_name")[0] != 0)
        {
            gAskFallback = 1;
            mcp_set_refusal_again();
        }
        return MCP_ITEM_REFUSED;
    }
    m->dur_s = gP.lenS;
    for (t = gP.vid; *t; t++) key = (key * 33UL + (unsigned char)*t) & 0x7FFFFFFFUL;
    for (i = 0; i < gP.nf && m->nfiles < MC_MAXFILES; i++)
    {
        YtFmt *x = &gP.f[i];
        McFile *f;
        char host[MCYT_HOSTMAX];
        if (x->uoff == 0 || !x->mp4) { m->droppedFiles++; continue; }
        f = &m->files[m->nfiles++];
        memset(f, 0, sizeof *f);
        sprintf(f->name, "%.20s-%d.mp4", gReqId[0] ? gReqId : gP.vid[0] ? gP.vid : "youtube",
                x->itag);
        Cpy(f->title, x->label, MC_TITLEMAX);
        Cpy(f->format, x->avc ? "h.264" : "MPEG4", MC_FMTMAX);
        Cpy(f->codec, x->avc ? "avc1" : "", 5);
        f->size = x->clen + (gP.split ? gP.aud.clen : 0UL);
        f->width = x->width;
        f->height = x->height;
        f->itag = (short)x->itag;
        f->kbps = (unsigned short)(x->bitrate / 1000L > 65535L ? 65535L : x->bitrate / 1000L);
        f->uoff = x->uoff;
        f->hint = mc_format_hint(f->format);
        f->state = MC_STATE_HINT;
        f->key = key;
        f->skey = key ^ (unsigned long)(x->itag * 7 + 1);
        if (mc_cpu_g3()                    /* (0.8) owner: shown + streamed, marked */
            && (!gP.split || mc_g3_verdict(mhz, x->width, x->height, x->fps * 100L,
                                           MC_PCLASS_MAIN, 1, NULL) != MC_G3_PLAYS))
            f->note = MC_FILE_NOTE_STUTTER;
        if (m->dur_s == 0 && x->durMs > 0) m->dur_s = x->durMs;
        if (UrlHost(mcp_pool_get(m, x->uoff), host, (long)sizeof host) == 0) AllowAdd(host);
    }
    for (i = 0; i < m->nfiles; i++) order[i] = i;
    for (i = 1; i < m->nfiles; i++)
    {
        int v = order[i];
        long rv = Rank(&m->files[v], g3, mhz);
        for (k = i - 1; k >= 0 && Rank(&m->files[order[k]], g3, mhz) > rv; k--)
            order[k + 1] = order[k];
        order[k + 1] = v;
    }
    m->ncand = 0;
    for (i = 0; i < m->nfiles && m->ncand < MC_MAXCAND; i++)
        mc_file_cand(&m->files[order[i]], &m->cand[m->ncand++]);
    m->droppedCand = m->nfiles - m->ncand;
    UrlsArrived();
    return 0;
}

/* ---------------- expiring URLs: ask /player again ---------------- */



static int YT_ResolveReq(const McProvider *p, const char *id, const McMeta *m,
                         const McCand *c, McReq *r)
{
    int stale = mcp_take_stale();
    (void)p;
    (void)c;
    if (gNeedRenew) stale = 1;      /* (M70-F3) a failed renewal left no URLs */
    if (!stale && mc_yt_clock != NULL && gUrlTime != 0
        && mc_yt_clock() - gUrlTime > (unsigned long)gUrlMaxAge)
        stale = 1;
    if (!stale) return 0;
    if (PlayerReq(id, r) != 0) return -1;
    {   /* (M70-F3) reclaim the URL pool: every old offset dies here and the
           new answer re-fills it (YT_ResolveEnd restores all files/cands) */
        McMeta *wm = (McMeta *)m;
        int k;
        wm->upoolLen = 0;
        for (k = 0; k < wm->nfiles; k++) wm->files[k].uoff = 0;
        for (k = 0; k < wm->ncand; k++) wm->cand[k].uoff = 0;
        gNeedRenew = 1;
    }
    PlayerStart(&gRJ, (McMeta *)m);
    return 1;
}

static int YT_ResolveFeed(McMeta *m, const char *buf, long n)
{
    (void)m;
    return mc_json_feed(&gRJ, buf, n);
}

static int YT_ResolveEnd(McMeta *m, McCand *c)
{
    int i, fi, ci, got = 0, itag = -1;
    char host[MCYT_HOSTMAX];
    if (mc_json_finish(&gRJ) != 0) { Refuse("its answer could not be read."); return -1; }
    if (PlayerVerdict() != 0) return -1;
    for (i = 0; i < m->nfiles; i++)
        if (strcmp(m->files[i].name, c->name) == 0) { itag = m->files[i].itag; break; }
    /* (M70-F3) the pool was reset: give every file/cand its new URL (by itag) */
    for (i = 0; i < gP.nf; i++)
    {
        if (gP.f[i].uoff == 0) continue;
        for (fi = 0; fi < m->nfiles; fi++)
        {
            McFile *f = &m->files[fi];
            if (f->itag != gP.f[i].itag) continue;
            f->uoff = gP.f[i].uoff;
            for (ci = 0; ci < m->ncand; ci++)
                if (strcmp(m->cand[ci].name, f->name) == 0) m->cand[ci].uoff = f->uoff;
            if (f->itag == itag) c->uoff = f->uoff;
        }
        if (gP.f[i].itag == itag) got = 1;
    }
    if (got)
    {
        if (UrlHost(mcp_pool_get(m, c->uoff), host, (long)sizeof host) == 0) AllowAdd(host);
        gNeedRenew = 0;
        UrlsArrived();
        return 0;
    }
    Refuse("this file is no longer offered.");
    return -1;
}

static int YT_MediaUrls(const McProvider *p, const char *id, const McMeta *m,
                        const McCand *c, char urls[][MC_URLMAX], int maxUrls)
{
    const char *u = mcp_pool_get(m, c->uoff);
    char host[MCYT_HOSTMAX];
    (void)p;
    (void)id;
    if (maxUrls < 1 || u[0] == 0 || strlen(u) >= (unsigned long)MC_URLMAX)
    {
        Refuse("no direct link for this file.");
        return -1;
    }
    if (UrlHost(u, host, (long)sizeof host) == 0) AllowAdd(host);
    strcpy(urls[0], u);
    return 1;
}

/* (0.9.1) see McProvider.split */
static int YT_Split(const McMeta *m, const McCand *c, McSplit *s)
{
    int  i, itag = -1;
    char host[MCYT_HOSTMAX];
    const char *u;
    if (!gP.split) return 0;
    for (i = 0; i < m->nfiles; i++)
        if (strcmp(m->files[i].name, c->name) == 0) itag = m->files[i].itag;
    for (i = 0; i < gP.nf; i++)
        if (gP.f[i].itag == itag && gP.f[i].uoff != 0)
        {
            memset(s, 0, sizeof *s);
            s->vsize = gP.f[i].clen;
            s->fps100 = gP.f[i].fps * 100L;
            if (gP.aud.uoff != 0)
            {
                u = mcp_pool_get(m, gP.aud.uoff);
                if (strlen(u) >= (unsigned long)MC_URLMAX) return 0;
                strcpy(s->aurl, u);
                s->asize = gP.aud.clen;
                if (UrlHost(u, host, (long)sizeof host) == 0) AllowAdd(host);
            }
            return 1;
        }
    return 0;
}

const McProvider mc_prov_youtube =
{
    MCP_ID_YOUTUBE, "youtube", "YouTube",
    MCP_F_HTTPS | MCP_F_VIA_PROXY | MCP_F_EXPIRING, 360,
    "The answer was not what YouTube usually sends.",
    "YouTube sent something that is not a search result.",
    "YouTube has no video by that id.",
    YT_SearchReq, YT_SearchBegin, YT_SearchFeed, YT_SearchEnd,
    YT_ItemReq, YT_ItemBegin, YT_ItemFeed, YT_ItemEnd,
    YT_ResolveReq, YT_ResolveFeed, YT_ResolveEnd,
    YT_MediaUrls, mc_g3_lighter, YT_AllowHost, YT_MediaUa, YT_RedirectOk, NULL,
    YT_Split
};
