/*
    mc_test07a.c -- (0.7a) host test of the source-provider interface:
    registry + switching + prefs, provider 1 (archive.org) giving exactly
    the 0.6.1 functions' output through the vtable, provider 2 (fixture)
    search/item/resolve/media URLs/G3 lighter, and the proxy host rule.
    No network, no Mac headers.  C89.
      mc_test07a FIXTUREDIR    (mediacenter/fixtures)
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mc_provider.h"
#include "mc_prov_fixture.h"

static int gPass = 0, gFail = 0;
#define CHECK(c) do { if (c) gPass++; else { gFail++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static char gBuf[200000];
static McSearch gS, gS2;
static McMeta gM, gM2;
static char gPool[MCP_UPOOL];
static char gUrls[MC_MAXATTEMPT][MC_URLMAX], gUrls2[MC_MAXATTEMPT][MC_URLMAX];

static long ReadFile(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    long n;
    sprintf(path, "%s/%s", dir, name);
    f = fopen(path, "rb");
    if (f == NULL) { printf("cannot read %s\n", path); exit(2); }
    n = (long)fread(gBuf, 1, sizeof gBuf - 1, f);
    fclose(f);
    gBuf[n] = 0;
    return n;
}

/* feed through the vtable in 7-byte chunks (as the network does) */
static int ViaSearch(const McProvider *p, const char *b, long n, McSearch *s)
{
    long i;
    p->search_begin(s);
    for (i = 0; i < n; i += 7)
        if (p->search_feed(s, b + i, n - i < 7 ? n - i : 7) != 0) return -9;
    return p->search_end(s);
}

static int ViaItem(const McProvider *p, const char *b, long n, McMeta *m)
{
    long i;
    p->item_begin(m);
    for (i = 0; i < n; i += 7)
        if (p->item_feed(m, b + i, n - i < 7 ? n - i : 7) != 0) return -9;
    return p->item_end(m);
}

static int ViaItemPool(const McProvider *p, const char *b, long n, McMeta *m)
{
    long i;
    mcp_item_begin(p, m, gPool, (long)sizeof gPool);
    for (i = 0; i < n; i += 7)
        if (p->item_feed(m, b + i, n - i < 7 ? n - i : 7) != 0) return -9;
    return p->item_end(m);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "fixtures";
    const McProvider *ia, *fx;
    static McReq rq;
    char a[MC_URLMAX], line[64];
    long n;
    int  i, r, r2;

    /* ---- registry ---- */
    CHECK(mcp_count() == 1);
    ia = mcp_current();
    CHECK(ia == &mc_prov_archive && ia->id == MCP_ID_ARCHIVE);
    CHECK(strcmp(ia->key, "archive") == 0);
    CHECK(mcp_register(&mc_prov_archive) == -2);
    CHECK(mcp_register(&mc_prov_fixture) == 1);
    CHECK(mcp_register(&mc_prov_fixture) == -2);
    CHECK(mcp_count() == 2);
    CHECK(mcp_current() == ia);                  /* registering keeps it */
    CHECK(mcp_find("FIXTURE") == &mc_prov_fixture);
    CHECK(mcp_by_id(MCP_ID_FIXTURE) == &mc_prov_fixture);
    CHECK(mcp_by_id(MCP_ID_PEERTUBE) == NULL && mcp_at(2) == NULL);
    CHECK(mcp_select("youtube") == -1 && mcp_current() == ia);
    CHECK(mcp_select("fixture") == 0 && mcp_current() == &mc_prov_fixture);
    mcp_pref_line(line, (long)sizeof line);
    CHECK(strcmp(line, "source=fixture") == 0);
    CHECK(mcp_pref_parse("source=archive\015") == 0 && mcp_current() == ia);
    CHECK(mcp_pref_parse("source=nosuch") == -1 && mcp_current() == ia);
    CHECK(mcp_pref_parse("colour=blue") == -1);
    mcp_pref_line(line, (long)sizeof line);
    CHECK(strcmp(line, "source=archive") == 0);

    /* ---- proxy hosts (the 0.5s rule, now archive.org's allow_host) ---- */
    CHECK(mcp_host_allowed("archive.org"));
    CHECK(mcp_host_allowed("ia801304.us.archive.org"));
    CHECK(!mcp_host_allowed("notarchive.org"));
    CHECK(!mcp_host_allowed("archive.org.evil.com"));
    CHECK(!mcp_host_allowed("localhost"));
    CHECK(!mcp_host_allowed("rr3---sn-x.googlevideo.com"));

    /* ---- provider 1 == the 0.6.1 functions ---- */
    for (i = 0; i < 2; i++)
    {
        static const char *t[] = { "star trek", "c++ x-men" };
        char q[MCP_LOGQMAX];
        CHECK(ia->search_req(ia, t[i], MC_SCOPE_ANY, 2, &rq) == 0);
        CHECK(mc_search_url2(t[i], MC_SCOPE_ANY, 2, a, (long)sizeof a) == 0);
        CHECK(strcmp(rq.url, a) == 0);
        CHECK(mc_search_query(t[i], MC_SCOPE_ANY, q, (long)sizeof q) == 0);
        CHECK(strcmp(rq.logq, q) == 0 && rq.canned == NULL);
    }
    CHECK(ia->search_req(ia, "  \"\" ", MC_SCOPE_TITLE, 1, &rq) == -1);
    CHECK(ia->item_req(ia, "popeye_taxi", &rq) == 0);
    CHECK(mc_meta_url("popeye_taxi", a, (long)sizeof a) == 0);
    CHECK(strcmp(rq.url, a) == 0);
    n = ReadFile(dir, "search_popeye.json");
    r = ViaSearch(ia, gBuf, n, &gS);
    mc_search_begin(&gS2);
    CHECK(mc_search_feed(&gS2, gBuf, n) == 0);
    r2 = mc_search_end(&gS2);
    CHECK(r > 0 && r == r2 && gS.numFound == gS2.numFound);
    CHECK(memcmp(gS.hits, gS2.hits, sizeof gS.hits) == 0);
    CHECK(gS.hits[0].author[0] == 0 && gS.hits[0].dur_s == 0);
    n = ReadFile(dir, "meta_g3_512.json");
    r = ViaItem(ia, gBuf, n, &gM);
    mc_meta_begin(&gM2);
    CHECK(mc_meta_feed(&gM2, gBuf, n) == 0);
    r2 = mc_meta_end(&gM2);
    CHECK(r == 0 && r2 == 0 && gM.nfiles == gM2.nfiles && gM.nfiles > 0);
    CHECK(memcmp(gM.files, gM2.files, sizeof gM.files) == 0);
    CHECK(memcmp(gM.cand, gM2.cand, sizeof gM.cand) == 0);
    CHECK(gM.files[0].uoff == 0 && gM.upool == NULL);
    for (i = 0; i < gM.ncand; i++)
    {
        int k;
        r = ia->media_urls(ia, "x", &gM, &gM.cand[i], gUrls, MC_MAXATTEMPT);
        r2 = mc_attempt_urls("x", &gM2, &gM2.cand[i], gUrls2, MC_MAXATTEMPT);
        CHECK(r >= 1 && r == r2);
        for (k = 0; k < r && k < r2; k++) CHECK(strcmp(gUrls[k], gUrls2[k]) == 0);
    }
    for (i = 0; i < gM.nfiles; i++)
        CHECK(ia->lighter(&gM, i, 300L) == mc_g3_lighter(&gM2, i, 300L));
    n = ReadFile(dir, "meta_empty.json");
    CHECK(ViaItem(ia, gBuf, n, &gM) == -2);
    n = ReadFile(dir, "meta_dark.json");
    CHECK(ViaItem(ia, gBuf, n, &gM) == -3);

    /* ---- provider 2: fixture ---- */
    fx = &mc_prov_fixture;
    CHECK(mcp_select("fixture") == 0);
    CHECK(fx->search_req(fx, "   ", MC_SCOPE_TITLE, 1, &rq) == -1);
    CHECK(fx->search_req(fx, "any words", MC_SCOPE_TITLE, 1, &rq) == 0);
    CHECK(rq.canned != NULL && strcmp(rq.logq, "any words") == 0);
    r = ViaSearch(fx, rq.canned, rq.cannedLen, &gS);
    CHECK(r == 1 && strcmp(gS.hits[0].identifier, "fx1") == 0);
    CHECK(strcmp(gS.hits[0].title, "Fixture film one") == 0);
    CHECK(strcmp(gS.hits[0].author, "MC tests") == 0 && gS.hits[0].dur_s == 12);
    CHECK(gS.more == 0 && gS.numFound == 1);
    CHECK(fx->search_req(fx, "nothing", MC_SCOPE_TITLE, 1, &rq) == 0);
    CHECK(ViaSearch(fx, rq.canned, rq.cannedLen, &gS) == 0);
    CHECK(fx->item_req(fx, "nope", &rq) == 0);
    CHECK(ViaItem(fx, rq.canned, rq.cannedLen, &gM) == -2);
    CHECK(fx->item_req(fx, "fx1", &rq) == 0);
    r = ViaItem(fx, rq.canned, rq.cannedLen, &gM);  /* no pool: no URLs */
    CHECK(r == 0 && gM.nfiles == 1 && gM.files[0].resolve == 1);
    CHECK(gM.droppedFiles == 4);
    r = ViaItemPool(fx, rq.canned, rq.cannedLen, &gM);
    CHECK(r == 0 && gM.nfiles == 5 && gM.ncand == 5 && gM.prov == MCP_ID_FIXTURE);
    CHECK(strcmp(gM.title, "Fixture film one") == 0 && gM.dur_s == 12);
    CHECK(strcmp(gM.author, "MC tests") == 0);
    CHECK(gM.files[0].itag == 18 && strcmp(gM.files[0].codec, "avc1") == 0);
    CHECK(gM.files[0].width == 320 && gM.files[3].height == 112);
    CHECK(gM.files[4].resolve == 1 && gM.files[4].uoff == 0);
    CHECK(gM.files[0].hint == mc_format_hint("h.264"));
    CHECK(strcmp(mcp_pool_get(&gM, gM.files[2].uoff),
                 "/node/httpsonly/fx1_https.mp4") == 0);
    CHECK(gM.cand[1].uoff == gM.files[1].uoff);
    mcp_fixture_base = "http://localhost:1234";
    CHECK(fx->media_urls(fx, "fx1", &gM, &gM.cand[0], gUrls, MC_MAXATTEMPT) == 1);
    CHECK(strcmp(gUrls[0], "http://localhost:1234/node/httpok/fx1_240p.mp4") == 0);
    CHECK(fx->media_urls(fx, "fx1", &gM, &gM.cand[4], gUrls, MC_MAXATTEMPT) == -1);
    CHECK(fx->resolve_req(fx, "fx1", &gM, &gM.cand[0], &rq) == 0);
    CHECK(fx->resolve_req(fx, "fx1", &gM, &gM.cand[4], &rq) == 1);
    {
        McCand c = gM.cand[4];
        CHECK(fx->resolve_feed(&gM, rq.canned, 5) == 0);
        CHECK(fx->resolve_feed(&gM, rq.canned + 5, rq.cannedLen - 5) == 0);
        CHECK(fx->resolve_end(&gM, &c) == 0 && c.uoff != 0);
        CHECK(gM.files[4].uoff == c.uoff);
        CHECK(fx->media_urls(fx, "fx1", &gM, &c, gUrls, MC_MAXATTEMPT) == 1);
        CHECK(strcmp(gUrls[0], "http://localhost:1234/node/httpok/fx1_resolved.mp4") == 0);
    }
    /* G3: file 1 (320x240) at 100 MHz -> the 160x112 sibling (file 4) */
    CHECK(fx->lighter(&gM, 0, 100L) == 3);
    CHECK(fx->lighter(&gM, 3, 100L) == -1);
    /* the pool: full -> 0, never overruns */
    {
        static McMeta pm;
        static char pool[4096];
        char big[300];
        long k = 0, last = 1;
        memset(big, 'u', sizeof big - 1);
        big[sizeof big - 1] = 0;
        memset(&pm, 0, sizeof pm);
        CHECK(mcp_pool_add(&pm, big) == 0);           /* no pool attached */
        pm.upool = pool;
        pm.upoolMax = (long)sizeof pool;
        while (last != 0 && k < 100) { last = mcp_pool_add(&pm, big); k++; }
        CHECK(last == 0 && k == 4096 / 300 + 1 && pm.upoolLen <= 4096);
        CHECK(mcp_pool_add(&pm, "") == 0 && mcp_pool_get(&pm, 0)[0] == 0);
        CHECK(mcp_pool_get(&pm, 4096 + 5)[0] == 0);
        CHECK(sizeof(McMeta) < 32000UL);              /* mc_test's guard */
    }
    /* the hook word */
    {
        McHook h;
        CHECK(mc_hook_parse("fixture\015source Fixture\015file 2", &h) == 1);
        CHECK(strcmp(h.source, "fixture") == 0 && h.file == 2);
        CHECK(mc_hook_parse("popeye\015list", &h) == 1 && h.source[0] == 0);
    }
    CHECK(mcp_select("archive") == 0);

    printf("mc_test07a: %d passed, %d failed\n", gPass, gFail);
    return gFail != 0;
}
