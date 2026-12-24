/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_prov_iac.c -- (0.7d) provider "collections": Archive Collections.

    Strict C89, portable, no malloc. archive.org again, for RETRO browsing:
    the user first picks one of a short list of Internet Archive
    collections (the SUB-SOURCE, McSubSource in mc_provider.h: a second
    pop-up in the UI, the hook line "collection <id>"), then searches
    inside it. Everything but the search request is provider 1's code,
    unchanged: advancedsearch JSON (mc_search_*), /metadata JSON
    (mc_meta_*), ranked candidates, the /download URL attempts, the G3
    lighter-file rule, allow_host (mc_prov_archive's).

    search = archive.org advancedsearch with
        collection:"<id>" AND title:(<words>) AND mediatype:movies
    (MCP_F_SCOPES: no title has all words -> every field, as provider 1).
    NO words = browse the collection: collection:"<id>" AND
    mediatype:movies, sorted by downloads (most downloaded first; the
    advancedsearch sort of provider 1, also used to browse).

    The pick list is a static table, or the text file "Media Center
    Collections" beside the app (MediaCenter.c reads it and calls
    mc_iac_cfg_text): one entry per line "id|Display name"; blank lines
    and lines starting with # are ignored; ids are archive.org collection
    identifiers (letters digits _ . -, <= 60 chars); at most MCIAC_MAX
    entries; a file with no usable line leaves the built-in table.
*/
#include <string.h>
#include <stdio.h>
#include "mc_provider.h"

#define MCIAC_MAX   16
#define MCIAC_IDMAX 64
#define MCIAC_NMAX  48

typedef struct { const char *id, *name; } IacDef;

/* all nine ids were confirmed against archive.org's advancedsearch on the
   real VM (M70-Y3B: each answers numFound > 0 and docs[].identifier/title) */
static const IacDef kDefault[] =
{
    { "computerchronicles",       "The Computer Chronicles" },
    { "vintagecomputerfederation", "Vintage Computer Federation talks" },
    { "computersandtechvideos",   "Computers and Technology videos" },   
    { "prelinger",                "Prelinger Archives" },
    { "classic_tv",               "Classic TV" },
    { "classic_cartoons",         "Classic Cartoons" },
    { "feature_films",            "Feature Films" },
    { "newsandpublicaffairs",     "News and Public Affairs" },
    { "opensource_movies",        "Community Video" }
};
#define N_DEFAULT ((int)(sizeof kDefault / sizeof kDefault[0]))

static char gId[MCIAC_MAX][MCIAC_IDMAX];
static char gName[MCIAC_MAX][MCIAC_NMAX];
static int  gN = -1;            /* -1 = not initialised */
static int  gCur = 0;

static void Cpy(char *d, const char *s, long cap)
{
    long n = (long)strlen(s);
    if (n > cap - 1) n = cap - 1;
    memcpy(d, s, (size_t)n);
    d[n] = 0;
}

void mc_iac_cfg_reset(void)
{
    int i;
    for (i = 0; i < N_DEFAULT && i < MCIAC_MAX; i++)
    {
        Cpy(gId[i], kDefault[i].id, MCIAC_IDMAX);
        Cpy(gName[i], kDefault[i].name, MCIAC_NMAX);
    }
    gN = i;
    gCur = 0;
}

static void Init(void)
{
    if (gN < 0) mc_iac_cfg_reset();
}

static int IdChar(int c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
           || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
}

/* a whole file's text (CR, LF or CRLF lines): entries now in use */
int mc_iac_cfg_text(const char *text, long n)
{
    static char id[MCIAC_MAX][MCIAC_IDMAX], nm[MCIAC_MAX][MCIAC_NMAX];
    int  cnt = 0, i;
    long p = 0;
    Init();
    if (text == NULL) return gN;
    while (p < n && text[p] != 0 && cnt < MCIAC_MAX)
    {
        long b = p, e, k;
        char ln[MCIAC_IDMAX + MCIAC_NMAX + 8];
        long idn;
        while (p < n && text[p] != 0 && text[p] != '\r' && text[p] != '\n') p++;
        e = p;
        while (p < n && (text[p] == '\r' || text[p] == '\n')) p++;
        while (b < e && (text[b] == ' ' || text[b] == '\t')) b++;
        if (b >= e || text[b] == '#') continue;
        k = e - b;
        if (k > (long)sizeof ln - 1) k = (long)sizeof ln - 1;
        memcpy(ln, text + b, (size_t)k);
        ln[k] = 0;
        for (idn = 0; ln[idn] && ln[idn] != '|' && ln[idn] != ' '
                      && ln[idn] != '\t'; idn++)
            if (!IdChar((unsigned char)ln[idn])) { idn = -1; break; }
        if (idn <= 0 || idn >= 61) continue;
        {
            const char *d = ln + idn;
            while (*d == ' ' || *d == '\t') d++;
            if (*d != 0 && *d != '|') continue;       /* "id junk" */
            if (*d == '|') d++;
            while (*d == ' ' || *d == '\t') d++;
            memcpy(id[cnt], ln, (size_t)idn);
            id[cnt][idn] = 0;
            {   /* drop trailing blanks of the name */
                long m = (long)strlen(d);
                while (m > 0 && (d[m - 1] == ' ' || d[m - 1] == '\t')) m--;
                if (m > MCIAC_NMAX - 1) m = MCIAC_NMAX - 1;
                memcpy(nm[cnt], d, (size_t)m);
                nm[cnt][m] = 0;
            }
            for (i = 0; nm[cnt][i]; i++)              /* printable ASCII */
                if ((unsigned char)nm[cnt][i] < 0x20 || (unsigned char)nm[cnt][i] > 0x7E)
                    nm[cnt][i] = '?';
            if (nm[cnt][0] == 0) Cpy(nm[cnt], id[cnt], MCIAC_NMAX);
            if (nm[cnt][0] == '-')             /* (F5) a leading '-' is a divider to the MDEF */
            {
                long m = (long)strlen(nm[cnt]);
                if (m > MCIAC_NMAX - 2) m = MCIAC_NMAX - 2;
                memmove(nm[cnt] + 1, nm[cnt], (size_t)m);
                nm[cnt][0] = ' ';
                nm[cnt][m + 1] = 0;
            }
            for (i = 0; i < cnt; i++)
                if (strcmp(id[i], id[cnt]) == 0) break;
            if (i < cnt) continue;                    /* duplicate id */
            cnt++;
        }
    }
    if (cnt > 0)
    {
        for (i = 0; i < cnt; i++)
        {
            Cpy(gId[i], id[i], MCIAC_IDMAX);
            Cpy(gName[i], nm[i], MCIAC_NMAX);
        }
        gN = cnt;
        gCur = 0;
    }
    return gN;
}

/* ---------------- the sub-source API ---------------- */

static int Sub_Count(void) { Init(); return gN; }
static const char *Sub_Name(int i) { Init(); return (i >= 0 && i < gN) ? gName[i] : ""; }
static const char *Sub_Key(int i) { Init(); return (i >= 0 && i < gN) ? gId[i] : ""; }
static int Sub_Select(int i)
{
    Init();
    if (i < 0 || i >= gN) return -1;
    gCur = i;
    return 0;
}
static int Sub_Current(void) { Init(); return gCur; }

static const McSubSource kSub = { Sub_Count, Sub_Name, Sub_Key, Sub_Select, Sub_Current };

/* ---------------- requests ---------------- */

static int IAC_SearchReq(const McProvider *p, const char *terms, int scope,
                         int page, McReq *r)
{
    char body[700], q[800], enc[1400];
    int  rc;
    (void)p;
    Init();
    r->canned = NULL;
    r->cannedLen = 0;
    r->headers = NULL;
    rc = mc_search_query(terms, scope, body, (long)sizeof body);
    if (rc == -2) return -2;
    if (rc == -1)                      /* no words: browse the collection */
        sprintf(q, "collection:\"%s\" AND mediatype:movies", gId[gCur]);
    else
        sprintf(q, "collection:\"%s\" AND %s", gId[gCur], body);
    if (page < 1) page = 1;
    if (page > 9999) page = 9999;
    if (mc_query_escape(q, enc, (long)sizeof enc) != 0) return -2;
    if ((long)strlen(enc) + (long)strlen(mc_api_base) + 120 > (long)sizeof r->url)
        return -2;
    sprintf(r->url,
        "%s/advancedsearch.php?q=%s"
        "&fl%%5B%%5D=identifier%%2Ctitle&sort%%5B%%5D=downloads+desc"
        "&rows=%d&page=%d&output=json", mc_api_base, enc, MC_MAXHITS, page);
    Cpy(r->logq, q, MCP_LOGQMAX);
    return 0;
}

/* item, media URLs and the host rule are provider 1's, unchanged */
static int IAC_ItemReq(const McProvider *p, const char *id, McReq *r)
{
    (void)p;
    return mc_prov_archive.item_req(&mc_prov_archive, id, r);
}

static int IAC_MediaUrls(const McProvider *p, const char *id, const McMeta *m,
                         const McCand *c, char urls[][MC_URLMAX], int maxUrls)
{
    (void)p;
    return mc_prov_archive.media_urls(&mc_prov_archive, id, m, c, urls, maxUrls);
}

static int IAC_AllowHost(const char *host)
{
    return mc_prov_archive.allow_host(host);
}

const McProvider mc_prov_collections =
{
    MCP_ID_COLLECTIONS, "collections", "Archive Collections",
    MCP_F_SCOPES | MCP_F_VIA_PROXY, 0,
    "The answer was not what archive.org usually sends.",
    "archive.org sent something that is not a search result.",
    "archive.org has no item by that name.",
    IAC_SearchReq, mc_search_begin, mc_search_feed, mc_search_end,
    IAC_ItemReq, mc_meta_begin, mc_meta_feed, mc_prov_ia_item_end,
    NULL, NULL, NULL,
    IAC_MediaUrls, mc_g3_lighter, IAC_AllowHost, NULL, NULL, &kSub, NULL
};
