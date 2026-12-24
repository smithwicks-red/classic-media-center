/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_provider.c -- (0.7a) the source-provider registry (mc_provider.h).
    Strict C89, portable, no Toolbox calls, no malloc.
*/
#include <string.h>
#include "mc_provider.h"

static const McProvider *gProv[MCP_MAX] = { &mc_prov_archive };
static int gProvN = 1;
static int gProvCur = 0;

static int LowerC(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

static int EqI(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (LowerC((unsigned char)*a) != LowerC((unsigned char)*b)) return 0;
        a++;
        b++;
    }
    return *a == 0 && *b == 0;
}

int mcp_register(const McProvider *p)
{
    int i;
    if (p == NULL || p->key == NULL) return -2;
    for (i = 0; i < gProvN; i++)
        if (gProv[i] == p || gProv[i]->id == p->id || EqI(gProv[i]->key, p->key))
            return -2;
    if (gProvN >= MCP_MAX) return -1;
    gProv[gProvN] = p;
    return gProvN++;
}

int mcp_count(void)
{
    return gProvN;
}

const McProvider *mcp_at(int i)
{
    return (i >= 0 && i < gProvN) ? gProv[i] : NULL;
}

const McProvider *mcp_by_id(int id)
{
    int i;
    for (i = 0; i < gProvN; i++)
        if (gProv[i]->id == id) return gProv[i];
    return NULL;
}

const McProvider *mcp_find(const char *key)
{
    int i;
    if (key == NULL) return NULL;
    for (i = 0; i < gProvN; i++)
        if (EqI(gProv[i]->key, key)) return gProv[i];
    return NULL;
}

const McProvider *mcp_current(void)
{
    return gProv[gProvCur];
}

int mcp_select(const char *key)
{
    int i;
    if (key == NULL) return -1;
    for (i = 0; i < gProvN; i++)
        if (EqI(gProv[i]->key, key)) { gProvCur = i; return 0; }
    return -1;
}

int mcp_host_allowed(const char *host)
{
    int i;
    if (host == NULL) return 0;
    for (i = 0; i < gProvN; i++)
        if (gProv[i]->allow_host != NULL && gProv[i]->allow_host(host))
            return 1;
    return 0;
}

/* (M70-F4) the first provider with an opinion decides; none = follow */
int mcp_redirect_allowed(const char *from, const char *to, int tls)
{
    int i, v;
    if (from == NULL || to == NULL) return 0;
    for (i = 0; i < gProvN; i++)
        if (gProv[i]->redirect_ok != NULL)
        {
            v = gProv[i]->redirect_ok(from, to, tls);
            if (v >= 0) return v;
        }
    return 1;
}

void mcp_pref_line(char *out, long outMax)
{
    const char *k = mcp_current()->key;
    if (outMax <= 0) return;
    out[0] = 0;
    if ((long)(strlen(k) + 8) > outMax) return;
    strcpy(out, "source=");
    strcat(out, k);
}

int mcp_pref_parse(const char *line)
{
    char k[32];
    int  n = 0;
    if (line == NULL || strncmp(line, "source=", 7) != 0) return -1;
    line += 7;
    while (*line && *line != '\015' && *line != '\012' && *line != ' '
           && n < (int)sizeof(k) - 1)
        k[n++] = *line++;
    k[n] = 0;
    return mcp_select(k);
}

const char *mcp_media_ua(const McProvider *p)
{
    return (p != NULL && p->media_ua != NULL) ? p->media_ua() : NULL;
}

void mcp_item_begin(const McProvider *p, McMeta *m, char *pool,
                    long poolMax)
{
    p->item_begin(m);
    m->prov = p->id;
    m->upool = pool;
    m->upoolMax = pool != NULL ? poolMax : 0;
    m->upoolLen = 0;
}

long mcp_pool_add(McMeta *m, const char *s)
{
    long n = (long)strlen(s), at;
    if (n == 0 || m->upool == NULL) return 0;
    at = m->upoolLen == 0 ? 1 : m->upoolLen;   /* offset 0 = "none" */
    if (at + n + 1 > m->upoolMax) return 0;
    memcpy(m->upool + at, s, (size_t)(n + 1));
    m->upoolLen = at + n + 1;
    return at;
}

const char *mcp_pool_get(const McMeta *m, long uoff)
{
    if (m->upool == NULL || uoff <= 0 || uoff >= m->upoolLen) return "";
    return m->upool + uoff;
}

/* (0.7c) refusal text and stale flag (see mc_provider.h) */
static char gRefusal[160];
static int  gStale;

static long gRetry;
static int  gAgain;                          /* (0.9.1) */

void mcp_set_refusal_retry(long secs) { gRetry = secs; }
long mcp_refusal_retry(void) { return gRetry; }
void mcp_set_refusal_again(void) { gAgain = 1; }
int  mcp_refusal_again(void) { return gAgain; }

void mcp_set_refusal(const char *msg)
{
    long n = (long)strlen(msg);
    gRetry = 0;
    gAgain = 0;
    if (n > (long)sizeof gRefusal - 1) n = (long)sizeof gRefusal - 1;
    memcpy(gRefusal, msg, (size_t)n);
    gRefusal[n] = 0;
}

const char *mcp_refusal(void)
{
    return gRefusal[0] ? gRefusal : "The site refused this video.";
}

void mcp_mark_stale(void)
{
    gStale = 1;
}

int mcp_take_stale(void)
{
    int s = gStale;
    gStale = 0;
    return s;
}

/* (M70-F3 build fix) shared by mc_fetch.c and mc_stream.c */
const char *mcf_media_ua = 0;

/* ---------------- (0.7d) sub-sources ---------------- */

int mcp_sub_count(const McProvider *p)
{
    return (p != NULL && p->sub != NULL) ? p->sub->count() : 0;
}

const char *mcp_sub_name(const McProvider *p, int i)
{
    const char *s;
    if (p == NULL || p->sub == NULL) return "";
    s = p->sub->name(i);
    return s != NULL ? s : "";
}

const char *mcp_sub_key(const McProvider *p, int i)
{
    const char *s;
    if (p == NULL || p->sub == NULL) return "";
    s = p->sub->key(i);
    return s != NULL ? s : "";
}

int mcp_sub_select(const McProvider *p, int i)
{
    if (p == NULL || p->sub == NULL) return -1;
    return p->sub->select(i);
}

int mcp_sub_current(const McProvider *p)
{
    return (p != NULL && p->sub != NULL) ? p->sub->current() : 0;
}

int mcp_sub_select_key(const McProvider *p, const char *key)
{
    int i, n = mcp_sub_count(p);
    if (key == NULL || key[0] == 0) return -1;
    for (i = 0; i < n; i++)
        if (EqI(mcp_sub_key(p, i), key)) return mcp_sub_select(p, i);
    return -1;
}

void mcp_sub_pref_line(char *out, long outMax)
{
    const McProvider *p = mcp_find("collections");   /* (F5) always, not only when current */
    const char *k;
    if (outMax <= 0) return;
    out[0] = 0;
    if (p == NULL || mcp_sub_count(p) < 1) return;
    k = mcp_sub_key(p, mcp_sub_current(p));
    if ((long)(strlen(k) + 5) > outMax) return;
    strcpy(out, "sub=");
    strcat(out, k);
}

int mcp_sub_pref_parse(const char *line)
{
    char k[96];
    int  n = 0;
    if (line == NULL || strncmp(line, "sub=", 4) != 0) return -1;
    line += 4;
    while (*line && *line != '\015' && *line != '\012' && *line != ' '
           && n < (int)sizeof(k) - 1)
        k[n++] = *line++;
    k[n] = 0;
    return mcp_sub_select_key(mcp_find("collections"), k);   /* (F5) */
}

/* (0.7) the prefs file's text */
void mcp_prefs_text(char *out, long outMax)
{
    char a[64], b[112];
    if (outMax <= 0) return;
    out[0] = 0;
    mcp_pref_line(a, (long)sizeof a);
    mcp_sub_pref_line(b, (long)sizeof b);
    if ((long)(strlen(a) + strlen(b) + 3) > outMax) return;
    if (a[0]) { strcat(out, a); strcat(out, "\015"); }
    if (b[0]) { strcat(out, b); strcat(out, "\015"); }
}

static const char *pref_find(const char *text, const char *lead)
{
    const char *p = text;
    size_t n = strlen(lead);
    while (p != NULL && *p)
    {
        if (strncmp(p, lead, n) == 0) return p;
        while (*p && *p != '\015' && *p != '\012') p++;
        while (*p == '\015' || *p == '\012') p++;
    }
    return NULL;
}

int mcp_prefs_apply(const char *text)
{
    const char *s, *u;
    int r = -1;
    if (text == NULL) return -1;
    s = pref_find(text, "source=");
    if (s != NULL && mcp_pref_parse(s) == 0) r = 0;
    u = pref_find(text, "sub=");
    if (u != NULL) (void)mcp_sub_pref_parse(u);
    return r;
}
