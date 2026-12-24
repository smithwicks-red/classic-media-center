/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_frag.h -- (0.9.1) fragmented MP4 -> one ordinary two-track moov.

    YouTube's separate picture and sound files are FRAGMENTED MP4: a small
    'moov' with empty tables, then 'moof' + 'mdat' pairs. QuickTime 6
    cannot open those. This module reads such a file AS IT ARRIVES (any
    split, sequential, nothing is kept but the tables) and afterwards
    writes a plain MP4 'moov' whose chunk offsets point at the same,
    untouched media bytes. mc_fetch.c stores both files one after the
    other inside ONE 'mdat' box and appends that moov (after the usual
    QuickTime rewrite and B-frame retiming of H264Stream.c/AVCReorder.c).

    Strict C89, portable: no Mac headers, no malloc, no 64-bit types, no
    host-endian assumptions. Memory comes from the two callbacks. Input is
    from the network, so every length is checked before it is used.
*/
#ifndef MC_FRAG_H
#define MC_FRAG_H

#define MCFG_OK          0
#define MCFG_ERR_FORMAT  1
#define MCFG_ERR_NOMEM   2

typedef void *(*McfgAlloc)(long n);
typedef void  (*McfgFree)(void *p);

#define MCFG_BLKN 4092             /* one block = 16 KB of 32-bit values; even */
typedef struct McfgBlk
{
    struct McfgBlk *next;
    long            used;
    unsigned long   v[MCFG_BLKN];
} McfgBlk;

typedef struct McfgList
{
    McfgBlk      *head, *tail;
    unsigned long count;
} McfgList;

typedef struct McFrag
{
    McfgAlloc      alloc;
    McfgFree       release;
    unsigned long  base;           /* where byte 0 of this stream is stored */
    unsigned long  size;           /* the stream's exact size               */
    unsigned long  pos;            /* bytes taken so far                    */
    /* box reader */
    unsigned char  hb[16];
    int            hlen, hneed, in_box;
    unsigned long  remain, box_at;
    unsigned char *cap;            /* moov or moof being collected          */
    unsigned long  cap_len, cap_size;
    /* from the moov */
    unsigned char *moov;
    unsigned long  moov_len;
    unsigned long  track_id, def_dur, def_size, def_flags;
    /* the tables */
    McfgList       sizes;          /* one per sample                        */
    McfgList       stts;           /* pairs: count, delta                   */
    McfgList       ctts;           /* pairs: count, offset (signed)         */
    McfgList       sync;           /* 1-based numbers of the key samples    */
    McfgList       chunks;         /* pairs: offset (final file), samples   */
    unsigned long  nsamples, dur;  /* dur in media units                    */
    unsigned long  t0;             /* decode time of the first fragment     */
    int            have_t0;
    long           min_cts;
    int            any_cts;
    int            all_sync;
    int            err;
    const char    *msg;
} McFrag;

void mc_frag_init(McFrag *f, McfgAlloc a, McfgFree r, unsigned long base,
                  unsigned long size);
void mc_frag_free(McFrag *f);
/* the next n bytes. 0 = go on, else f->err / f->msg */
int  mc_frag_feed(McFrag *f, const unsigned char *d, unsigned long n);
/* every byte has arrived: 0 = complete and usable, else f->err / f->msg */
int  mc_frag_finish(McFrag *f);
/* the ordinary moov for video + audio (audio may be NULL). Block from
   v->alloc, *outLen its size; NULL: *msg says why */
unsigned char *mc_frag_moov(const McFrag *v, const McFrag *a, long *outLen,
                            const char **msg);

#endif
