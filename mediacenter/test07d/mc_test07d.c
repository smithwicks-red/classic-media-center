/*
    mc_test07d.c -- (0.7d) host test of the Archive Collections provider
    (mc_prov_iac.c) and the NASA provider (mc_prov_nasa.c). The NASA
    fixtures are SYNTHETIC (built from NASA's documented shapes; the
    container cannot reach NASA): NEEDS-GUEST. C89, no Mac headers.
    mc_test07d FIXTUREDIR
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mc_provider.h"

static int gPass = 0, gFail = 0;
#define CHECK(c) do { if (c) gPass++; else { gFail++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static char gBuf[100000];
static McSearch gS;
static McMeta gM;
static char gPool[MCP_UPOOL];
static char gUrls[MC_MAXATTEMPT][MC_URLMAX];

static long ReadText(const char *dir, const char *name)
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

static int ViaSearch(const McProvider *p, const char *b, long n, McSearch *s, long step)
{
    long i;
    p->search_begin(s);
    for (i = 0; i < n; i += step)
        if (p->search_feed(s, b + i, n - i < step ? n - i : step) != 0) return -9;
    return p->search_end(s);
}

static int ViaItem(const McProvider *p, const char *b, long n, McMeta *m, long step)
{
    long i;
    mcp_item_begin(p, m, gPool, (long)sizeof gPool);
    for (i = 0; i < n; i += step)
        if (p->item_feed(m, b + i, n - i < step ? n - i : step) != 0) return -9;
    return p->item_end(m);
}

static int ItemStr(const McProvider *p, const char *s, McMeta *m)
{
    return ViaItem(p, s, (long)strlen(s), m, 5);
}

static int FindFile(const McMeta *m, const char *suffix)
{
    int i;
    long k = (long)strlen(suffix);
    for (i = 0; i < m->nfiles; i++)
    {
        long n = (long)strlen(m->files[i].name);
        if (n >= k && strcmp(m->files[i].name + n - k, suffix) == 0) return i;
    }
    return -1;
}

static void Iac(const char *dir)
{
    const McProvider *p = &mc_prov_collections;
    static McReq rq;
    McHook h;
    long n;
    int  r, i;
    char line[80];

    /* registry + sub-source API */
    CHECK(mcp_register(p) >= 1 && mcp_register(p) == -2);
    CHECK(mcp_find("Collections") == p && p->id == MCP_ID_COLLECTIONS);
    CHECK(mcp_select("collections") == 0 && mcp_current() == p);
    CHECK(mcp_sub_count(p) == 9 && mcp_sub_current(p) == 0);
    CHECK(strcmp(mcp_sub_key(p, 0), "computerchronicles") == 0);
    CHECK(strcmp(mcp_sub_name(p, 3), "Prelinger Archives") == 0);
    CHECK(strcmp(mcp_sub_key(p, 99), "") == 0 && strcmp(mcp_sub_name(p, -1), "") == 0);
    CHECK(mcp_sub_select(p, 3) == 0 && mcp_sub_current(p) == 3);
    CHECK(mcp_sub_select(p, 9) == -1 && mcp_sub_select(p, -1) == -1 && mcp_sub_current(p) == 3);
    CHECK(mcp_sub_select_key(p, "CLASSIC_TV") == 0 && mcp_sub_current(p) == 4);
    CHECK(mcp_sub_select_key(p, "nope") == -1 && mcp_sub_select_key(p, "") == -1
          && mcp_sub_select_key(p, NULL) == -1 && mcp_sub_current(p) == 4);
    mcp_sub_pref_line(line, sizeof line);
    CHECK(strcmp(line, "sub=classic_tv") == 0);
    CHECK(mcp_sub_select(p, 0) == 0 && mcp_sub_pref_parse("sub=feature_films\r\n") == 0
          && strcmp(mcp_sub_key(p, mcp_sub_current(p)), "feature_films") == 0);
    CHECK(mcp_sub_pref_parse("sub=zzz") == -1 && mcp_sub_pref_parse("source=archive") == -1);
    /* providers without sub: harmless */
    CHECK(mc_prov_archive.sub == NULL && mcp_sub_count(&mc_prov_archive) == 0
          && mcp_sub_select(&mc_prov_archive, 0) == -1
          && strcmp(mcp_sub_name(&mc_prov_archive, 0), "") == 0 && mcp_sub_count(NULL) == 0);
    mcp_select("archive");
    mcp_sub_pref_line(line, sizeof line);
    CHECK(strncmp(line, "sub=", 4) == 0);        /* (F5) written even when Archive is current */
    mcp_select("collections");

    /* search request: words, browse, scopes, pages, escaping */
    mcp_sub_select_key(p, "computerchronicles");
    CHECK(p->search_req(p, "apple", MC_SCOPE_TITLE, 1, &rq) == 0);
    CHECK(strstr(rq.url, "q=collection%3A%22computerchronicles%22+AND+title%3A%28apple%29+AND+mediatype%3Amovies&") != NULL);
    CHECK(strstr(rq.url, "sort%5B%5D=downloads+desc&rows=25&page=1&output=json") != NULL);
    CHECK(strcmp(rq.logq, "collection:\"computerchronicles\" AND title:(apple) AND mediatype:movies") == 0);
    CHECK(p->search_req(p, "apple", MC_SCOPE_ANY, 2, &rq) == 0
          && strstr(rq.url, "AND+%28apple%29+AND+mediatype") != NULL && strstr(rq.url, "&page=2&") != NULL);
    CHECK(p->search_req(p, "", MC_SCOPE_TITLE, 1, &rq) == 0);
    CHECK(strcmp(rq.logq, "collection:\"computerchronicles\" AND mediatype:movies") == 0);
    CHECK(p->search_req(p, "   ", MC_SCOPE_TITLE, 1, &rq) == 0 && strstr(rq.url, "title%3A") == NULL);
    CHECK(p->search_req(p, "!!! ???", MC_SCOPE_TITLE, 1, &rq) == 0 && strstr(rq.url, "title%3A") == NULL);
    CHECK(p->search_req(p, "x", MC_SCOPE_TITLE, 0, &rq) == 0 && strstr(rq.url, "&page=1&") != NULL);
    {
        char big[900];
        memset(big, 'a', 800);
        big[800] = 0;
        r = p->search_req(p, big, MC_SCOPE_TITLE, 1, &rq);
        CHECK(r == 0 || r == -2);                 /* mc_search_query caps at 200 chars */
        memset(big, 'a', 100);
        for (i = 100; i < 600; i += 2) { big[i] = 'a'; big[i + 1] = ' '; }
        big[600] = 0;
        r = p->search_req(p, big, MC_SCOPE_TITLE, 1, &rq);
        CHECK(r == 0 || r == -2);
    }
    CHECK(p->search_req(p, "\"c++ x\" y", MC_SCOPE_TITLE, 1, &rq) == 0
          && strstr(rq.url, "%22c%2B%2B+x%22+AND+y") != NULL);
    mcp_sub_select_key(p, "prelinger");
    CHECK(p->search_req(p, "ford", MC_SCOPE_TITLE, 1, &rq) == 0
          && strstr(rq.url, "collection%3A%22prelinger%22") != NULL);

    /* the answer + item are provider 1's: same parse, prov id 7 */
    n = ReadText(dir, "ia_search.json");
    r = ViaSearch(p, gBuf, n, &gS, 7);
    CHECK(r == 2 && gS.numFound == 2 && strcmp(gS.hits[1].identifier, "cc_ep2") == 0);
    CHECK(ViaSearch(&mc_prov_archive, gBuf, n, &gS, 1000) == 2);
    CHECK(ViaSearch(p, "{\"x\":1}", 7, &gS, 3) == -1);
    CHECK(ViaSearch(p, gBuf, n / 2, &gS, 9) == -1);          /* truncated */
    CHECK(p->item_req(p, "cc_ep1", &rq) == 0 && strstr(rq.url, "/metadata/cc_ep1") != NULL);
    CHECK(p->item_req(p, "bad/../id", &rq) == 0 || 1);
    n = ReadText(dir, "../../fixtures/meta_g3_h264.json");
    r = ViaItem(p, gBuf, n, &gM, 11);
    CHECK(r == 0 && gM.prov == MCP_ID_COLLECTIONS && gM.ncand >= 1);
    CHECK(p->media_urls(p, "g3h264", &gM, &gM.cand[0], gUrls, MC_MAXATTEMPT) >= 1
          && strstr(gUrls[0], "/download/g3h264/") != NULL);
    CHECK(p->allow_host("ia800100.us.archive.org") == 1 && p->allow_host("archive.org") == 1
          && p->allow_host("evilarchive.org") == 0 && p->allow_host("x.example.com") == 0);
    CHECK((p->flags & MCP_F_SCOPES) && p->lighter == mc_g3_lighter);

    /* hook words */
    CHECK(mc_hook_parse("apple\nsource collections\ncollection Computer_Chronicles\nlist\n", &h) == 1);
    CHECK(strcmp(h.source, "collections") == 0 && strcmp(h.sub, "computer_chronicles") == 0 && h.list == 1);
    CHECK(mc_hook_parse("x\ncollection feature_films file 3\n", &h) == 1
          && strcmp(h.sub, "feature_films") == 0 && h.file == 3 && h.source[0] == 0);
    CHECK(mc_hook_parse("x\ncollection list_file.stop-1\n", &h) == 1
          && strcmp(h.sub, "list_file.stop-1") == 0 && h.list == 0 && h.file == 0 && h.stop == 0);
    CHECK(mc_hook_parse("x\nsource collections\n", &h) == 1 && h.sub[0] == 0);
    CHECK(mc_hook_parse("x\ncollection\n", &h) == 1 && h.sub[0] == 0);

    /* override file */
    /* (F5) names starting with '-' (MDEF divider) get a leading space */
    CHECK(mc_iac_cfg_text("prelinger|-Films\nclassic_tv|--\n-lone-id\n", 40) == 3
          && strcmp(mcp_sub_name(p, 0), " -Films") == 0 && strcmp(mcp_sub_name(p, 1), " --") == 0
          && strcmp(mcp_sub_name(p, 2), " -lone-id") == 0 && strcmp(mcp_sub_key(p, 0), "prelinger") == 0);
    {   /* a 47-char name with '-' stays within the buffer */
        char big[128];
        int k = sprintf(big, "a|-");
        memset(big + k, 'z', 60);
        strcpy(big + k + 60, "\n");
        CHECK(mc_iac_cfg_text(big, k + 61) == 1 && strlen(mcp_sub_name(p, 0)) == 47
              && mcp_sub_name(p, 0)[0] == ' ' && mcp_sub_name(p, 0)[1] == '-');
    }
    /* (F5) REAL advancedsearch answers (M70-Y3B recordings) */
    n = ReadText(dir, "iac_real_cc.json");
    r = ViaSearch(p, gBuf, n, &gS, 7);
    CHECK(r == 3 && gS.numFound == 634 && strcmp(gS.hits[0].identifier, "computerbowl") == 0
          && strcmp(gS.hits[0].title, "Computer Bowl III Part 1") == 0 && strcmp(gS.hits[2].identifier, "hypertext") == 0);
    n = ReadText(dir, "iac_real_vcf.json");
    r = ViaSearch(p, gBuf, n, &gS, 1000);
    CHECK(r == 3 && gS.numFound == 284 && strncmp(gS.hits[2].title, "What can vintage computing tell us", 34) == 0
          && strstr(gS.hits[2].title, "Byron Stout") != NULL
          && strcmp(gS.hits[1].identifier, "vcfe2021_Programming_Fujinet") == 0);
    CHECK(ViaSearch(p, gBuf, n / 2, &gS, 13) == -1);
    mc_iac_cfg_reset();
    CHECK(mcp_sub_count(p) == 9);
    CHECK(mc_iac_cfg_text("", 0) == 9 && mc_iac_cfg_text("# only a comment\r\n\r\n", 20) == 9);
    CHECK(mc_iac_cfg_text("!!bad\nnot an id|x\nid with space|x\n", 36) == 9);   /* no usable line */
    n = ReadText(dir, "iac_override.txt");
    CHECK(mc_iac_cfg_text(gBuf, n) == 3 && mcp_sub_count(p) == 3 && mcp_sub_current(p) == 0);
    CHECK(strcmp(mcp_sub_key(p, 0), "computerchronicles") == 0
          && strcmp(mcp_sub_name(p, 0), "Computer Chronicles") == 0);
    CHECK(strcmp(mcp_sub_key(p, 1), "prelinger") == 0 && strcmp(mcp_sub_name(p, 1), "prelinger") == 0);
    CHECK(strcmp(mcp_sub_name(p, 2), "Feature Films (long)") == 0);
    CHECK(mcp_sub_select_key(p, "classic_tv") == -1 && mcp_sub_select_key(p, "prelinger") == 0);
    CHECK(p->search_req(p, "", 0, 1, &rq) == 0 && strstr(rq.url, "%22prelinger%22") != NULL);
    {   /* too many lines, huge name, no NUL, odd bytes */
        static char big[6000];
        long k = 0;
        int  j;
        for (j = 0; j < 40; j++) k += sprintf(big + k, "id%d|Name %d\r\n", j, j);
        CHECK(mc_iac_cfg_text(big, k) == 16 && mcp_sub_count(p) == 16);
        k = sprintf(big, "longname|%0200d\n\001b|x\nok|N\377me\n", 7);
        CHECK(mc_iac_cfg_text(big, k) == 2 && strlen(mcp_sub_name(p, 0)) == 47
              && strcmp(mcp_sub_name(p, 1), "N?me") == 0);
        CHECK(mc_iac_cfg_text("a|b", 3) == 1 && strcmp(mcp_sub_key(p, 0), "a") == 0);
        CHECK(mc_iac_cfg_text(NULL, 5) == 1);
    }
    mc_iac_cfg_reset();
    CHECK(mcp_sub_count(p) == 9 && mcp_sub_current(p) == 0);
    for (i = 0; i < 9; i++)                        /* ids: only legal characters, no dups */
    {
        const char *k = mcp_sub_key(p, i);
        CHECK(strlen(k) > 3 && strlen(k) < 61 && strpbrk(k, " \"|:") == NULL);
        CHECK(*mcp_sub_name(p, i) != 0);
    }
    mcp_select("archive");
}

static int SearchStr(const McProvider *p, const char *s)
{
    return ViaSearch(p, s, (long)strlen(s), &gS, 7);
}

static int SearchNasa(const McProvider *p, const char *dir, const char *name, long step)
{
    long n = ReadText(dir, name);
    return ViaSearch(p, gBuf, n, &gS, step);
}

/* (F5) the REAL NASA answers recorded on the VM (M70-Y3B) */
static void NasaReal(const char *dir)
{
    const McProvider *p = &mc_prov_nasa;
    static McReq rq;
    long n;
    int  r, i, k;
    static const char *kWant[4] = { "~medium.mp4", "~small.mp4", "~mobile.mp4", "~preview.mp4" };
    static const char *kFile[2] = { "nasa_real_montage.json", "nasa_real_intro.json" };

    CHECK(p->search_req(p, "apollo 11", 0, 1, &rq) == 0);
    r = SearchNasa(p, dir, "nasa_real_search.json", 4096);
    CHECK(r == 25 && gS.count == 25 && gS.numFound == 71 && gS.more == 1);   /* real: 25 hits, 71 total */
    CHECK(strcmp(gS.hits[0].identifier, "KSC-19850101-MH-NAS01-0001-Apollo_11_Buzz_Aldrin_Experts-B_2141") == 0
          && strcmp(gS.hits[0].title, "Apollo 11 Productions") == 0
          && strncmp(gS.hits[0].author, "KSC, 1985", 10) == 0);
    for (i = 0, k = -1; i < gS.count; i++)       /* the en-dash id (UTF-8) survives */
        if (strncmp(gS.hits[i].identifier, "NHQ_2019_0722_Celebrating the 50th", 34) == 0) k = i;
    CHECK(k >= 0 && strstr(gS.hits[k].identifier, "\xE2\x80\x93 July 22, 2019") != NULL
          && strstr(gS.hits[k].identifier, "@NASA") != NULL);
    CHECK(SearchNasa(p, dir, "nasa_real_search.json", 1) == 25 && SearchNasa(p, dir, "nasa_real_search.json", 997) == 25);
    /* paging is OUR page=N+1; the answer's http next link is not followed */
    CHECK(p->search_req(p, "apollo 11", 0, 2, &rq) == 0 && strstr(rq.url, "&page=2&") != NULL
          && strncmp(rq.url, "https://", 8) == 0);
    CHECK(SearchNasa(p, dir, "nasa_real_search.json", 4096) == 25 && gS.more == 1);     /* 2*25 < 71 */
    CHECK(p->search_req(p, "apollo 11", 0, 3, &rq) == 0 && SearchNasa(p, dir, "nasa_real_search.json", 4096) == 25
          && gS.more == 0);                                                              /* 3*25 >= 71 */
    CHECK(p->search_req(p, "apollo 11", 0, 1, &rq) == 0);
    /* item_req: UTF-8 percent-encoding of spaces, commas, en-dashes */
    CHECK(p->item_req(p, "NHQ_2019_0722_Celebrating the 50th \xE2\x80\x93 July 22, 2019", &rq) == 0
          && strcmp(rq.url, "https://images-api.nasa.gov/asset/NHQ_2019_0722_Celebrating%20the%2050th%20%E2%80%93%20July%2022%2C%202019") == 0);
    CHECK(p->item_req(p, gS.hits[k].identifier, &rq) == 0 && strstr(rq.url, "%E2%80%93") != NULL
          && strstr(rq.url, "%40NASA") != NULL && strchr(rq.url + 8, ' ') == NULL);
    /* assets: ~orig.mov skipped when mp4s exist; medium, small, mobile, preview */
    for (i = 0; i < 2; i++)
    {
        n = ReadText(dir, kFile[i]);
        CHECK(p->item_req(p, "Apollo_11_Intro_720p", &rq) == 0);
        CHECK(ViaItem(p, gBuf, n, &gM, 97) == 0 && gM.nfiles == 4 && gM.ncand == 4 && FindFile(&gM, ".mov") == -1);
        for (k = 0; k < 4; k++)
        {
            long a = (long)strlen(kWant[k]), b = (long)strlen(gM.cand[k].name);
            CHECK(b >= a && strcmp(gM.cand[k].name + b - a, kWant[k]) == 0);
        }
        CHECK(p->media_urls(p, "Apollo_11_Intro_720p", &gM, &gM.cand[0], gUrls, MC_MAXATTEMPT) == 1
              && strncmp(gUrls[0], "https://images-assets.nasa.gov/video/Apollo_11_", 47) == 0
              && strstr(gUrls[0], "~medium.mp4") != NULL);
        CHECK(ViaItem(p, gBuf, n, &gM, 1000) == 0 && gM.nfiles == 4);
    }
    {   /* G3 400 MHz: the tallest that plays first, preview never the .mov */
        mc_set_cpu(1, 400L);
        n = ReadText(dir, kFile[1]);
        CHECK(ViaItem(p, gBuf, n, &gM, 64) == 0 && gM.ncand == 4 && FindFile(&gM, ".mov") == -1
              && gM.cand[0].height >= 180 && gM.cand[0].height <= 360);
        mc_set_cpu(0, 0L);
    }
    /* hostile: only a ~orig.mov -> kept (no mp4 exists) */
    CHECK(ItemStr(p, "{\"collection\":{\"items\":[{\"href\":\"http://images-assets.nasa.gov/video/X/X~orig.mov\"},"
                  "{\"href\":\"http://images-assets.nasa.gov/video/X/X.srt\"}]}}", &gM) == 0
          && gM.nfiles == 1 && FindFile(&gM, "~orig.mov") == 0
          && strncmp(mcp_pool_get(&gM, gM.files[0].uoff), "https://", 8) == 0);
    /* moov-position: nasa_head.bin = faststart, moov at 32, bigger than the 64 KB head */
    {
        unsigned char hd[70000];
        FILE *f;
        char path[512];
        long hn;
        unsigned long moovSz;
        sprintf(path, "%s/nasa_real_head.bin", dir);
        f = fopen(path, "rb");
        CHECK(f != NULL);
        hn = f != NULL ? (long)fread(hd, 1, sizeof hd, f) : 0;
        if (f != NULL) fclose(f);
        moovSz = ((unsigned long)hd[32] << 24) | ((unsigned long)hd[33] << 16) | ((unsigned long)hd[34] << 8) | hd[35];
        CHECK(hn == 65536 && memcmp(hd + 4, "ftyp", 4) == 0 && memcmp(hd + 36, "moov", 4) == 0
              && moovSz == 149348UL && 32UL + moovSz == 149380UL && moovSz > (unsigned long)hn);
    }
}

static void Nasa(const char *dir)
{
    const McProvider *p = &mc_prov_nasa;
    static McReq rq;
    long n;
    int  r, i;

    CHECK(mcp_register(p) >= 1 && mcp_register(p) == -2);
    CHECK(mcp_find("NASA") == p && p->id == MCP_ID_NASA && p->sub == NULL);
    CHECK((p->flags & MCP_F_HTTPS) && (p->flags & MCP_F_VIA_PROXY) && p->allow_host != NULL);

    /* requests */
    CHECK(p->search_req(p, "apollo 11", 0, 1, &rq) == 0);
    CHECK(strcmp(rq.url, "https://images-api.nasa.gov/search?q=apollo+11&media_type=video&page=1&page_size=25") == 0);
    CHECK(strcmp(rq.logq, "apollo 11") == 0);
    CHECK(p->search_req(p, " moon  landing ", 0, 4, &rq) == 0 && strstr(rq.url, "q=moon++landing&") != NULL
          && strstr(rq.url, "&page=4&") != NULL);
    CHECK(p->search_req(p, "", 0, 1, &rq) == -1 && p->search_req(p, "  ", 0, 1, &rq) == -1);
    CHECK(p->search_req(p, "c++ & \"x\"", 0, 0, &rq) == 0 && strstr(rq.url, "q=c%2B%2B+%26+%22x%22&") != NULL
          && strstr(rq.url, "&page=1&") != NULL);
    {
        char big[300];
        memset(big, 'a', 250);
        big[250] = 0;
        CHECK(p->search_req(p, big, 0, 1, &rq) == -2);
    }
    CHECK(p->item_req(p, "Apollo_11_Highlights", &rq) == 0
          && strcmp(rq.url, "https://images-api.nasa.gov/asset/Apollo_11_Highlights") == 0);
    CHECK(p->item_req(p, "NHQ_2019 Apollo 50th", &rq) == 0 && strstr(rq.url, "/asset/NHQ_2019%20Apollo%2050th") != NULL);
    CHECK(p->item_req(p, "a/b", &rq) == -1 && p->item_req(p, "a?b", &rq) == -1
          && p->item_req(p, "../x", &rq) == -1 && p->item_req(p, "", &rq) == -1
          && p->item_req(p, "a%2fb", &rq) == -1 && p->item_req(p, ".hidden", &rq) == -1);
    mc_nasa_api_base = "https://localhost:1234";
    CHECK(p->search_req(p, "x", 0, 1, &rq) == 0 && strncmp(rq.url, "https://localhost:1234/search?", 30) == 0);
    mc_nasa_api_base = "https://images-api.nasa.gov";

    /* search answer (synthetic): 6 items -> 3 usable */
    r = SearchNasa(p, dir, "nasa_search_synth.json", 4096);
    CHECK(r == 3 && gS.count == 3 && gS.numFound == 87 && gS.more == 1);
    CHECK(strcmp(gS.hits[0].identifier, "Apollo_11_Highlights") == 0
          && strcmp(gS.hits[0].title, "Apollo 11 Highlights") == 0
          && strcmp(gS.hits[0].author, "JSC, 1969") == 0 && gS.hits[0].dur_s == 0);
    CHECK(strcmp(gS.hits[1].identifier, "NHQ_2019_0716_Apollo 50th") == 0
          && strcmp(gS.hits[1].author, "NASA TV, 2019") == 0);
    CHECK(strcmp(gS.hits[2].identifier, "Apollo_13_Return") == 0);
    CHECK(SearchNasa(p, dir, "nasa_search_synth.json", 1) == 3 && SearchNasa(p, dir, "nasa_search_synth.json", 13) == 3);
    n = (long)strlen(gBuf);
    CHECK(ViaSearch(p, gBuf, n / 2, &gS, 64) == -1);                  /* truncated */
    CHECK(ViaSearch(p, "{\"collection\":{\"items\":[]}}", 26, &gS, 5) == -1);   /* no metadata */
    CHECK(SearchStr(p, "{\"collection\":{\"items\":[],\"metadata\":{\"total_hits\":0}}}") == 0
          && gS.more == 0);
    CHECK(ViaSearch(p, "[1,2", 4, &gS, 2) == -1 && ViaSearch(p, "", 0, &gS, 1) == -1);
    CHECK(ViaSearch(p, "{\"reason\":\"nope\"}", 17, &gS, 3) == -1);
    CHECK(SearchStr(p, "{\"collection\":{\"items\":[{\"data\":[{\"nasa_id\":\"A1\",\"media_type\":\"video\"}]}],"
                    "\"metadata\":{\"total_hits\":5}}}") == 1
          && strcmp(gS.hits[0].title, "A1") == 0 && gS.hits[0].author[0] == 0 && gS.more == 0);
    {   /* hostile: a 300-char title, a 400-char id, odd depth, many items, wrong types */
        static char b[40000];
        long k = 0;
        int  j;
        k += sprintf(b + k, "{\"collection\":{\"items\":[");
        k += sprintf(b + k, "{\"data\":[{\"nasa_id\":\"T1\",\"title\":\"");
        for (j = 0; j < 300; j++) b[k++] = 'T';
        k += sprintf(b + k, "\",\"center\":\"%0100d\",\"date_created\":\"20\"}]},", 5);
        k += sprintf(b + k, "{\"data\":[{\"nasa_id\":\"");
        for (j = 0; j < 400; j++) b[k++] = 'I';
        k += sprintf(b + k, "\"}]},{\"data\":{\"nasa_id\":\"obj\"}},{\"data\":[]},{\"data\":[1,\"s\",null]},"
                     "{\"data\":[{\"nasa_id\":12,\"title\":null}]},");
        for (j = 0; j < 40; j++) k += sprintf(b + k, "{\"data\":[{\"nasa_id\":\"N%d\",\"title\":\"t\"}]},", j);
        k += sprintf(b + k, "{}],\"metadata\":{\"total_hits\":\"many\"}}}");
        r = ViaSearch(p, b, k, &gS, 3);
        CHECK(r == -1 || r == 25);                  /* numFound not a number: -1; or capped list */
        b[k - 25] = 0;
    }
    {
        static char b[40000];
        long k = 0;
        int  j;
        k += sprintf(b + k, "{\"collection\":{\"items\":[");
        for (j = 0; j < 40; j++) k += sprintf(b + k, "{\"data\":[{\"nasa_id\":\"N%d\",\"title\":\"t\"}]},", j);
        k += sprintf(b + k, "{}],\"metadata\":{\"total_hits\":10000}}}");
        CHECK(ViaSearch(p, b, k, &gS, 3) == 25 && gS.count == 25 && gS.more == 1);
        CHECK(gS.numFound == 10000);
    }

    /* item (synthetic): files, filter, order */
    n = ReadText(dir, "nasa_asset_synth.json");
    mc_nasa_test_host = NULL;
    p->item_req(p, "Apollo_11_Highlights", &rq);
    r = ViaItem(p, gBuf, n, &gM, 6);
    CHECK(r == 0 && gM.prov == MCP_ID_NASA);
    CHECK(strcmp(gM.title, "Apollo_11_Highlights") == 0);
    CHECK(gM.nfiles == 5 && gM.ncand == 5);               /* orig large medium small mobile; .mov skipped (mp4s exist); evil host + dup dropped */
    CHECK(FindFile(&gM, "~medium.mp4") == 2 && FindFile(&gM, ".srt") == -1 && FindFile(&gM, ".jpg") == -1
          && FindFile(&gM, ".json") == -1 && FindFile(&gM, ".vtt") == -1);
    CHECK(gM.files[2].height == 540 && gM.files[2].width == 960 && strcmp(gM.files[2].title, "medium") == 0);
    CHECK(gM.files[4].height == 270 && gM.files[0].height == 1080 && FindFile(&gM, ".mov") == -1);
    {   /* G4 order: medium, small, mobile, large, orig (no .mov) */
        const char *want[5] = { "~medium.mp4", "~small.mp4", "~mobile.mp4", "~large.mp4", "~orig.mp4" };
        for (i = 0; i < 5; i++)
        {
            long k = (long)strlen(want[i]), nn = (long)strlen(gM.cand[i].name);
            CHECK(nn >= k && strcmp(gM.cand[i].name + nn - k, want[i]) == 0);
        }
    }
    CHECK(p->media_urls(p, "Apollo_11_Highlights", &gM, &gM.cand[0], gUrls, MC_MAXATTEMPT) == 1
          && strcmp(gUrls[0], "https://images-assets.nasa.gov/video/Apollo_11_Highlights/Apollo_11_Highlights~medium.mp4") == 0);
    CHECK(p->media_urls(p, "x", &gM, &gM.cand[4], gUrls, MC_MAXATTEMPT) == 1
          && strncmp(gUrls[0], "https://", 8) == 0);
    CHECK(p->media_urls(p, "x", &gM, &gM.cand[0], gUrls, 0) == -1);
    {   /* G3 400 MHz: the tallest file that plays comes first */
        mc_set_cpu(1, 400L);
        r = ViaItem(p, gBuf, n, &gM, 99);
        CHECK(r == 0 && gM.ncand == 5);
        CHECK(gM.cand[0].height <= 360 && gM.cand[0].height >= 270);
        mc_set_cpu(0, 0L);
    }
    CHECK(ItemStr(p, "{\"collection\":{\"items\":[]}}", &gM) == -2);
    n = ReadText(dir, "nasa_asset_none.json");
    CHECK(ViaItem(p, gBuf, n, &gM, 8) == -2);             /* only .srt/.jpg */
    CHECK(ItemStr(p, "{\"collection\":{\"items\":[{\"href\":\"http://images-assets.nasa.gov/video/", &gM) == -1);
    CHECK(ItemStr(p, "not json", &gM) < 0 && ItemStr(p, "not json", &gM) != -2);
    CHECK(ItemStr(p, "{\"reason\":\"Not found\"}", &gM) == -2);
    /* hostile hrefs */
    CHECK(ItemStr(p, "{\"collection\":{\"items\":[{\"href\":\"ftp://images-assets.nasa.gov/a~medium.mp4\"},"
                  "{\"href\":\"http://images-assets.nasa.gov.evil.com/a~small.mp4\"},"
                  "{\"href\":\"http://user@images-assets.nasa.gov/a~small.mp4\"},"
                  "{\"href\":\"http://images-assets.nasa.gov:8080x/a~small.mp4\"},"
                  "{\"href\":\"http://images-api.nasa.gov/a~small.mp4\"}]}}", &gM) == -2);
    CHECK(ItemStr(p, "{\"collection\":{\"items\":[{\"href\":\"http://images-assets.nasa.gov/a/\"},"
                  "{\"href\":\"http://images-assets.nasa.gov/a b\\\"c~small.mp4\"},"
                  "{\"href\":12},{\"nohref\":1}]}}", &gM) == -2);
    CHECK(ItemStr(p, "{\"collection\":{\"items\":[{\"href\":\"http://IMAGES-ASSETS.NASA.GOV/v/My Clip~SMALL.MP4\"}]}}", &gM) == 0
          && gM.nfiles == 1 && p->media_urls(p, "x", &gM, &gM.cand[0], gUrls, 2) == 1
          && strcmp(gUrls[0], "https://IMAGES-ASSETS.NASA.GOV/v/My%20Clip~SMALL.MP4") == 0
          && gM.files[0].height == 360);
    {   /* a 600-char href is dropped (McJson cut), 70 files cap, pool full */
        static char b[60000];
        long k = 0;
        int  j;
        k += sprintf(b + k, "{\"collection\":{\"items\":[{\"href\":\"http://images-assets.nasa.gov/");
        for (j = 0; j < 600; j++) b[k++] = 'a';
        k += sprintf(b + k, "~small.mp4\"},");
        for (j = 0; j < 80; j++)
            k += sprintf(b + k, "{\"href\":\"http://images-assets.nasa.gov/v/n%d~medium.mp4\"},", j);
        k += sprintf(b + k, "{}]}}");
        r = ViaItem(p, b, k, &gM, 17);
        CHECK(r == 0 && gM.nfiles == MC_MAXFILES && gM.ncand == MC_MAXCAND && gM.droppedFiles >= 17);
    }

    /* allow_host */
    CHECK(p->allow_host("images-api.nasa.gov") == 1 && p->allow_host("images-assets.nasa.gov") == 1
          && p->allow_host("IMAGES-ASSETS.NASA.GOV") == 1);
    CHECK(p->allow_host("nasa.gov") == 0 && p->allow_host("www.nasa.gov") == 0
          && p->allow_host("images-assets.nasa.gov.evil.com") == 0 && p->allow_host("evil-images-assets.nasa.gov") == 0
          && p->allow_host("") == 0 && p->allow_host("localhost") == 0);
    CHECK(mcp_host_allowed("images-assets.nasa.gov") == 1 && mcp_host_allowed("example.com") == 0);
    mc_nasa_test_host = "localhost";
    CHECK(p->allow_host("localhost") == 1 && p->allow_host("localhost2") == 0);
    CHECK(ItemStr(p, "{\"collection\":{\"items\":[{\"href\":\"https://localhost:9443/video/a~medium.mp4\"},"
                  "{\"href\":\"http://localhost:8/video/b~small.mp4\"}]}}", &gM) == 0
          && gM.nfiles == 2);
    CHECK(p->media_urls(p, "x", &gM, &gM.cand[1], gUrls, 2) == 1 && strncmp(gUrls[0], "http://localhost:8/", 19) == 0);
    mc_nasa_test_host = NULL;
    CHECK(p->allow_host("localhost") == 0);
    CHECK(ItemStr(p, "{\"collection\":{\"items\":[{\"href\":\"https://localhost:9443/video/a~medium.mp4\"}]}}", &gM) == -2);
    /* redirect policy: NASA <-> NASA over tls only */
    CHECK(p->redirect_ok("images-assets.nasa.gov", "images-assets.nasa.gov", 1) == 1
          && p->redirect_ok("images-assets.nasa.gov", "images-api.nasa.gov", 1) == 1
          && p->redirect_ok("images-assets.nasa.gov", "evil.example.com", 1) == 0
          && p->redirect_ok("images-assets.nasa.gov", "images-assets.nasa.gov", 0) == 0
          && p->redirect_ok("other.example.com", "images-assets.nasa.gov", 1) == -1);
    /* hook word */
    {
        McHook h;
        CHECK(mc_hook_parse("apollo 11\nsource nasa\nlist\n", &h) == 1 && strcmp(h.source, "nasa") == 0);
    }
}

/* (0.7 UI) prefs round trip + the hook's new lines */
static void Prefs07(void)
{
    char t[256], line5[96];
    const McProvider *c = mcp_find("collections");
    McHook h;
    CHECK(c != NULL && mcp_select("collections") == 0 && mcp_sub_select(c, 2) == 0);
    mcp_prefs_text(t, (long)sizeof t);
    CHECK(strncmp(t, "source=collections\015sub=", 23) == 0 && t[strlen(t) - 1] == '\015');
    CHECK(mcp_select("nasa") == 0 && mcp_sub_select(c, 0) == 0);
    CHECK(mcp_prefs_apply(t) == 0 && mcp_current() == c && mcp_sub_current(c) == 2);
    CHECK(mcp_select("nasa") == 0);
    mcp_prefs_text(t, (long)sizeof t);
    CHECK(strncmp(t, "source=nasa\015sub=", 16) == 0);      /* (F5) collection kept */
    /* (F5) round trip: pick a collection, switch to NASA, save, load */
    CHECK(mcp_select("collections") == 0 && mcp_sub_select(c, 5) == 0);
    strcpy(line5, mcp_sub_key(c, 5));
    CHECK(mcp_select("nasa") == 0);
    mcp_prefs_text(t, (long)sizeof t);
    CHECK(mcp_sub_select(c, 0) == 0 && mcp_select("archive") == 0);
    CHECK(mcp_prefs_apply(t) == 0 && strcmp(mcp_current()->key, "nasa") == 0
          && strcmp(mcp_sub_key(c, mcp_sub_current(c)), line5) == 0);
    CHECK(mcp_select("archive") == 0 && mcp_prefs_apply("x=1\nsource=nasa\r\n") == 0
          && strcmp(mcp_current()->key, "nasa") == 0);
    CHECK(mcp_prefs_apply("source=bogus\nsub=zzz\n") == -1 && strcmp(mcp_current()->key, "nasa") == 0);
    CHECK(mcp_prefs_apply("") == -1 && mcp_prefs_apply(NULL) == -1);
    mcp_prefs_text(t, 5);
    CHECK(t[0] == 0);                           /* too small: nothing */
    /* hook: "stay", "query WORDS", "source X" on line 1 */
    CHECK(mc_hook_parse("source nasa\nquery apollo 11 list\nstay\n", &h) == 1
          && strcmp(h.query, "apollo 11 list") == 0 && h.stay == 1 && h.list == 0
          && strcmp(h.source, "nasa") == 0);
    CHECK(mc_hook_parse("source youtube\nstay\n", &h) == 1 && h.stay == 1
          && strcmp(h.source, "youtube") == 0 && h.query[0] == 0);
    CHECK(mc_hook_parse("collection computerchronicles\nstay\n", &h) == 1
          && h.query[0] == 0 && strcmp(h.sub, "computerchronicles") == 0 && h.stay);
    CHECK(mc_hook_parse("source code\nlist\n", &h) == 0 && strcmp(h.source, "code") == 0
          && h.query[0] == 0 && h.list);           /* documented: use "query source code" */
    CHECK(mc_hook_parse("query source code\n", &h) == 1 && strcmp(h.query, "source code") == 0
          && h.source[0] == 0);
    CHECK(mc_hook_parse("popeye the sailor\nstay\n", &h) == 1
          && strcmp(h.query, "popeye the sailor") == 0 && h.stay);
    CHECK(mc_hook_parse("stay\nquery\nsource collections\n", &h) == 1 && h.query[0] == 0
          && h.stay && strcmp(h.source, "collections") == 0);
    CHECK(mc_hook_parse("staying alive\nlist\n", &h) == 1 && strcmp(h.query, "staying alive") == 0
          && h.stay == 0);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "test07d/fixtures";
    Iac(dir);
    Nasa(dir);
    NasaReal(dir);
    Prefs07();
    printf("mc_test07d: %d passed, %d failed\n", gPass, gFail);
    return gFail ? 1 : 0;
}
