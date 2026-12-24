/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_prov_ia.c -- (0.7a) provider 1: archive.org (the Internet Archive).

    Strict C89, portable. A thin vtable over the archive.org code that
    has lived in mc_core.c since 0.1 and is UNCHANGED: the Lucene query
    (mc_search_url2 / mc_search_query), advancedsearch JSON (McSearch),
    /metadata/<id> JSON (McMeta: ranked candidates, natural-order file
    list, servers, dir, "original" film keys), the URL attempts
    (/download/<id>/<file>, then each storage server, *.us.* first) and
    the G3 lighter-file rule (512Kb MPEG4 / smaller h.264 sibling).
    Everything archive.org-specific that mc_fetch.c / mc_stream.c /
    mc_proxy_ot.c used to call directly now comes through here.
*/
#include <string.h>
#include "mc_provider.h"

static int IA_SearchReq(const McProvider *p, const char *terms, int scope,
                        int page, McReq *r)
{
    (void)p;
    r->canned = NULL;
    r->cannedLen = 0;
    r->headers = NULL;
    if (mc_search_url2(terms, scope, page, r->url, (long)sizeof r->url) != 0
        || mc_search_query(terms, scope, r->logq, (long)sizeof r->logq) != 0)
        return -1;
    return 0;
}

static int IA_ItemReq(const McProvider *p, const char *id, McReq *r)
{
    (void)p;
    r->canned = NULL;
    r->cannedLen = 0;
    r->headers = NULL;
    r->logq[0] = 0;
    return mc_meta_url(id, r->url, (long)sizeof r->url) != 0 ? -1 : 0;
}

/* (0.8) archive.org's item end: mc_meta_end (unchanged), then, only when
   the app asked for smooth-first, the G3 order of the candidates */
int mc_prov_ia_item_end(McMeta *m)
{
    int r = mc_meta_end(m);
    if (r == 0 && mc_smooth()) mc_meta_smooth_order(m);
    return r;
}

static int IA_MediaUrls(const McProvider *p, const char *id, const McMeta *m,
                        const McCand *c, char urls[][MC_URLMAX], int maxUrls)
{
    (void)p;
    return mc_attempt_urls(id, m, c, urls, maxUrls);
}

/* the 0.5s/0.5t rule (mc_stream.c Allowed, mc_proxy_ot.c P_Allow) */
static int IA_AllowHost(const char *host)
{
    unsigned long n = (unsigned long)strlen(host);
    if (strcmp(host, "archive.org") == 0) return 1;
    if (n > 12 && strcmp(host + n - 12, ".archive.org") == 0) return 1;
    return 0;
}

const McProvider mc_prov_archive =
{
    MCP_ID_ARCHIVE, "archive", "Internet Archive",
    MCP_F_SCOPES | MCP_F_VIA_PROXY, 0,
    "The answer was not what archive.org usually sends.",
    "archive.org sent something that is not a search result.",
    "archive.org has no item by that name.",
    IA_SearchReq, mc_search_begin, mc_search_feed, mc_search_end,
    IA_ItemReq, mc_meta_begin, mc_meta_feed, mc_prov_ia_item_end,
    NULL, NULL, NULL,
    IA_MediaUrls, mc_g3_lighter, IA_AllowHost, NULL, NULL, NULL, NULL
};
