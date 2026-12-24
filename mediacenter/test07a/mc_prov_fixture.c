/*
    mc_prov_fixture.c -- (0.7a) provider 2 "fixture", HOST TESTS ONLY.

    Proves the provider interface with an item that is NOT archive.org:
    canned search and item JSON (McReq.canned, no network), direct media
    URLs in McMeta.upool (mcp_fixture_base + path), a file whose URL
    needs one more (canned) request (resolve_req), the G3 lighter rule
    via its own same-film keys, and no proxy hosts of its own (the
    tests allow localhost). Its JSON is deliberately close to the
    Invidious/PeerTube shapes in mc_provider.h: one object per file with
    url, w/h, codec, itag, label.

    search: any words -> one hit "fx1"; the word "nothing" -> no hits.
    item:   "fx1" -> 5 files (below); anything else -> "{}" (no item).
*/
#include <string.h>
#include <stdlib.h>
#include "mc_prov_fixture.h"

const char *mcp_fixture_base = "http://localhost";

static const char kSearch[] =
    "{\"items\":[{\"id\":\"fx1\",\"title\":\"Fixture film one\","
    "\"author\":\"MC tests\",\"lengthSeconds\":12}],\"more\":false}";
static const char kNothing[] = "{\"items\":[],\"more\":false}";
/* C89 caps a string literal at 509 chars: the item is kept in pieces
   and joined into gItem on first use */
static const char *const kItem[] = {
    "{\"id\":\"fx1\",\"title\":\"Fixture film one\",\"author\":\"MC tests\","
    "\"lengthSeconds\":12,\"files\":[",
    "{\"name\":\"fx1_240p.mp4\",\"format\":\"h.264\",\"codec\":\"avc1\","
    "\"w\":320,\"h\":240,\"itag\":18,\"label\":\"240p\",\"size\":0,"
    "\"url\":\"/node/httpok/fx1_240p.mp4\"},",
    "{\"name\":\"fx1_high.mp4\",\"format\":\"h.264\",\"codec\":\"avc1\","
    "\"w\":320,\"h\":240,\"url\":\"/node/high/fx1_high.mp4\"},"
    "{\"name\":\"fx1_https.mp4\",\"format\":\"h.264\",\"codec\":\"avc1\","
    "\"w\":320,\"h\":240,\"url\":\"/node/httpsonly/fx1_https.mp4\"},"
    "{\"name\":\"fx1_112p.mp4\",\"format\":\"h.264\",\"codec\":\"avc1\","
    "\"w\":160,\"h\":112,\"url\":\"/node/httpok/fx1_112p.mp4\"},"
    "{\"name\":\"fx1_resolved.mp4\",\"format\":\"h.264\",\"codec\":\"avc1\","
    "\"w\":320,\"h\":240,\"resolve\":1}"
    "]}", NULL };
static char gItem[1024];
static const char kNoItem[] = "{}";
static const char kResolve[] = "{\"url\":\"/node/httpok/fx1_resolved.mp4\"}";

static unsigned long Fnv(const char *s)
{
    unsigned long h = 2166136261UL;
    while (*s) h = ((h ^ (unsigned char)*s++) * 16777619UL) & 0xFFFFFFFFUL;
    return h ? h : 1UL;
}

static void Cpy(char *d, const char *s, long cap)
{
    long n = (long)strlen(s);
    if (n > cap - 1) n = cap - 1;
    memcpy(d, s, (size_t)n);
    d[n] = 0;
}

static void Canned(McReq *r, const char *url, const char *body)
{
    Cpy(r->url, url, (long)sizeof r->url);
    r->canned = body;
    r->cannedLen = (long)strlen(body);
    r->headers = NULL;
}

/* ---------------- search ---------------- */

static int FX_SearchReq(const McProvider *p, const char *terms, int scope,
                        int page, McReq *r)
{
    const char *t;
    (void)p;
    (void)scope;
    for (t = terms; *t == ' '; t++) {}
    if (*t == 0) return -1;
    if ((long)strlen(terms) >= (long)sizeof r->logq) return -2;
    Cpy(r->logq, terms, (long)sizeof r->logq);
    Canned(r, "fixture:search", (page > 1 || strstr(terms, "nothing") != NULL)
           ? kNothing : kSearch);
    return 0;
}

static void search_cb(void *user, const McJson *j, int kind, const char *val,
                      long len)
{
    McSearch *s = (McSearch *)user;
    (void)len;
    if (j->depth == 3 && j->kind[2] == 'o' && strcmp(j->key[0], "items") == 0)
    {
        if (kind == MC_J_OBJ_BEGIN) { memset(&s->tmp, 0, sizeof s->tmp); return; }
        if (kind == MC_J_OBJ_END)
        {
            if (s->tmp.identifier[0] != 0 && s->count < MC_MAXHITS)
                s->hits[s->count++] = s->tmp;
            return;
        }
        if (strcmp(j->key[2], "id") == 0 && kind == MC_J_STR)
            Cpy(s->tmp.identifier, val, MC_IDMAX);
        else if (strcmp(j->key[2], "title") == 0 && kind == MC_J_STR)
            Cpy(s->tmp.title, val, MC_TITLEMAX);
        else if (strcmp(j->key[2], "author") == 0 && kind == MC_J_STR)
            Cpy(s->tmp.author, val, MC_AUTHMAX);
        else if (strcmp(j->key[2], "lengthSeconds") == 0 && kind == MC_J_NUM)
            s->tmp.dur_s = atol(val);
    }
    else if (j->depth == 1 && strcmp(j->key[0], "more") == 0
             && kind == MC_J_LIT)
        s->more = strcmp(val, "true") == 0;
}

static void FX_SearchBegin(McSearch *s)
{
    memset(s, 0, sizeof(*s));
    s->numFound = -1;
    s->more = -1;
    mc_json_init(&s->j, search_cb, s);
}

static int FX_SearchFeed(McSearch *s, const char *buf, long n)
{
    return mc_json_feed(&s->j, buf, n);
}

static int FX_SearchEnd(McSearch *s)
{
    if (mc_json_finish(&s->j) != 0) return -1;
    s->numFound = s->count;
    return s->count;
}

/* ---------------- item ---------------- */

static int FX_ItemReq(const McProvider *p, const char *id, McReq *r)
{
    (void)p;
    r->logq[0] = 0;
    if (gItem[0] == 0)
    {
        int i;
        for (i = 0; kItem[i] != NULL; i++) strcat(gItem, kItem[i]);
    }
    Canned(r, "fixture:item", strcmp(id, "fx1") == 0 ? gItem : kNoItem);
    return 0;
}

static void item_cb(void *user, const McJson *j, int kind, const char *val,
                    long len)
{
    McMeta *m = (McMeta *)user;
    McFile *f = &m->files[m->nfiles < MC_MAXFILES ? m->nfiles : 0];
    (void)len;
    if (j->depth == 1 && kind == MC_J_STR)
    {
        if (strcmp(j->key[0], "title") == 0) Cpy(m->title, val, MC_TITLEMAX);
        else if (strcmp(j->key[0], "author") == 0)
            Cpy(m->author, val, MC_AUTHMAX);
        return;
    }
    if (j->depth == 1 && kind == MC_J_NUM
        && strcmp(j->key[0], "lengthSeconds") == 0)
    {
        m->dur_s = atol(val);
        return;
    }
    if (!(j->depth == 3 && j->kind[2] == 'o'
          && strcmp(j->key[0], "files") == 0))
        return;
    if (m->nfiles >= MC_MAXFILES)
    {
        if (kind == MC_J_OBJ_END) m->droppedFiles++;
        return;
    }
    if (kind == MC_J_OBJ_BEGIN) { memset(f, 0, sizeof(*f)); return; }
    if (kind == MC_J_OBJ_END)
    {
        if (f->name[0] == 0 || (f->uoff == 0 && !f->resolve))
        {
            m->droppedFiles++;
            return;
        }
        f->hint = mc_format_hint(f->format);
        f->state = MC_STATE_HINT;
        f->key = Fnv(m->title);            /* one film per fixture item */
        f->skey = Fnv(f->name);
        if (m->ncand < MC_MAXCAND) mc_file_cand(f, &m->cand[m->ncand++]);
        m->nfiles++;
        return;
    }
    if (kind == MC_J_STR)
    {
        if (strcmp(j->key[2], "name") == 0) Cpy(f->name, val, MC_NAMEMAX);
        else if (strcmp(j->key[2], "format") == 0)
            Cpy(f->format, val, MC_FMTMAX);
        else if (strcmp(j->key[2], "codec") == 0) Cpy(f->codec, val, 5);
        else if (strcmp(j->key[2], "label") == 0)
            Cpy(f->title, val, MC_TITLEMAX);
        else if (strcmp(j->key[2], "url") == 0 && !j->truncated)
            f->uoff = mcp_pool_add(m, val);
    }
    else if (kind == MC_J_NUM)
    {
        long v = atol(val);
        if (strcmp(j->key[2], "w") == 0) f->width = (int)v;
        else if (strcmp(j->key[2], "h") == 0) f->height = (int)v;
        else if (strcmp(j->key[2], "itag") == 0) f->itag = (short)v;
        else if (strcmp(j->key[2], "kbps") == 0) f->kbps = (unsigned short)v;
        else if (strcmp(j->key[2], "size") == 0) f->size = (unsigned long)v;
        else if (strcmp(j->key[2], "resolve") == 0) f->resolve = (unsigned char)(v != 0);
    }
}

static void FX_ItemBegin(McMeta *m)
{
    memset(m, 0, sizeof(*m));
    mc_json_init(&m->j, item_cb, m);
}

static int FX_ItemFeed(McMeta *m, const char *buf, long n)
{
    return mc_json_feed(&m->j, buf, n);
}

static int FX_ItemEnd(McMeta *m)
{
    if (mc_json_finish(&m->j) != 0) return -1;
    if (m->title[0] == 0 && m->nfiles == 0) return -2;   /* "{}" */
    return 0;
}

/* ---------------- resolve (a second, canned request) ---------------- */

static int FX_ResolveReq(const McProvider *p, const char *id,
                         const McMeta *m, const McCand *c, McReq *r)
{
    int i;
    (void)p;
    (void)id;
    if (c->uoff != 0) return 0;
    for (i = 0; i < m->nfiles; i++)
        if (strcmp(m->files[i].name, c->name) == 0 && m->files[i].resolve)
        {
            r->logq[0] = 0;
            Canned(r, "fixture:resolve", kResolve);
            return 1;
        }
    return -1;
}

static long gResolved;

static void res_cb(void *user, const McJson *j, int kind, const char *val,
                   long len)
{
    McMeta *m = (McMeta *)user;
    (void)len;
    if (j->depth == 1 && kind == MC_J_STR && strcmp(j->key[0], "url") == 0)
        gResolved = mcp_pool_add(m, val);
}

static McJson gResJ;
static int    gResOpen;

static int FX_ResolveFeed(McMeta *m, const char *buf, long n)
{
    if (!gResOpen)
    {
        mc_json_init(&gResJ, res_cb, m);
        gResolved = 0;
        gResOpen = 1;
    }
    return mc_json_feed(&gResJ, buf, n);
}

static int FX_ResolveEnd(McMeta *m, McCand *c)
{
    int i, ok;
    gResOpen = 0;
    ok = mc_json_finish(&gResJ) == 0 && gResolved != 0;
    if (!ok) return -1;
    c->uoff = gResolved;
    for (i = 0; i < m->nfiles; i++)
        if (strcmp(m->files[i].name, c->name) == 0)
            m->files[i].uoff = gResolved;
    return 0;
}

/* ---------------- media URLs ---------------- */

static int FX_MediaUrls(const McProvider *p, const char *id, const McMeta *m,
                        const McCand *c, char urls[][MC_URLMAX], int maxUrls)
{
    const char *u = mcp_pool_get(m, c->uoff);
    (void)p;
    (void)id;
    if (maxUrls < 1 || u[0] == 0) return -1;
    if (u[0] == '/')
    {
        if (strlen(mcp_fixture_base) + strlen(u) + 1 > MC_URLMAX) return -1;
        strcpy(urls[0], mcp_fixture_base);
        strcat(urls[0], u);
    }
    else
    {
        if (strlen(u) + 1 > MC_URLMAX) return -1;
        strcpy(urls[0], u);
    }
    return 1;
}

const McProvider mc_prov_fixture =
{
    MCP_ID_FIXTURE, "fixture", "Fixture (tests)",
    MCP_F_TEST, 0,
    "The fixture answer was not JSON.",
    "The fixture sent something that is not a search result.",
    "The fixture has no item by that name.",
    FX_SearchReq, FX_SearchBegin, FX_SearchFeed, FX_SearchEnd,
    FX_ItemReq, FX_ItemBegin, FX_ItemFeed, FX_ItemEnd,
    FX_ResolveReq, FX_ResolveFeed, FX_ResolveEnd,
    FX_MediaUrls, mc_g3_lighter, NULL, NULL, NULL, NULL, NULL
};
