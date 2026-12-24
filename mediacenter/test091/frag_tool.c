/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository. */
/* (0.9.1) HOST TEST ONLY. mc_frag.c on real files.
     frag_tool join V.mp4 A.mp4|- OUT.mp4 SEED   random splits; mdat(V+A)+moov
     frag_tool fuzz V.mp4 ROUNDS SEED            damaged copies: must fail or
                                                 pass, never crash or leak
     frag_tool oom  V.mp4                        every allocation fails once */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mc_frag.h"

static long gLive, gFailAt = -1, gCount;
static void *Al(long n)
{
    if (gFailAt >= 0 && gCount++ == gFailAt) return NULL;
    gLive++;
    return malloc((size_t)n);
}
static void Fr(void *p) { gLive--; free(p); }

static unsigned char *Load(const char *n, long *len)
{
    FILE *f = fopen(n, "rb");
    unsigned char *b;
    if (f == NULL) { perror(n); exit(2); }
    fseek(f, 0, SEEK_END); *len = ftell(f); rewind(f);
    b = (unsigned char *)malloc((size_t)*len + 1);
    if (fread(b, 1, (size_t)*len, f) != (size_t)*len) exit(2);
    fclose(f);
    return b;
}

static int Feed(McFrag *f, const unsigned char *b, long n, int split)
{
    long at = 0;
    while (at < n)
    {
        long k = split ? 1 + rand() % (rand() % 4 ? 40 : 9000) : n;
        if (k > n - at) k = n - at;
        if (mc_frag_feed(f, b + at, (unsigned long)k)) return 1;
        at += k;
    }
    return mc_frag_finish(f);
}

static void B4(FILE *o, unsigned long v)
{
    fputc((int)(v >> 24) & 255, o); fputc((int)(v >> 16) & 255, o);
    fputc((int)(v >> 8) & 255, o); fputc((int)v & 255, o);
}

int main(int ac, char **av)
{
    McFrag v, a;
    long   vn, an = 0, out, i;
    unsigned char *vb, *ab = NULL, *m;
    const char *msg = "";
    if (ac < 3) return 2;
    vb = Load(av[2], &vn);
    if (strcmp(av[1], "join") == 0)
    {
        FILE *o;
        srand((unsigned)atoi(av[5]));
        if (strcmp(av[3], "-") != 0) ab = Load(av[3], &an);
        mc_frag_init(&v, Al, Fr, 8UL, (unsigned long)vn);
        mc_frag_init(&a, Al, Fr, 8UL + (unsigned long)vn, (unsigned long)an);
        if (Feed(&v, vb, vn, 1) || (ab && Feed(&a, ab, an, 1)))
        { printf("refused: %s\n", v.err ? v.msg : a.msg); mc_frag_free(&v); mc_frag_free(&a); return 1; }
        m = mc_frag_moov(&v, ab ? &a : NULL, &out, &msg);
        if (m == NULL) { printf("no moov: %s\n", msg); return 1; }
        o = fopen(av[4], "wb");
        B4(o, 8UL + (unsigned long)(vn + an)); fwrite("mdat", 1, 4, o);
        fwrite(vb, 1, (size_t)vn, o);
        if (ab) fwrite(ab, 1, (size_t)an, o);
        fwrite(m, 1, (size_t)out, o);
        fclose(o);
        printf("samples v=%lu a=%lu moov=%ld\n", v.nsamples, a.nsamples, out);
        Fr(m);
        mc_frag_free(&v); mc_frag_free(&a);
        free(vb); free(ab);
        if (gLive) { printf("LEAK %ld\n", gLive); return 1; }
        return 0;
    }
    if (strcmp(av[1], "fuzz") == 0)
    {
        long r, rounds = atol(av[3]), okc = 0;
        unsigned char *c = (unsigned char *)malloc((size_t)vn);
        srand((unsigned)atoi(av[4]));
        for (r = 0; r < rounds; r++)
        {
            long n = vn, hits = 1 + rand() % 6;
            memcpy(c, vb, (size_t)vn);
            for (i = 0; i < hits; i++)
            {   /* aim at the boxes: 'moof' fragments and the moov */
                long p = rand() % vn, q;
                for (q = p; q + 4 < vn && memcmp(c + q, rand() % 2 ? "moof" : "moov", 4); q++) {}
                p = q + 4 < vn ? q - 4 + rand() % 240 : rand() % 700;
                if (p < 0 || p >= vn) continue;
                switch (rand() % 4)
                {
                case 0: c[p] ^= (unsigned char)(1 << (rand() % 8)); break;
                case 1: c[p] = (unsigned char)rand(); break;
                case 2: c[p] = 0xFF; break;
                default: c[p] = 0; break;
                }
            }
            if (rand() % 8 == 0) n = rand() % vn;
            mc_frag_init(&v, Al, Fr, 8UL, (unsigned long)n);
            if (Feed(&v, c, n, r % 16 == 0) == 0)
            {
                m = mc_frag_moov(&v, NULL, &out, &msg);
                if (m != NULL) { okc++; Fr(m); }
            }
            mc_frag_free(&v);
            if (gLive) { printf("LEAK round %ld\n", r); return 1; }
        }
        free(c); free(vb);
        printf("fuzz: %ld rounds, %ld still usable, no crash, no leak\n", rounds, okc);
        return 0;
    }
    for (i = 0; i < 100000L; i++)
    {
        int bad;
        gFailAt = i; gCount = 0;
        mc_frag_init(&v, Al, Fr, 8UL, (unsigned long)vn);
        bad = Feed(&v, vb, vn, 0);
        m = bad ? NULL : mc_frag_moov(&v, NULL, &out, &msg);
        if (m != NULL) Fr(m);
        mc_frag_free(&v);
        if (gLive) { printf("LEAK oom %ld\n", i); return 1; }
        if (m != NULL) break;
        if (bad && v.err != MCFG_ERR_NOMEM) { printf("oom %ld: wrong error\n", i); return 1; }
    }
    free(vb);
    printf("oom: %ld allocations failed one by one, all clean\n", i);
    return 0;
}
