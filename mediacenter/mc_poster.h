/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_poster.h -- (1.0) posters for the details panel: the portable state
    machine (settle, fetch, cancel, decode, 8-entry memory cache, size cap,
    fallback) and the poster URL of each source. Strict C89, no Toolbox
    calls: host-tested (test10). The shell supplies the platform half in
    McPosterOps: start/cancel an asynchronous fetch (Mac: mcf_get from the
    idle path, its idle callback gives up as soon as an event is pending;
    see MediaCenter.c PosterStart), decode (Mac: QuickTime
    GraphicsImporter into a GWorld at screen depth, scaled ONCE to fit
    168x112 letterboxed; host: a stub) and release an image.

    Rules (William, 1.0): the fetch starts MPO_SETTLE_TICKS (0.3 s) after
    the selection settles; a new selection cancels it; NOTHING is fetched
    while a film is buffering or playing (mpo_set_blocked); the event
    loop is never blocked; no disk cache; at most MPO_MAX_BYTES bytes are
    accepted (bigger answers -> fallback art); "Show posters" off ->
    fallback art and the cache is emptied.
*/
#ifndef MC_POSTER_H_INCLUDED
#define MC_POSTER_H_INCLUDED

#define MPO_CACHE        8        /* images kept in memory (LRU)          */
#define MPO_SETTLE_TICKS 18UL     /* 0.3 s at 60 ticks/s                 */
#define MPO_MAX_BYTES    65536L   /* a poster answer above this: fallback */
#define MPO_URLMAX       256
#define MPO_STAGE_TICKS  480UL    /* (F10) 8 s: connect / handshake / no-progress timeout */
#define MPO_RETRIES      3        /* (F10) event-cancelled fetches of one URL before fallback */

#define MPO_IDLE     0            /* nothing selected / no poster URL     */
#define MPO_SETTLING 1            /* waiting for the selection to settle  */
#define MPO_FETCHING 2            /* the shell is fetching                */
#define MPO_SHOWN    3            /* mpo_image() is the poster            */
#define MPO_FALLBACK 4            /* draw the icon motif                  */
#define MPO_BLOCKED  5            /* a film buffers/plays: wait           */

typedef struct McPosterOps
{
    void *ref;
    int  (*start)(void *ref, const char *url, long maxBytes); /* 0 = started */
    void (*cancel)(void *ref);
    /* 0 = ok, *img = the decoded, scaled image (owned by the cache) */
    int  (*decode)(void *ref, const unsigned char *data, long n, void **img);
    void (*release)(void *ref, void *img);
} McPosterOps;

typedef struct McPoster
{
    McPosterOps ops;
    int  enabled;                 /* "Show posters"                       */
    int  blocked;                 /* a film buffers or plays              */
    int  state;                   /* MPO_*                                */
    char want[MPO_URLMAX];        /* the selected row's poster URL         */
    unsigned long since;          /* tick of the last selection change    */
    void *img;                    /* shown image (a cache entry)          */
    struct { char url[MPO_URLMAX]; void *img; unsigned long used; } c[MPO_CACHE];
    unsigned long clock;          /* LRU counter                          */
    /* counters (tests, log) */
    long fetches, cancels, decodes, fails, evictions, hits;
    int  tries;                   /* (F10) event-cancelled fetches of the wanted URL */
} McPoster;

void  mpo_init(McPoster *p, const McPosterOps *ops);
void  mpo_free(McPoster *p);                      /* releases the cache */
/* (F11) the host part of a URL (no scheme, userinfo, port, path or query) for log lines */
void  mpo_url_host(const char *url, char *out, int max);
void  mpo_enable(McPoster *p, int on);            /* off: cache emptied */
/* the selection changed: url "" = no poster for this row */
void  mpo_select(McPoster *p, const char *url, unsigned long now);
/* a film starts/stops buffering or playing: cancels a running fetch */
void  mpo_set_blocked(McPoster *p, int on, unsigned long now);
/* (F10 R10#2) the shell's fetch ended because the user clicked or pressed a
   key (or the shell yielded): back to SETTLING (retry after the settle time),
   never left in FETCHING; after MPO_RETRIES such cancels of one URL -> FALLBACK */
void  mpo_cancelled(McPoster *p, unsigned long now);
/* (F10 R10#3) the "do not fetch" predicate: a transfer (gBusy), a live
   stream, or OUR film open in QuickTime Player (McDepth.playing) */
int   mpo_block_wanted(int busy, int streaming, int film_playing);
/* call from the idle path: starts the fetch once settled */
void  mpo_idle(McPoster *p, unsigned long now);
/* the shell's fetch finished: ok 0 = failed; n > MPO_MAX_BYTES = refused */
void  mpo_done(McPoster *p, int ok, const unsigned char *data, long n);
int   mpo_state(const McPoster *p);
void *mpo_image(const McPoster *p);               /* NULL unless SHOWN  */

/* ---- poster URLs (1.0). 0 = ok, -1 = none for this row ---- */
/* Internet Archive: https://archive.org/services/img/<identifier>
   (follow redirects; every file in an item shares the item's poster) */
int mpo_url_ia(const char *identifier, char *out, long max);
/* YouTube: https://i.ytimg.com/vi/<id>/mqdefault.jpg (id: [A-Za-z0-9_-]) */
int mpo_url_yt(const char *id, char *out, long max);
/* PeerTube: the instance host + thumbnailPath ("/lazy-static/..."); a
   full thumbnailUrl ("https://...") is used as it is */
int mpo_url_pt(const char *host, const char *thumb, char *out, long max);
/* NASA: the "~thumb.jpg" preview link of the search answer; with no
   link, the same URL built from the nasa_id */
int mpo_url_nasa(const char *nasa_id, const char *link, char *out, long max);

/* ---- (F10 R10#16) NASA duration: metadata.json beside the poster ----
   The same state machine runs a second McPoster whose "image" is the
   duration: mpo_dur_img(d) = d + 1 as a non-NULL pointer (so the 8-entry
   cache keeps it), mpo_dur_of(img) = seconds (0 = none). */
int   mpo_url_nasa_meta(const char *nasa_id, char *out, long max);
void *mpo_dur_img(long seconds);
long  mpo_dur_of(const void *img);
/* McPosterOps.decode for the metadata fetch: data[n] must be 0 (the shell
   keeps one spare byte). 0 = a duration was found, *img = mpo_dur_img() */
int   mpo_dur_decode(const unsigned char *data, long n, void **img);

#endif
