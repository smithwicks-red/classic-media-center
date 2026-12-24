/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_frag.c -- (0.9.1) see mc_frag.h.

    Boxes read (ISO 14496-12): moov/mvex/trex and moov/trak (one track per
    file), moof/traf with tfhd, tfdt, trun. sidx, styp, udta and the like
    are passed over. One trun = one chunk of the new movie.
*/
#include <string.h>
#include "mc_frag.h"

#define MCFG_CAP_MAX   (1024UL * 1024UL)    /* largest moov / moof taken   */
#define MCFG_MOVIE_TS  600UL                /* QuickTime's usual time scale */
#define MCFG_MAX_TS    1000000UL
#define MCFG_MAX_LEAD  36000UL              /* 60 s between sound and picture */
#define MCFG_MAX_SAMP  2000000UL            /* 18 h of 30 fps               */

static unsigned long R32(const unsigned char *p)
{
    return ((unsigned long)p[0] << 24) | ((unsigned long)p[1] << 16)
         | ((unsigned long)p[2] << 8) | (unsigned long)p[3];
}

static int Is(const unsigned char *p, const char *t)
{
    return p[0] == (unsigned char)t[0] && p[1] == (unsigned char)t[1]
        && p[2] == (unsigned char)t[2] && p[3] == (unsigned char)t[3];
}

/* a 32-bit two's complement value as a long, whatever long's size */
static long S32(unsigned long v)
{
    v &= 0xFFFFFFFFUL;
    if (v & 0x80000000UL) return -(long)(0xFFFFFFFFUL - v) - 1L;
    return (long)v;
}

static int Bad(McFrag *f, int err, const char *msg)
{
    if (f->err == 0) { f->err = err; f->msg = msg; }
    return 1;
}

/* ---------------- lists ---------------- */

static int Add(McFrag *f, McfgList *l, unsigned long v)
{
    if (l->tail == NULL || l->tail->used >= MCFG_BLKN)
    {
        McfgBlk *b = (McfgBlk *)f->alloc((long)sizeof(McfgBlk));
        if (b == NULL) return Bad(f, MCFG_ERR_NOMEM, "Not enough memory for this film's tables.");
        b->next = NULL;
        b->used = 0;
        if (l->tail != NULL) l->tail->next = b; else l->head = b;
        l->tail = b;
    }
    l->tail->v[l->tail->used++] = v & 0xFFFFFFFFUL;
    l->count++;
    return 0;
}

static void FreeList(McFrag *f, McfgList *l)
{
    McfgBlk *b = l->head;
    while (b != NULL)
    {
        McfgBlk *n = b->next;
        f->release(b);
        b = n;
    }
    memset(l, 0, sizeof *l);
}

/* (count, value) runs. MCFG_BLKN is even, so a pair never straddles
   two blocks */
static int AddRun(McFrag *f, McfgList *l, unsigned long v)
{
    v &= 0xFFFFFFFFUL;
    if (l->tail != NULL && l->tail->used >= 2
        && l->tail->v[l->tail->used - 1] == v)
    {
        l->tail->v[l->tail->used - 2]++;
        return 0;
    }
    if (Add(f, l, 1UL)) return 1;
    return Add(f, l, v);
}

/* ---------------- boxes in memory ---------------- */

/* next child in [*at, end): its body and length; 0 = none, -1 = broken */
static int Next(const unsigned char *b, unsigned long *at, unsigned long end,
                const unsigned char **type, unsigned long *body,
                unsigned long *blen)
{
    unsigned long n;
    if (*at == end) return 0;
    if (end - *at < 8) return -1;
    n = R32(b + *at);
    if (n < 8 || n > end - *at) return -1;      /* 64-bit / to-the-end: no */
    *type = b + *at + 4;
    *body = *at + 8;
    *blen = n - 8;
    *at += n;
    return 1;
}

/* the first child t of the box whose body is [at, end). 1 found */
static int Child(const unsigned char *b, unsigned long at, unsigned long end,
                 const char *t, unsigned long *body, unsigned long *blen)
{
    const unsigned char *ty;
    while (Next(b, &at, end, &ty, body, blen) == 1)
        if (Is(ty, t)) return 1;
    return 0;
}

static int TakeMoov(McFrag *f)
{
    const unsigned char *b = f->cap;
    unsigned long at, n, x, xn;
    if (f->moov != NULL) return Bad(f, MCFG_ERR_FORMAT, "The file has two headers.");
    if (!Child(b, 8, f->cap_len, "trak", &at, &n)
        || !Child(b, at, at + n, "tkhd", &x, &xn) || xn < 24)
        return Bad(f, MCFG_ERR_FORMAT, "The file's header has no track.");
    if (b[x] == 1)
    {
        if (xn < 36) return Bad(f, MCFG_ERR_FORMAT, "The file's track header is cut short.");
        f->track_id = R32(b + x + 20);
    }
    else f->track_id = R32(b + x + 12);
    if (Child(b, 8, f->cap_len, "mvex", &at, &n))
    {
        const unsigned char *ty;
        unsigned long end = at + n;
        while (Next(b, &at, end, &ty, &x, &xn) == 1)
            if (Is(ty, "trex") && xn >= 24 && R32(b + x + 4) == f->track_id)
            {
                f->def_dur = R32(b + x + 12);
                f->def_size = R32(b + x + 16);
                f->def_flags = R32(b + x + 20);
            }
    }
    f->moov = f->cap;
    f->moov_len = f->cap_len;
    f->cap = NULL;
    return 0;
}

static int TakeTraf(McFrag *f, unsigned long at, unsigned long end)
{
    const unsigned char *b = f->cap, *ty;
    unsigned long x, n, fl, dur = f->def_dur, size = f->def_size;
    unsigned long flags = f->def_flags, databeg = f->box_at, next = 0;
    int  have_tfhd = 0, have_next = 0, r;

    while ((r = Next(b, &at, end, &ty, &x, &n)) == 1)
    {
        if (Is(ty, "tfhd"))
        {
            unsigned long p = x + 8, e = x + n;
            if (have_tfhd || n < 8) goto cut;
            have_tfhd = 1;
            fl = R32(b + x) & 0xFFFFFFUL;
            if (R32(b + x + 4) != f->track_id) return 0;     /* not ours */
            if (fl & 0x1UL)                      /* base-data-offset      */
            {
                if (e - p < 8 || R32(b + p) != 0) goto cut;
                databeg = R32(b + p + 4);
                p += 8;
            }
            if (fl & 0x2UL)  { if (e - p < 4) goto cut; p += 4; }
            if (fl & 0x8UL)  { if (e - p < 4) goto cut; dur = R32(b + p); p += 4; }
            if (fl & 0x10UL) { if (e - p < 4) goto cut; size = R32(b + p); p += 4; }
            if (fl & 0x20UL) { if (e - p < 4) goto cut; flags = R32(b + p); p += 4; }
        }
        else if (Is(ty, "tfdt"))
        {
            unsigned long t;
            if (!have_tfhd || n < 8) goto cut;
            if (b[x] == 1)
            {
                if (n < 12 || R32(b + x + 4) != 0) goto cut;
                t = R32(b + x + 8);
            }
            else t = R32(b + x + 4);
            if (!f->have_t0) { f->t0 = t; f->have_t0 = 1; }
            if (t < f->t0 || t - f->t0 > 0x7FFFFFFFUL) goto cut;
            t -= f->t0;
            if (t > f->dur && f->nsamples > 0)
            {   /* a gap: the last sample stays up longer. Its run is split */
                McfgBlk *k = f->stts.tail;
                unsigned long d = k->v[k->used - 1], gap = t - f->dur;
                if (gap > 0x7FFFFFFFUL - (d & 0x7FFFFFFFUL)) goto cut;
                if (k->v[k->used - 2] > 1)
                {
                    k->v[k->used - 2]--;
                    if (Add(f, &f->stts, 1UL) || Add(f, &f->stts, d + gap)) return 1;
                }
                else k->v[k->used - 1] = d + gap;
                f->dur = t;
            }
            else if (t < f->dur && f->nsamples > 0)
                return Bad(f, MCFG_ERR_FORMAT, "The film's fragments overlap in time.");
        }
        else if (Is(ty, "trun"))
        {
            unsigned long cnt, i, p = x + 8, e = x + n, off, total = 0, per = 0, first = 0;
            int ver, has_first = 0;
            if (!have_tfhd || n < 8) goto cut;
            ver = b[x];
            fl = R32(b + x) & 0xFFFFFFUL;
            cnt = R32(b + x + 4);
            off = have_next ? next : databeg;
            if (fl & 0x1UL)
            {
                long rel;
                if (e - p < 4) goto cut;
                rel = S32(R32(b + p));
                p += 4;
                if (rel < 0 || (unsigned long)rel > 0xFFFFFFFFUL - databeg) goto cut;
                off = databeg + (unsigned long)rel;
            }
            if (fl & 0x4UL) { if (e - p < 4) goto cut; first = R32(b + p); p += 4; has_first = 1; }
            if (fl & 0x100UL) per += 4;
            if (fl & 0x200UL) per += 4;
            if (fl & 0x400UL) per += 4;
            if (fl & 0x800UL) per += 4;
            if (cnt > MCFG_MAX_SAMP - f->nsamples)
                return Bad(f, MCFG_ERR_FORMAT, "The film has too many pictures.");
            if (per != 0 && cnt > (e - p) / per) goto cut;
            if (cnt == 0) continue;
            for (i = 0; i < cnt; i++)
            {
                unsigned long d = dur, s = size, g = flags;
                long c = 0;
                if (fl & 0x100UL) { d = R32(b + p); p += 4; }
                if (fl & 0x200UL) { s = R32(b + p); p += 4; }
                if (fl & 0x400UL) { g = R32(b + p); p += 4; }
                else if (i == 0 && has_first) g = first;
                if (fl & 0x800UL)
                {
                    c = S32(R32(b + p));
                    if (ver == 0 && c < 0) goto cut;
                    p += 4;
                }
                if (s > f->size || total > f->size - s) goto cut;
                total += s;
                if (d > 0x7FFFFFFFUL - f->dur) goto cut;
                f->dur += d;
                f->nsamples++;
                if (Add(f, &f->sizes, s) || AddRun(f, &f->stts, d)
                    || AddRun(f, &f->ctts, (unsigned long)c)) return 1;
                if (f->nsamples == 1 || c < f->min_cts) f->min_cts = c;
                if (c != 0) f->any_cts = 1;
                if (g & 0x10000UL)
                {   /* no list while every sample is a key sample (sound):
                       write 1 .. n-1 when the first other one appears */
                    if (f->all_sync)
                    {
                        unsigned long j;
                        f->all_sync = 0;
                        for (j = 1; j < f->nsamples; j++)
                            if (Add(f, &f->sync, j)) return 1;
                    }
                }
                else if (!f->all_sync && Add(f, &f->sync, f->nsamples)) return 1;
            }
            if (off < f->box_at + f->cap_len || off > f->size || total > f->size - off)
                return Bad(f, MCFG_ERR_FORMAT, "The film's fragments point outside the file.");
            if (Add(f, &f->chunks, f->base + off) || Add(f, &f->chunks, cnt)) return 1;
            next = off + total;
            have_next = 1;
        }
    }
    if (r == 0) return 0;
cut:
    return Bad(f, MCFG_ERR_FORMAT, "A fragment of this film is malformed.");
}

static int TakeMoof(McFrag *f)
{
    const unsigned char *ty;
    unsigned long at = 8, x, n;
    int r;
    if (f->moov == NULL) return Bad(f, MCFG_ERR_FORMAT, "A fragment came before the header.");
    while ((r = Next(f->cap, &at, f->cap_len, &ty, &x, &n)) == 1)
        if (Is(ty, "traf") && TakeTraf(f, x, x + n)) return 1;
    if (r < 0) return Bad(f, MCFG_ERR_FORMAT, "A fragment of this film is malformed.");
    f->release(f->cap);
    f->cap = NULL;
    return 0;
}

/* ---------------- the stream ---------------- */

void mc_frag_init(McFrag *f, McfgAlloc a, McfgFree r, unsigned long base,
                  unsigned long size)
{
    memset(f, 0, sizeof *f);
    f->alloc = a;
    f->release = r;
    f->base = base;
    f->size = size;
    f->hneed = 8;
    f->all_sync = 1;
    if (size > 0x7FFFFFFFUL || base > 0x7FFFFFFFUL - size)
        (void)Bad(f, MCFG_ERR_FORMAT, "The film is larger than 2 GB.");
}

void mc_frag_free(McFrag *f)
{
    if (f->release == NULL) return;
    if (f->cap != NULL) f->release(f->cap);
    if (f->moov != NULL) f->release(f->moov);
    f->cap = f->moov = NULL;
    FreeList(f, &f->sizes);
    FreeList(f, &f->stts);
    FreeList(f, &f->ctts);
    FreeList(f, &f->sync);
    FreeList(f, &f->chunks);
}

int mc_frag_feed(McFrag *f, const unsigned char *d, unsigned long n)
{
    if (f->err != 0) return 1;
    if (n > f->size - f->pos) return Bad(f, MCFG_ERR_FORMAT, "The server sent too many bytes.");
    while (n > 0)
    {
        unsigned long k;
        if (!f->in_box)
        {
            unsigned long sz;
            f->hb[f->hlen++] = *d++;
            n--;
            f->pos++;
            if (f->hlen < f->hneed) continue;
            sz = R32(f->hb);
            if (sz == 1 && f->hneed == 8) { f->hneed = 16; continue; }
            f->box_at = f->pos - (unsigned long)f->hlen;
            if (f->hneed == 16)
            {
                if (R32(f->hb + 8) != 0) return Bad(f, MCFG_ERR_FORMAT, "The film is larger than 2 GB.");
                sz = R32(f->hb + 12);
            }
            else if (sz == 0) sz = f->size - f->box_at;
            if (sz < (unsigned long)f->hneed || sz > f->size - f->box_at)
                return Bad(f, MCFG_ERR_FORMAT, "This is not the MP4 file the site described.");
            f->remain = sz - (unsigned long)f->hneed;
            if (Is(f->hb + 4, "moov") || Is(f->hb + 4, "moof"))
            {
                if (f->hneed != 8 || sz > MCFG_CAP_MAX)
                    return Bad(f, MCFG_ERR_FORMAT, "A header in this film is too large.");
                f->cap = (unsigned char *)f->alloc((long)sz);
                if (f->cap == NULL)
                    return Bad(f, MCFG_ERR_NOMEM, "Not enough memory for this film's tables.");
                memcpy(f->cap, f->hb, 8);
                f->cap_len = 8;
                f->cap_size = sz;
            }
            f->hlen = 0;
            f->hneed = 8;
            f->in_box = 1;
        }
        else
        {
            k = n < f->remain ? n : f->remain;
            if (f->cap != NULL)
            {
                memcpy(f->cap + f->cap_len, d, (size_t)k);
                f->cap_len += k;
            }
            d += k;
            n -= k;
            f->pos += k;
            f->remain -= k;
        }
        if (f->in_box && f->remain == 0)
        {
            f->in_box = 0;
            if (f->cap != NULL
                && (Is(f->cap + 4, "moov") ? TakeMoov(f) : TakeMoof(f))) return 1;
        }
    }
    return 0;
}

int mc_frag_finish(McFrag *f)
{
    if (f->err != 0) return 1;
    if (f->pos != f->size || f->in_box || f->hlen != 0)
        return Bad(f, MCFG_ERR_FORMAT, "The download ended in the middle of the file.");
    if (f->moov == NULL) return Bad(f, MCFG_ERR_FORMAT, "The file has no header.");
    if (f->nsamples == 0 || f->dur == 0)
        return Bad(f, MCFG_ERR_FORMAT, "The file has no pictures or sound in fragments.");
    return 0;
}

/* ---------------- the new moov ---------------- */

typedef struct { unsigned char *p; unsigned long n; } Out;   /* p NULL = count */

static void W32(Out *o, unsigned long v)
{
    if (o->p != NULL)
    {
        o->p[o->n] = (unsigned char)((v >> 24) & 0xFF);
        o->p[o->n + 1] = (unsigned char)((v >> 16) & 0xFF);
        o->p[o->n + 2] = (unsigned char)((v >> 8) & 0xFF);
        o->p[o->n + 3] = (unsigned char)(v & 0xFF);
    }
    o->n += 4;
}

static void WB(Out *o, const void *s, unsigned long n)
{
    if (o->p != NULL && n != 0) memcpy(o->p + o->n, s, (size_t)n);
    o->n += n;
}

static unsigned long Open(Out *o, const char *t)
{
    unsigned long at = o->n;
    W32(o, 0);
    WB(o, t, 4);
    return at;
}

static void Shut(Out *o, unsigned long at)
{
    unsigned long end = o->n;
    if (o->p == NULL) return;
    o->n = at;
    W32(o, end - at);
    o->n = end;
}

static void WList(Out *o, const McfgList *l)
{
    const McfgBlk *b;
    long i;
    for (b = l->head; b != NULL; b = b->next)
        for (i = 0; i < b->used; i++) W32(o, b->v[i]);
}

static void WMatrix(Out *o)
{
    W32(o, 0x10000UL); W32(o, 0); W32(o, 0);
    W32(o, 0); W32(o, 0x10000UL); W32(o, 0);
    W32(o, 0); W32(o, 0); W32(o, 0x40000000UL);
}

/* media units -> movie units, rounded up; ts <= MCFG_MAX_TS keeps every
   product inside 32 bits */
static unsigned long ToMovie(unsigned long d, unsigned long ts)
{
    return d / ts * MCFG_MOVIE_TS + (d % ts * MCFG_MOVIE_TS + ts - 1UL) / ts;
}

typedef struct
{
    const McFrag  *f;
    unsigned long  hdlr, hdlrN, xmhd, xmhdN, stsd, stsdN;    /* whole boxes */
    unsigned long  ts, lang, w, h, start, dur, mdur;
    unsigned long  lead;           /* movie units before this track starts  */
    int            video;
} Trk;

static int FindTrk(const McFrag *f, int video, Trk *t)
{
    const unsigned char *b = f->moov;
    unsigned long tr, trn, md, mdn, mi, min, st, stn, x, n;
    memset(t, 0, sizeof *t);
    t->f = f;
    t->video = video;
    if (!Child(b, 8, f->moov_len, "trak", &tr, &trn)) return -1;
    if (!Child(b, tr, tr + trn, "tkhd", &x, &n) || n < 84) return -1;
    t->w = R32(b + x + n - 8);
    t->h = R32(b + x + n - 4);
    if (!Child(b, tr, tr + trn, "mdia", &md, &mdn)) return -1;
    if (!Child(b, md, md + mdn, "mdhd", &x, &n) || n < 24) return -1;
    if (b[x] == 1)
    {
        if (n < 36) return -1;
        t->ts = R32(b + x + 20);
        t->lang = R32(b + x + 32);
    }
    else
    {
        t->ts = R32(b + x + 12);
        t->lang = R32(b + x + 20);
    }
    if (t->ts == 0 || t->ts > MCFG_MAX_TS) return -1;
    if (!Child(b, md, md + mdn, "hdlr", &x, &n) || n < 20
        || !Is(b + x + 8, video ? "vide" : "soun")) return -1;
    t->hdlr = x - 8;
    t->hdlrN = n + 8;
    if (!Child(b, md, md + mdn, "minf", &mi, &min)) return -1;
    if (!Child(b, mi, mi + min, video ? "vmhd" : "smhd", &x, &n)) return -1;
    t->xmhd = x - 8;
    t->xmhdN = n + 8;
    if (!Child(b, mi, mi + min, "stbl", &st, &stn)
        || !Child(b, st, st + stn, "stsd", &x, &n) || n < 16) return -1;
    t->stsd = x - 8;
    t->stsdN = n + 8;
    /* the edit list: only where the first shown picture starts */
    if (Child(b, tr, tr + trn, "edts", &x, &n) && Child(b, x, x + n, "elst", &st, &stn)
        && stn >= 20 && b[st] == 0 && R32(b + st + 4) == 1)
    {
        long mt = S32(R32(b + st + 12));
        if (mt > 0) t->start = (unsigned long)mt;
    }
    if (f->any_cts)
    {
        if (f->min_cts < 0) t->start += (unsigned long)(-(f->min_cts + 1)) + 1UL;
    }
    if (t->start >= f->dur) return -1;
    /* with reordering the last picture ends 'start' after the decode time */
    t->dur = f->any_cts ? f->dur : f->dur - t->start;
    t->mdur = ToMovie(t->dur, t->ts);
    return 0;
}

static void WTrak(Out *o, const Trk *t, unsigned long id)
{
    const McFrag *f = t->f;
    const unsigned char *b = f->moov;
    const McfgBlk *k;
    unsigned long tr, md, mi, st, at, cnt, no, prev;
    long i;

    tr = Open(o, "trak");
    at = Open(o, "tkhd");
    W32(o, 7UL); W32(o, 0); W32(o, 0); W32(o, id); W32(o, 0); W32(o, t->lead + t->mdur);
    W32(o, 0); W32(o, 0); W32(o, 0); W32(o, t->video ? 0UL : 0x01000000UL);
    WMatrix(o);
    W32(o, t->w); W32(o, t->h);
    Shut(o, at);
    if (t->start != 0 || t->lead != 0)
    {
        unsigned long el;
        at = Open(o, "edts");
        el = Open(o, "elst");
        W32(o, 0); W32(o, t->lead != 0 ? 2UL : 1UL);
        if (t->lead != 0) { W32(o, t->lead); W32(o, 0xFFFFFFFFUL); W32(o, 0x10000UL); }
        W32(o, t->mdur); W32(o, t->start); W32(o, 0x10000UL);
        Shut(o, el);
        Shut(o, at);
    }
    md = Open(o, "mdia");
    at = Open(o, "mdhd");
    W32(o, 0); W32(o, 0); W32(o, 0); W32(o, t->ts); W32(o, f->dur); W32(o, t->lang);
    Shut(o, at);
    WB(o, b + t->hdlr, t->hdlrN);
    mi = Open(o, "minf");
    WB(o, b + t->xmhd, t->xmhdN);
    at = Open(o, "dinf");
    W32(o, 28UL); WB(o, "dref", 4); W32(o, 0); W32(o, 1UL);
    W32(o, 12UL); WB(o, "url ", 4); W32(o, 1UL);
    Shut(o, at);
    st = Open(o, "stbl");
    WB(o, b + t->stsd, t->stsdN);
    at = Open(o, "stts");
    W32(o, 0); W32(o, f->stts.count / 2UL);
    WList(o, &f->stts);
    Shut(o, at);
    if (f->any_cts)
    {
        unsigned long sh = f->min_cts < 0 ? (unsigned long)(-(f->min_cts + 1)) + 1UL : 0UL;
        at = Open(o, "ctts");
        W32(o, 0); W32(o, f->ctts.count / 2UL);
        for (k = f->ctts.head; k != NULL; k = k->next)
            for (i = 0; i + 1 < k->used; i += 2)
            {
                W32(o, k->v[i]);
                W32(o, k->v[i + 1] + sh);
            }
        Shut(o, at);
    }
    if (!f->all_sync)
    {
        at = Open(o, "stss");
        W32(o, 0); W32(o, f->sync.count);
        WList(o, &f->sync);
        Shut(o, at);
    }
    at = Open(o, "stsz");
    W32(o, 0); W32(o, 0); W32(o, f->nsamples);
    WList(o, &f->sizes);
    Shut(o, at);
    /* stsc: a new entry whenever the samples per chunk change */
    at = Open(o, "stsc");
    W32(o, 0);
    cnt = 0;
    prev = 0;
    for (k = f->chunks.head; k != NULL; k = k->next)
        for (i = 0; i + 1 < k->used; i += 2)
            if (k->v[i + 1] != prev) { cnt++; prev = k->v[i + 1]; }
    W32(o, cnt);
    prev = 0;
    no = 0;
    for (k = f->chunks.head; k != NULL; k = k->next)
        for (i = 0; i + 1 < k->used; i += 2)
        {
            no++;
            if (k->v[i + 1] != prev)
            {
                prev = k->v[i + 1];
                W32(o, no); W32(o, prev); W32(o, 1UL);
            }
        }
    Shut(o, at);
    at = Open(o, "stco");
    W32(o, 0); W32(o, no);
    for (k = f->chunks.head; k != NULL; k = k->next)
        for (i = 0; i + 1 < k->used; i += 2) W32(o, k->v[i]);
    Shut(o, at);
    Shut(o, st);
    Shut(o, mi);
    Shut(o, md);
    Shut(o, tr);
}

unsigned char *mc_frag_moov(const McFrag *v, const McFrag *a, long *outLen,
                            const char **msg)
{
    Trk  tv, ta;
    Out  o;
    int  pass;
    unsigned long len = 0;

    *outLen = 0;
    *msg = "This film's header is not one Media Center knows.";
    if (v->err != 0 || v->moov == NULL || FindTrk(v, 1, &tv) != 0) return NULL;
    memset(&ta, 0, sizeof ta);
    if (a != NULL && (a->err != 0 || a->moov == NULL || FindTrk(a, 0, &ta) != 0)) return NULL;
    if (a != NULL)
    {   /* fragments that do not count from 0 (a trimmed film): only the
           difference between picture and sound matters */
        unsigned long lv = ToMovie(v->t0, tv.ts), la = ToMovie(a->t0, ta.ts);
        if (lv > la) tv.lead = lv - la; else ta.lead = la - lv;
        if (tv.lead > MCFG_MAX_LEAD || ta.lead > MCFG_MAX_LEAD) return NULL;
    }
    o.p = NULL;
    for (pass = 0; pass < 2; pass++)
    {
        unsigned long at, mv;
        o.n = 0;
        at = Open(&o, "moov");
        mv = Open(&o, "mvhd");
        W32(&o, 0); W32(&o, 0); W32(&o, 0); W32(&o, MCFG_MOVIE_TS);
        W32(&o, tv.lead + tv.mdur > ta.lead + ta.mdur ? tv.lead + tv.mdur : ta.lead + ta.mdur);
        W32(&o, 0x10000UL); W32(&o, 0x01000000UL); W32(&o, 0); W32(&o, 0);
        WMatrix(&o);
        W32(&o, 0); W32(&o, 0); W32(&o, 0); W32(&o, 0); W32(&o, 0); W32(&o, 0);
        W32(&o, a != NULL ? 3UL : 2UL);
        Shut(&o, mv);
        WTrak(&o, &tv, 1UL);
        if (a != NULL) WTrak(&o, &ta, 2UL);
        Shut(&o, at);
        if (pass == 0)
        {
            len = o.n;
            o.p = (unsigned char *)v->alloc((long)len);
            if (o.p == NULL)
            {
                *msg = "Not enough memory for this film's tables.";
                return NULL;
            }
        }
    }
    *msg = "";
    *outLen = (long)len;
    return o.p;
}
