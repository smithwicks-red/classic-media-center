/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_provider.h -- (0.7a) SOURCE PROVIDERS for Classic Media Center.

    Strict C89, portable (no Mac headers, no malloc), like mc_core.h.
    A provider knows ONE video site: how to build its search and item
    requests, how to read its JSON into the provider-independent model
    (McHit / McMeta / McFile / McCand in mc_core.h), how to turn a file
    into media URLs, and which hosts the local https proxy may reach
    for it. mc_fetch.c does the network, the moov check, the verdict and
    stream-vs-download for every provider alike (mcf_search, mcf_meta,
    TryCand, mcf_play_file).

    Provider 1 = archive.org (mc_prov_ia.c; its parsers are the 0.3-0.6.1
    ones in mc_core.c, unchanged). Provider 2 = "fixture" (test07a/,
    host tests only). Planned: Invidious/Piped, PeerTube, an
    experimental YouTube innertube provider (see the shapes below).

    The model, per provider (who fills what):
      McHit   identifier  = the site's id (IA identifier, YouTube id,
                            PeerTube uuid); title; author; dur_s
      McSearch numFound / more
      McMeta  title, author, dur_s, files[] (the list the user sees),
              cand[] (the "Play the item" order, best first),
              upool (direct media URLs), archive-only: server[], dir
      McFile  name (a file-like name; the movie name comes from the URL),
              format (a label mc_format_hint/mc_format_rank understand:
              "h.264", "MPEG4", "512Kb MPEG4" ...), size, width, height,
              codec ("avc1"/"mp4v"/"" = unknown), itag, bitrate,
              uoff (direct URL in upool, 0 = provider builds it),
              resolve (1 = one more request gives the URL), key/skey
              (same film = same key: mc_g3_lighter's sibling rule)
*/
#ifndef MC_PROVIDER_H
#define MC_PROVIDER_H

#include "mc_core.h"

#define MCP_ID_ARCHIVE  1
#define MCP_ID_FIXTURE  2       /* test07a/mc_prov_fixture.c (host only) */
#define MCP_ID_INVIDIOUS 3      /* planned */
#define MCP_ID_PIPED    4       /* planned */
#define MCP_ID_PEERTUBE 5       /* planned */
#define MCP_ID_INNERTUBE 6      /* (0.7c) YouTube innertube: mc_prov_yt.c */
#define MCP_ID_YOUTUBE   MCP_ID_INNERTUBE
#define MCP_ID_COLLECTIONS 7    /* (0.7d) Archive Collections: mc_prov_iac.c */
#define MCP_ID_NASA      8      /* (0.7d) NASA Image and Video Library: mc_prov_nasa.c */

#define MCP_MAX         8       /* registry slots */
#define MCP_LOGQMAX     700     /* McReq.logq (as mcf_search's q[700]) */
#define MCP_UPOOL       16384   /* mc_fetch.c's URL pool for McMeta.upool
                                   ((0.7c) was 8192: googlevideo URLs are
                                   ~1.1 KB, re-requests add new ones) */

/* McProvider.flags */
#define MCP_F_SCOPES     0x0001UL /* search page 1 = title scope first, then
                                     every field if nothing (archive.org) */
#define MCP_F_HTTPS      0x0002UL /* its API needs https                   */
#define MCP_F_VIA_PROXY  0x0004UL /* media URLs are https on hosts that the
                                     local proxy must allow (allow_host)   */
#define MCP_F_EXPIRING   0x0008UL /* media URLs expire (googlevideo): fetch
                                     the item again before Play           */
#define MCP_F_TEST       0x8000UL /* test-only: never offered in the UI    */

/* one request. url: the full URL (GET). logq: the search words as the
   log shows them ("SEARCH q=... page=N"). canned/cannedLen: a body that
   needs no network (fixture; later: unit tests of real parsers).
   headers: (0.7c) extra header lines, each ending in CR LF ("\015\012"),
   or NULL. body/bodyLen: non-NULL = POST these bytes (Content-Length is
   added; give the Content-Type in headers). ua: User-Agent for this
   request, NULL = the app's. mc_fetch.c zeroes the McReq before every
   *_req call, so a provider that sets none of these sends a plain GET
   exactly as before. */
typedef struct McReq
{
    char        url[MC_URLMAX];
    char        logq[MCP_LOGQMAX];
    const char *canned;
    long        cannedLen;
    const char *headers;
    const char *body;           /* (0.7c) */
    long        bodyLen;        /* (0.7c) */
    const char *ua;             /* (0.7c) */
} McReq;

/* (0.7d) SUB-SOURCES. A provider that searches "one of several named
   places" (Archive Collections: computerchronicles, prelinger ...) lists
   them here; the UI shows a SECOND pop-up next to the source pop-up when
   McProvider.sub is not NULL and count() > 1 (hidden otherwise). All
   four calls work on the provider's own static state, like the registry.
     count()     number of choices (>= 1), 0 = none
     name(i)     the label for the pop-up (<= 47 chars), "" if bad i
     key(i)      the stable id the hook / prefs use ("computerchronicles")
     select(i)   make choice i the one the next search uses; 0 ok, -1 bad i
     current()   the chosen index (0 until select is called)
   The UI also has mcp_sub_select_key (hook line "collection <id>") and
   mcp_sub_pref_line / mcp_sub_pref_parse ("sub=<id>", stored beside
   "source=<key>"). The search words may be EMPTY for such a provider
   (browse the choice): its search_req then returns 0, not -1. */
typedef struct McSubSource
{
    int         (*count)(void);
    const char *(*name)(int i);
    const char *(*key)(int i);
    int         (*select)(int i);
    int         (*current)(void);
} McSubSource;

/* (0.9.1) a file offered as a picture-only and a sound-only half (YouTube's
   "adaptive" formats, both fragmented MP4) */
typedef struct McSplit
{
    unsigned long vsize, asize;    /* exact sizes in bytes; asize 0 = the
                                      film has no sound (aurl "")         */
    long          fps100;          /* 0 = unknown                         */
    char          aurl[MC_URLMAX]; /* the sound; the picture is urls[0]   */
} McSplit;

typedef struct McProvider
{
    int           id;           /* MCP_ID_*                            */
    const char   *key;          /* prefs / hook word: "archive" ...    */
    const char   *name;         /* shown: "Internet Archive"           */
    unsigned long flags;        /* MCP_F_*                             */
    int           max_h;        /* tallest rendition it offers, 0 = any */
    /* user-facing texts, kept per provider so archive.org's stay
       byte-identical */
    const char   *msg_bad_answer;  /* body was not JSON                */
    const char   *msg_bad_search;  /* JSON, but not a search result    */
    const char   *msg_no_item;     /* item request: empty / not found  */

    /* search: page is 1-based; scope MC_SCOPE_* (only with MCP_F_SCOPES).
       0 ok, -1 nothing to search for, -2 too long */
    int  (*search_req)(const struct McProvider *p, const char *terms,
                       int scope, int page, McReq *r);
    void (*search_begin)(McSearch *s);
    int  (*search_feed)(McSearch *s, const char *buf, long n); /* 0/-1 */
    int  (*search_end)(McSearch *s);           /* hits, -1 bad        */

    /* item: 0 ok, -1 bad id */
    int  (*item_req)(const struct McProvider *p, const char *id, McReq *r);
    void (*item_begin)(McMeta *m);
    int  (*item_feed)(McMeta *m, const char *buf, long n);   /* 0/-1  */
    int  (*item_end)(McMeta *m);   /* mc_meta_end's codes: 0, -1, -2 no
                                      such item, -3 withdrawn          */

    /* optional (NULL = never): a file whose URL needs one more request
       (Piped /streams, innertube /player). 1 = r filled, fetch it and
       feed resolve_feed; 0 = not needed; -1 = cannot. resolve_end puts
       the URL in m->upool and sets c->uoff (and the McFile's); 0 ok */
    int  (*resolve_req)(const struct McProvider *p, const char *id,
                        const McMeta *m, const McCand *c, McReq *r);
    int  (*resolve_feed)(McMeta *m, const char *buf, long n);
    int  (*resolve_end)(McMeta *m, McCand *c);

    /* the URLs to try for file c, in order (each MC_URLMAX).
       >= 1 count, -1 none fits */
    int  (*media_urls)(const struct McProvider *p, const char *id,
                       const McMeta *m, const McCand *c,
                       char urls[][MC_URLMAX], int maxUrls);
    /* optional: a lighter rendition of file fi for a G3 (NULL = none) */
    int  (*lighter)(const McMeta *m, int fi, long mhz);
    /* optional: 1 = the local proxy may connect to host for this
       provider's media (NULL = none) */
    int  (*allow_host)(const char *host);
    /* (M70-F3) optional: User-Agent of the media GETs (NULL = the app's) */
    const char *(*media_ua)(void);
    /* (M70-F4) optional: may the proxy follow a redirect from from_host to
       to_host (tls = https)?  1 yes, 0 no, -1 no opinion (NULL = -1) */
    int  (*redirect_ok)(const char *from_host, const char *to_host, int tls);
    /* (0.7d) optional: the second pop-up (NULL = none) */
    const McSubSource *sub;
    /* (0.9.1) optional: 1 = c comes in two halves, s filled (call it after
       media_urls); 0 = one ordinary file (NULL = always 0) */
    int  (*split)(const McMeta *m, const McCand *c, McSplit *s);
} McProvider;

/* ---------------- registry ---------------- */
/* Provider 1 (archive.org) is always registered and is the default.
   0..MCP_MAX-1 index, -1 full, -2 a provider with that id/key exists */
int  mcp_register(const McProvider *p);
int  mcp_count(void);
const McProvider *mcp_at(int i);                 /* NULL out of range */
const McProvider *mcp_by_id(int id);             /* NULL unknown      */
const McProvider *mcp_find(const char *key);     /* case-blind, NULL  */
const McProvider *mcp_current(void);             /* never NULL        */
/* make key current: 0 ok, -1 unknown (current unchanged) */
int  mcp_select(const char *key);
/* 1 = some registered provider allows host (mc_stream.c, mc_proxy_ot.c) */
int  mcp_host_allowed(const char *host);
/* (M70-F4) proxy redirect policy: 1 follow, 0 refuse */
int  mcp_redirect_allowed(const char *from, const char *to, int tls);
/* (0.7d) sub-source helpers (all safe on a provider without .sub:
   count 0, name "", select -1) */
int         mcp_sub_count(const McProvider *p);
const char *mcp_sub_name(const McProvider *p, int i);
const char *mcp_sub_key(const McProvider *p, int i);
int         mcp_sub_select(const McProvider *p, int i);
int         mcp_sub_current(const McProvider *p);
int         mcp_sub_select_key(const McProvider *p, const char *key);  /* case-blind, 0/-1 */
/* "sub=<key>" for the current provider ("" if none) / parse: 0 ok */
void        mcp_sub_pref_line(char *out, long outMax);
int         mcp_sub_pref_parse(const char *line);
/* prefs: "source=<key>" (no line end) / parse one such line: 0 ok and
   selected, -1 not such a line or unknown key */
void mcp_pref_line(char *out, long outMax);
int  mcp_pref_parse(const char *line);
/* (0.7) the "Media Center Prefs" text: "source=<key>" CR, then
   "sub=<key>" CR when the current provider has sub-sources; apply =
   every line of text (CR/LF/CRLF), the source line first, then the sub
   line (unknown keys are ignored). 0 = a source line was applied */
void mcp_prefs_text(char *out, long outMax);
int  mcp_prefs_apply(const char *text);

/* ---------------- helpers for provider parsers ---------------- */
/* begin an item for provider p: p->item_begin(m), then m->prov = p->id
   and the pool (pool/poolMax; NULL = none) attached, emptied */
void mcp_item_begin(const McProvider *p, McMeta *m, char *pool,
                    long poolMax);
/* copy s into m->upool; 1-based offset, 0 = no pool / full / empty */
long mcp_pool_add(McMeta *m, const char *s);
/* (M70-F3) User-Agent for this provider's media GETs: YouTube = the
   ANDROID player UA (config player_user_agent); others NULL (app UA) */
const char *mcp_media_ua(const McProvider *p);
extern const char *mcf_media_ua;   /* UA for media GETs of the item playing (set by mc_fetch) */
const char *mcp_pool_get(const McMeta *m, long uoff);   /* "" if 0/bad */

/* (0.7c) item_end may return MCP_ITEM_REFUSED: the site answered but
   refuses the item (YouTube LOGIN_REQUIRED, UNPLAYABLE, no direct URL);
   mcp_refusal() is the short sentence for the LCD. */
#define MCP_ITEM_REFUSED (-4)
void        mcp_set_refusal(const char *msg);     /* copied, <= 159 chars */
const char *mcp_refusal(void);
/* (M70-F4) a refusal that may be temporary (YouTube: SABR-only, sign-in):
   secs > 0 = the first pause before asking again (the second is doubled);
   cleared by every mcp_set_refusal */
void        mcp_set_refusal_retry(long secs);
long        mcp_refusal_retry(void);
/* (0.9.1) the provider has another way to ask (YouTube: a second client):
   ask again at once, no pause, no message. Cleared by mcp_set_refusal */
void        mcp_set_refusal_again(void);
int         mcp_refusal_again(void);
/* (0.7c) MCP_F_EXPIRING: mc_fetch.c marks the open item's URLs stale when
   a media server answers 403; the provider's resolve_req sees it (and
   takes it back) and asks the site again. */
void mcp_mark_stale(void);
int  mcp_take_stale(void);                        /* 1 = was marked */

/* the built-in providers */
extern const McProvider mc_prov_archive;          /* mc_prov_ia.c      */
/* (0.8) archive.org item end (mc_meta_end + the smooth-first order); the
   Archive Collections provider shares it */
int mc_prov_ia_item_end(McMeta *m);
/* (0.7b) PeerTube via SepiaSearch (mc_prov_pt.c). Registered by the app
   (MediaCenter.c), selected by the hook word "source peertube". Item id
   = "<instance host[:port]>/<uuid>". Tests: mc_pt_search_base replaces
   https://sepiasearch.org; mc_pt_forget_hosts empties allow_host's ring */
extern const McProvider mc_prov_peertube;
extern const char *mc_pt_search_base;
void mc_pt_forget_hosts(void);
/* (0.7d) Archive Collections (mc_prov_iac.c): provider 1's parsers, the
   search restricted to collection:"<id>" (+ the user's words; none = browse
   the collection, most downloaded first). Hook words "source collections"
   and "collection <id>". Pick list = built-in table, replaced by the text
   file "Media Center Collections" (lines "id|Display name", # comments).
   mc_iac_cfg_text: number of entries now in use (0 lines used = built-in
   table kept). mc_iac_cfg_reset: built-in table. */
extern const McProvider mc_prov_collections;
int  mc_iac_cfg_text(const char *text, long n);
void mc_iac_cfg_reset(void);
/* (0.7d) NASA Image and Video Library (mc_prov_nasa.c): search =
   images-api.nasa.gov/search?q=..&media_type=video&page=N, item =
   /asset/<nasa_id> (files on images-assets.nasa.gov, https). No key.
   Tests: mc_nasa_api_base replaces https://images-api.nasa.gov;
   mc_nasa_test_host (bare host, NULL = none) is one more host that
   allow_host / the file filter accept. Hook word "source nasa". */
extern const McProvider mc_prov_nasa;
extern const char *mc_nasa_api_base;
extern const char *mc_nasa_test_host;

/* (0.7c) YouTube (innertube, mc_prov_yt.c): search = WEB client
   /youtubei/v1/search, item = ANDROID client /youtubei/v1/player, one
   McFile per formats[] entry with a direct url (itag 18 today).
   Registered by the app, hook word "source youtube". Client strings
   live in ONE table (mc_yt_cfg_*), overridable by key=value lines of
   the text file "Media Center YouTube" beside the app (BUILD_NOTES_07C.md).
   key api_base replaces https://www.youtube.com (tests); mc_yt_clock
   (seconds, NULL = no clock: only a 403 renews a URL). */
extern const McProvider mc_prov_youtube;
extern unsigned long (*mc_yt_clock)(void);
/* one "key=value" line (CR/LF/# comments ok): 1 used, 0 blank/comment,
   -1 unknown key or bad value */
int  mc_yt_cfg_line(const char *line);
/* a whole file's text: number of keys used */
int  mc_yt_cfg_text(const char *text, long n);
void mc_yt_cfg_reset(void);                       /* built-in values */
const char *mc_yt_cfg_get(const char *key);       /* NULL unknown */
void mc_yt_forget(void);       /* tests: tokens, hosts, URL times */
/* (tests / later UI) the last search page's extras for hit i */
const char *mc_yt_hit_published(int i);
const char *mc_yt_hit_views(int i);

/* ==================================================================
   JSON shapes of the planned providers (for the next jobs; every one
   is read with McJson, every request is https through mcf_get).
   KNOWN GAP: McJson cuts strings at MC_JSON_STRMAX-1 (255) chars and
   sets j->truncated; googlevideo URLs are 600-1000 chars, so the
   Invidious/Piped job must add a long-string sink (feed a too-long
   string straight into McMeta.upool) before parsing "url".

   (a) Invidious  GET /api/v1/search?q=WORDS&page=N&type=video
       [ { "type":"video", "title":"..", "videoId":"dQw4w9WgXcQ",
           "author":"..", "lengthSeconds":212, "viewCount":.. }, ... ]
       -> McHit identifier=videoId, title, author, dur_s; more = (n>0)
       GET /api/v1/videos/ID   (?local=true: media via the instance)
       { "title":"..", "author":"..", "lengthSeconds":212,
         "formatStreams":[ { "itag":"18", "url":"https://..googlevideo..",
             "type":"video/mp4; codecs=\"avc1.42001E, mp4a.40.2\"",
             "qualityLabel":"360p", "size":"640x360", "container":"mp4",
             "bitrate":"..", "resolution":"360p" } ],
         "adaptiveFormats":[ ...video-only / audio-only: not used... ] }
       -> McFile per formatStreams entry: itag, codec from type
          ("avc1"), width/height from size, format "h.264" (itag 18 =
          Baseline 360p + AAC, progressive), uoff = url; flags
          MCP_F_HTTPS|MCP_F_VIA_PROXY|MCP_F_EXPIRING. Instance list +
          health check + failover live in that provider (its req
          builders pick the instance).
   (b) Piped      GET /search?q=WORDS&filter=videos  (nextpage token)
       { "items":[ { "url":"/watch?v=ID", "title":"..",
                     "uploaderName":"..", "duration":212 } ],
         "nextpage":".." }
       GET /streams/ID
       { "title":"..", "uploader":"..", "duration":212,
         "videoStreams":[ { "url":"..", "format":"MPEG_4",
             "quality":"360p", "mimeType":"video/mp4", "codec":"avc1.42001E",
             "videoOnly":false, "itag":18, "width":640, "height":360,
             "bitrate":.., "contentLength":.. } ],
         "audioStreams":[ ... ] }
       -> only videoOnly:false entries (progressive) become McFiles
   (c) PeerTube   GET https://sepiasearch.org/api/v1/search/videos
                      ?search=WORDS&start=N&count=25
       { "total":123, "data":[ { "uuid":"..", "name":"..",
           "duration":212, "account":{"displayName":".."},
           "channel":{"displayName":".."},
           "url":"https://INSTANCE/videos/watch/UUID" } ] }
       -> identifier = "INSTANCE/UUID" (the item request needs the host)
       GET https://INSTANCE/api/v1/videos/UUID
       { "name":"..", "duration":212,
         "files":[ { "fileUrl":"https://../UUID-360.mp4",
             "resolution":{"id":360,"label":"360p"}, "size":12345678,
             "fps":30 } ],
         "streamingPlaylists":[ HLS: not used ] }
       -> McFile per files[]: height = resolution.id, size, uoff =
          fileUrl; allow_host = the instance host
   (d) innertube: DONE in 0.7c (mc_prov_yt.c, BUILD_NOTES_07C.md):
       POST /youtubei/v1/search (WEB) and /youtubei/v1/player (ANDROID)
       with McReq.headers/body/ua; streamingData.formats[] url (itag 18);
       "signatureCipher" entries are refused (no JS here).
   (0.7c) The 255-char gap above is closed by McJson.lsink.
   ================================================================== */

/* (1.0) PeerTube: thumbnailUrl / thumbnailPath of hit i of the last
   search answer ("" = none); see mc_poster.h mpo_url_pt */
const char *mcpt_thumb(int i);

#endif
