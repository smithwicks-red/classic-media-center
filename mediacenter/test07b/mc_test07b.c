/*
    mc_test07b.c -- (0.7b) host test of the PeerTube provider (mc_prov_pt.c)
    against REAL answers recorded on the OS 9 VM (test07b/fixtures/pt_*).
    No network, no Mac headers. C89.   mc_test07b FIXTUREDIR
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mc_provider.h"

static int gPass = 0, gFail = 0;
#define CHECK(c) do { if (c) gPass++; else { gFail++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static char gBuf[300000];
static unsigned char gHead[400000];
static McSearch gS;
static McMeta gM;
static char gPool[MCP_UPOOL];
static char gUrls[MC_MAXATTEMPT][MC_URLMAX];

static long ReadTo(const char *dir, const char *name, void *dst, long cap)
{
    char path[512];
    FILE *f;
    long n;
    sprintf(path, "%s/%s", dir, name);
    f = fopen(path, "rb");
    if (f == NULL) { printf("cannot read %s\n", path); exit(2); }
    n = (long)fread(dst, 1, (size_t)cap - 1, f);
    fclose(f);
    return n;
}

static long ReadText(const char *dir, const char *name)
{
    long n = ReadTo(dir, name, gBuf, (long)sizeof gBuf);
    gBuf[n] = 0;
    return n;
}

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
    mcp_item_begin(p, m, gPool, (long)sizeof gPool);
    for (i = 0; i < n; i += 7)
        if (p->item_feed(m, b + i, n - i < 7 ? n - i : 7) != 0) return -9;
    return p->item_end(m);
}

static int ItemStr(const McProvider *p, const char *s, McMeta *m)
{
    return ViaItem(p, s, (long)strlen(s), m);
}

/* the moov box of a recorded head, zero-padded to its real size (the
   head holds only the first 64 KB of a ~248 KB moov; zero boxes parse) */
static int MoovVerdict(const char *dir, const char *name, int level,
                       McAvcInfo *info, char *msg)
{
    long n = ReadTo(dir, name, gHead, (long)sizeof gHead), msz;
    int  found;
    msz = ((long)gHead[32] << 24) | ((long)gHead[33] << 16)
          | ((long)gHead[34] << 8) | gHead[35];
    if (memcmp(gHead + 36, "moov", 4) != 0 || msz + 32 > (long)sizeof gHead)
        return -99;
    memset(gHead + n, 0, (size_t)(msz + 32 - n));
    mc_set_decoder_level(level);
    found = mc_avc_profile(gHead + 32, msz, info);
    return mc_avc_verdict(info, found, msg, 300);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "test07b/fixtures";
    const McProvider *pt;
    static McReq rq;
    char msg[300];
    long n;
    int  i, r;
    McAvcInfo info;

    /* ---- registry ---- */
    CHECK(mcp_register(&mc_prov_peertube) == 1);
    CHECK(mcp_register(&mc_prov_peertube) == -2);
    pt = mcp_find("PeerTube");
    CHECK(pt == &mc_prov_peertube && pt->id == MCP_ID_PEERTUBE);
    CHECK(mcp_current() == &mc_prov_archive);         /* default stays */
    CHECK(mcp_select("peertube") == 0 && mcp_current() == pt);
    CHECK(mcp_select("archive") == 0 && mcp_current() == &mc_prov_archive);
    CHECK((pt->flags & MCP_F_HTTPS) && !(pt->flags & MCP_F_TEST));
    CHECK(pt->allow_host != NULL && pt->lighter != NULL && pt->resolve_req == NULL);
    {
        McHook h;
        CHECK(mc_hook_parse("popeye\nsource peertube\nlist\n", &h) == 1);
        CHECK(strcmp(h.source, "peertube") == 0 && h.list == 1);
    }

    /* ---- search request ---- */
    CHECK(pt->search_req(pt, "popeye", 0, 1, &rq) == 0);
    CHECK(strcmp(rq.url, "https://sepiasearch.org/api/v1/search/videos?"
                 "search=popeye&start=0&count=25&nsfw=false") == 0);
    CHECK(strcmp(rq.logq, "popeye") == 0 && rq.canned == NULL);
    CHECK(pt->search_req(pt, "  popeye the sailor ", 0, 3, &rq) == 0);
    CHECK(strstr(rq.url, "search=popeye+the+sailor&start=50&count=25") != NULL);
    CHECK(pt->search_req(pt, "   ", 0, 1, &rq) == -1);
    CHECK(pt->search_req(pt, "", 0, 1, &rq) == -1);
    {
        char big[400];
        memset(big, 'a', 300);
        big[300] = 0;
        CHECK(pt->search_req(pt, big, 0, 1, &rq) == -2);
    }
    CHECK(pt->search_req(pt, "c++ & x-men", 0, 1, &rq) == 0
          && strstr(rq.url, "search=c%2B%2B+%26+x-men&") != NULL);
    mc_pt_search_base = "https://localhost:1234";
    CHECK(pt->search_req(pt, "x", 0, 1, &rq) == 0
          && strncmp(rq.url, "https://localhost:1234/api/", 27) == 0);
    mc_pt_search_base = "https://sepiasearch.org";

    /* ---- search answer: the real SepiaSearch fixture ---- */
    n = ReadText(dir, "pt_sepia_search.json");
    CHECK(n == 25381);
    pt->search_req(pt, "popeye", 0, 1, &rq);
    r = ViaSearch(pt, gBuf, n, &gS);
    CHECK(r == 5 && gS.count == 5);
    CHECK(gS.numFound == 38 && gS.more == 1);
    CHECK(strcmp(gS.hits[0].identifier,
                 "video.nstr.no/4ba21e69-2813-4242-b792-1f0301b2350c") == 0);
    CHECK(strcmp(gS.hits[2].identifier,
                 "vod.newellijay.tv/57340f77-6eba-4b6b-af3d-582ac2558149") == 0);
    CHECK(strcmp(gS.hits[0].title, "Popeye the Sailor Meets Ali Baba's Forty Thieves (1937)") == 0);
    CHECK(strcmp(gS.hits[2].title, "Popeye For President (1956)") == 0);
    CHECK(gS.hits[0].dur_s == 1018 && gS.hits[1].dur_s == 1047
          && gS.hits[2].dur_s == 370 && gS.hits[3].dur_s == 961
          && gS.hits[4].dur_s == 956);
    CHECK(strcmp(gS.hits[0].author, "Erik Nordstrom") == 0);   /* o-stroke folded */
    CHECK(strcmp(gS.hits[2].author, "Videos from New Ellijay Television") == 0);
    CHECK(strncmp(gS.hits[1].identifier, "vod.newellijay.tv/", 18) == 0
          && strncmp(gS.hits[3].identifier, "video.nstr.no/", 14) == 0
          && strncmp(gS.hits[4].identifier, "vod.newellijay.tv/", 18) == 0);
    for (i = 0; i < 5; i++)
        CHECK(strlen(gS.hits[i].identifier) < (size_t)MC_IDMAX
              && gS.hits[i].title[0] != 0 && gS.hits[i].author[0] != 0);
    /* page 2 of 38 results: 25+25 >= 38 -> no more */
    pt->search_req(pt, "popeye", 0, 2, &rq);
    CHECK(ViaSearch(pt, gBuf, n, &gS) == 5 && gS.more == 0);
    pt->search_req(pt, "popeye", 0, 1, &rq);
    /* not a SepiaSearch answer / garbage / empty page */
    CHECK(ViaSearch(pt, "{\"error\":\"x\"}", 13, &gS) == -1);
    CHECK(ViaSearch(pt, "<html>", 6, &gS) < 0);
    CHECK(ViaSearch(pt, "{\"total\":0,\"data\":[]}", 21, &gS) == 0 && gS.numFound == 0);
    {   /* nsfw / live hits are dropped; a hit without a usable url falls
           back to account.host */
        const char *j = "{\"total\":4,\"data\":["
            "{\"uuid\":\"aaaaaaaa-1\",\"name\":\"n1\",\"nsfw\":true,\"url\":\"https://h1.example/videos/watch/aaaaaaaa-1\"},"
            "{\"uuid\":\"bbbbbbbb-2\",\"name\":\"live\",\"isLive\":true,\"url\":\"https://h2.example/v/bbbbbbbb-2\"},"
            "{\"uuid\":\"cccccccc-3\",\"name\":\"ok\",\"duration\":9,\"account\":{\"displayName\":\"Acc\",\"host\":\"H3.Example\"},"
            "\"channel\":{\"displayName\":\"Chan\"}},"
            "{\"uuid\":\"dddddddd-4\",\"name\":\"ch\",\"url\":\"https://h4.example:9443/videos/watch/dddddddd-4\","
            "\"channel\":{\"displayName\":\"Chan4\"}}]}";
        CHECK(ViaSearch(pt, j, (long)strlen(j), &gS) == 2);
        CHECK(strcmp(gS.hits[0].identifier, "h3.example/cccccccc-3") == 0
              && strcmp(gS.hits[0].author, "Acc") == 0 && gS.hits[0].dur_s == 9);
        CHECK(strcmp(gS.hits[1].identifier, "h4.example:9443/dddddddd-4") == 0
              && strcmp(gS.hits[1].author, "Chan4") == 0);
    }

    /* ---- item request + allow_host ---- */
    mc_pt_forget_hosts();
    CHECK(!pt->allow_host("vod.newellijay.tv") && !pt->allow_host("archive.org"));
    CHECK(pt->item_req(pt, "vod.newellijay.tv/57340f77-6eba-4b6b-af3d-582ac2558149", &rq) == 0);
    CHECK(strcmp(rq.url, "https://vod.newellijay.tv/api/v1/videos/"
                 "57340f77-6eba-4b6b-af3d-582ac2558149") == 0);
    CHECK(pt->allow_host("vod.newellijay.tv") && pt->allow_host("VOD.Newellijay.TV"));
    CHECK(!pt->allow_host("video.nstr.no") && !pt->allow_host("evil.example")
          && !pt->allow_host("localhost") && !pt->allow_host("newellijay.tv")
          && !pt->allow_host("sepiasearch.org") && !pt->allow_host(""));
    CHECK(pt->item_req(pt, "h4.example:9443/dddddddd-4", &rq) == 0
          && strcmp(rq.url, "https://h4.example:9443/api/v1/videos/dddddddd-4") == 0);
    CHECK(pt->allow_host("h4.example") && !pt->allow_host("h4.example:9443"));
    CHECK(pt->item_req(pt, "noslash", &rq) == -1);
    CHECK(pt->item_req(pt, "/uuid12345", &rq) == -1);
    CHECK(pt->item_req(pt, "host/", &rq) == -1);
    CHECK(pt->item_req(pt, "bad host/57340f77-6eba", &rq) == -1);
    CHECK(pt->item_req(pt, "a/b/57340f77-6eba", &rq) == -1);
    CHECK(pt->item_req(pt, "h.example/..%2f..%2fx12345", &rq) == -1);
    CHECK(pt->item_req(pt, "h.example:80x/57340f77-6eba", &rq) == -1);
    CHECK(!pt->allow_host("bad") && !pt->allow_host("a"));
    for (i = 0; i < 12; i++)                            /* ring of 8 */
    {
        char id[80];
        sprintf(id, "ring%d.example/57340f77-6eba", i);
        CHECK(pt->item_req(pt, id, &rq) == 0);
    }
    CHECK(pt->allow_host("ring11.example") && pt->allow_host("ring4.example")
          && !pt->allow_host("ring3.example") && !pt->allow_host("h4.example"));
    mc_pt_forget_hosts();
    CHECK(!pt->allow_host("ring11.example"));

    /* ---- item answer: the real PeerTube video fixture ---- */
    n = ReadText(dir, "pt_video_popeye_pres.json");
    CHECK(n == 14881);
    for (r = 0; r < 4; r++)       /* G4 1250, G3 400, G3 500, unknown cpu */
    {
        static const int g3[4] = { 0, 1, 1, 0 };
        static const long mhz[4] = { 1250, 400, 500, 0 };
        int fi;
        mc_set_decoder_level(1);
        mc_set_cpu(g3[r], mhz[r]);
        mc_pt_forget_hosts();
        CHECK(pt->item_req(pt, "vod.newellijay.tv/57340f77-6eba-4b6b-af3d-582ac2558149", &rq) == 0);
        CHECK(ViaItem(pt, gBuf, n, &gM) == 0);
        CHECK(gM.prov == MCP_ID_PEERTUBE && gM.nfiles == 4 && gM.droppedFiles == 0);
        CHECK(strcmp(gM.title, "Popeye For President (1956)") == 0
              && strcmp(gM.author, "Videos from New Ellijay Television") == 0
              && gM.dur_s == 370);
        /* server order 1080/720/360/144; HLS streamingPlaylists skipped */
        CHECK(gM.files[0].height == 1080 && gM.files[1].height == 720
              && gM.files[2].height == 360 && gM.files[3].height == 144);
        CHECK(gM.files[0].size == 142862091UL && gM.files[1].size == 62556016UL
              && gM.files[2].size == 25351121UL && gM.files[3].size == 12191001UL);
        CHECK(strcmp(gM.files[2].name, "b94971b4-8fb1-41c6-9dd0-3fff14c6f2de-360.mp4") == 0);
        CHECK(strcmp(gM.files[2].title, "360p") == 0
              && strcmp(gM.files[3].title, "144p") == 0);
        CHECK(strcmp(gM.files[2].format, "h.264") == 0 && strcmp(gM.files[2].codec, "avc1") == 0);
        CHECK(gM.files[2].kbps == 548 && gM.files[3].kbps == 263
              && gM.files[0].kbps == 3088);
        CHECK(gM.files[2].width >= 488 && gM.files[2].width <= 496
              && gM.files[3].width >= 194 && gM.files[3].width <= 202);
        for (fi = 0; fi < 4; fi++)
        {
            const char *u = mcp_pool_get(&gM, gM.files[fi].uoff);
            CHECK(strncmp(u, "https://vod.newellijay.tv/static/web-videos/", 44) == 0);
            CHECK(strstr(u, "streaming-playlists") == NULL && strstr(u, "m3u8") == NULL);
            CHECK(gM.files[fi].hint == MC_HINT_PLAYS && gM.files[fi].state == MC_STATE_HINT);
        }
        CHECK(gM.files[0].key == gM.files[3].key && gM.files[0].skey != gM.files[3].skey);
        CHECK(gM.ncand == 4);
        if (r == 0 || r == 3)   /* G4 / unknown: <=480 tallest first, then smallest up */
            CHECK(gM.cand[0].height == 360 && gM.cand[1].height == 144
                  && gM.cand[2].height == 720 && gM.cand[3].height == 1080);
        else                    /* G3: what plays first (144p), then smallest up */
            CHECK(gM.cand[0].height == 144 && gM.cand[1].height == 360
                  && gM.cand[2].height == 720 && gM.cand[3].height == 1080);
        /* media URL = the file's own fileUrl, one URL */
        CHECK(pt->media_urls(pt, "vod.newellijay.tv/57340f77-6eba-4b6b-af3d-582ac2558149",
                             &gM, &gM.cand[0], gUrls, MC_MAXATTEMPT) == 1);
        CHECK(strcmp(gUrls[0], mcp_pool_get(&gM, gM.cand[0].uoff)) == 0);
        CHECK(strstr(gUrls[0], r == 0 || r == 3 ? "-360.mp4" : "-144.mp4") != NULL);
        /* the item named its host: allowed; nothing else */
        CHECK(pt->allow_host("vod.newellijay.tv") && !pt->allow_host("video.nstr.no"));
        /* G3 lighter: the 144p for any heavier file */
        if (g3[r])
        {
            CHECK(pt->lighter(&gM, 0, mhz[r]) == 3 && pt->lighter(&gM, 2, mhz[r]) == 3);
            CHECK(pt->lighter(&gM, 3, mhz[r]) == -1);
        }
    }
    /* G4 1250: nothing is "lighter" needed but the rule still answers */
    mc_set_cpu(0, 1250);

    /* ---- odd items ---- */
    mc_pt_forget_hosts();
    {
        char big[400], j[2000];
        memset(big, 'u', 300);
        big[300] = 0;
        sprintf(j, "{\"name\":\"Odd\",\"duration\":100,\"aspectRatio\":1.7777,\"account\":{\"displayName\":\"A\"},"
            "\"files\":["
            "{\"fileUrl\":\"https://h.example/%s.mp4\",\"fileDownloadUrl\":\"https://h.example/download/videos/x-480.mp4\","
            "\"size\":1000000,\"resolution\":{\"id\":480,\"label\":\"480p\"}},", big);
        strcat(j,
            "{\"fileUrl\":\"https://h.example/static/web-videos/y-720.webm\",\"size\":5,\"resolution\":{\"id\":720}},"
            "{\"fileUrl\":\"https://h.example/static/web-videos/z-0.mp4\",\"size\":5,\"resolution\":{\"id\":0,\"label\":\"Audio\"}},"
            "{\"fileUrl\":\"ftp://h.example/static/web-videos/w-240.mp4\",\"size\":5,\"resolution\":{\"id\":240}},"
            "{\"fileUrl\":\"http://cdn.example:8080/a/v-240.mp4\",\"size\":2000000,\"resolution\":{\"id\":240,\"label\":\"240p\"}}");
        strcat(j,
            "],\"streamingPlaylists\":[{\"files\":[{\"fileUrl\":\"https://h.example/hls/q-1080-fragmented.mp4\","
            "\"resolution\":{\"id\":1080}}]}]}");
        CHECK(ItemStr(pt, j, &gM) == 0);
        CHECK(gM.nfiles == 2 && gM.droppedFiles == 3);
        CHECK(gM.files[0].height == 480 && gM.files[1].height == 240);
        CHECK(strcmp(gM.files[0].name, "x-480.mp4") == 0);        /* truncated fileUrl -> download URL */
        CHECK(strcmp(mcp_pool_get(&gM, gM.files[1].uoff), "http://cdn.example:8080/a/v-240.mp4") == 0);
        CHECK(gM.files[0].width == 854 && gM.files[0].kbps == 80);
        CHECK(gM.cand[0].height == 480 && gM.cand[1].height == 240);
        CHECK(pt->allow_host("h.example") && pt->allow_host("cdn.example"));
        CHECK(!pt->allow_host("cdn.example:8080"));
    }
    CHECK(ItemStr(pt, "{}", &gM) == -2);
    CHECK(ItemStr(pt, "{\"code\":\"x\"", &gM) == -1);
    CHECK(ItemStr(pt, "not json", &gM) < 0);
    CHECK(ItemStr(pt, "{\"name\":\"HLS only\",\"files\":[]}", &gM) == 0 && gM.nfiles == 0 && gM.ncand == 0);
    /* webVideoFiles (PeerTube 6+) is read like files; both together: no duplicates */
    CHECK(ItemStr(pt, "{\"name\":\"v6\",\"webVideoFiles\":[{\"fileUrl\":\"https://h.example/v-360.mp4\","
                  "\"size\":9,\"resolution\":{\"id\":360}}],\"files\":[{\"fileUrl\":\"https://h.example/v-360.mp4\","
                  "\"size\":9,\"resolution\":{\"id\":360}}]}", &gM) == 0 && gM.nfiles == 1);
    /* pool too small: files dropped, no overflow */
    {
        static char tiny[40];
        long i2;
        mcp_item_begin(pt, &gM, tiny, (long)sizeof tiny);
        n = ReadText(dir, "pt_video_popeye_pres.json");
        for (i2 = 0; i2 < n; i2 += 11)
            pt->item_feed(&gM, gBuf + i2, n - i2 < 11 ? n - i2 : 11);
        CHECK(pt->item_end(&gM) == 0 && gM.nfiles == 0 && gM.droppedFiles == 4);
    }

    /* ---- the moov verdicts of the recorded MP4 heads ---- */
    r = MoovVerdict(dir, "pt_360_head.bin", 0, &info, msg);       /* v15: Baseline only */
    CHECK(r == MC_PLAY_NOT_BASE && info.profile == 100 && strstr(msg, "High profile") != NULL);
    CHECK(info.width == 492 && info.height == 360 && info.fps100 == 2400 && info.bframes == 1);
    r = MoovVerdict(dir, "pt_360_head.bin", 1, &info, msg);       /* 17d */
    CHECK(r == MC_PLAY_OK && info.profile == 100 && info.level == 21);
    r = MoovVerdict(dir, "pt_144_head.bin", 0, &info, msg);
    CHECK(r == MC_PLAY_NOT_BASE && info.profile == 100 && info.level == 11);
    CHECK(info.width == 198 && info.height == 144 && info.fps100 == 2400);
    r = MoovVerdict(dir, "pt_144_head.bin", 1, &info, msg);
    CHECK(r == MC_PLAY_OK && strstr(msg, "High") != NULL);
    /* the G3 budget on the true numbers (24 fps, B-frames) */
    CHECK(mc_g3_verdict(400, 492, 360, 2400, MC_PCLASS_MAIN, 1, NULL) != MC_G3_PLAYS);
    CHECK(mc_g3_verdict(500, 492, 360, 2400, MC_PCLASS_MAIN, 1, NULL) != MC_G3_PLAYS);
    CHECK(mc_g3_verdict(400, 198, 144, 2400, MC_PCLASS_MAIN, 1, NULL) == MC_G3_PLAYS);
    CHECK(mc_g3_verdict(500, 198, 144, 2400, MC_PCLASS_MAIN, 1, NULL) == MC_G3_PLAYS);

    /* ---- (M70-F3) GetHost: a 100-107 character host overflowed bare[100]
       (R3 finding 1); both reproducers must be rejected cleanly (ASan) ---- */
    n = ReadText(dir, "pt_longhost_search.json");
    CHECK(n > 0);
    pt->search_req(pt, "popeye", 0, 1, &rq);
    r = ViaSearch(pt, gBuf, n, &gS);
    printf("  longhost search r=%d count=%d\n", r, gS.count);
    CHECK(gS.count == 0);
    n = ReadText(dir, "pt_longhost_item.json");
    CHECK(n > 0);
    r = ViaItem(pt, gBuf, n, &gM);
    printf("  longhost item r=%d nfiles=%d\n", r, gM.nfiles);
    CHECK(gM.nfiles == 0);

    /* (F10 R10#12) a thumbnailUrl that does not fit McHit.thumb is dropped, thumbnailPath is used */
    {
        static char js[1200];
        char pad[201];
        memset(pad, 'a', 200); pad[200] = 0;
        sprintf(js, "{\"total\":1,\"data\":[{\"uuid\":\"4ba21e69-2813-4242-b792-1f0301b2350c\","
                "\"name\":\"Long thumb\",\"url\":\"https://vod.example/w/abc\",\"duration\":60,"
                "\"thumbnailUrl\":\"https://vod.example/lazy-static/thumbnails/%s.jpg\","
                "\"thumbnailPath\":\"/lazy-static/thumbnails/ok.jpg\","
                "\"account\":{\"name\":\"a\",\"host\":\"vod.example\"}}]}", pad);
        r = ViaSearch(pt, js, (long)strlen(js), &gS);
        printf("  longthumb r=%d count=%d thumb=\"%s\"\n", r, gS.count, gS.count > 0 ? mcpt_thumb(0) : "");
        CHECK(gS.count == 1);
        CHECK(gS.count == 1 && strcmp(mcpt_thumb(0), "/lazy-static/thumbnails/ok.jpg") == 0);
        sprintf(js, "{\"total\":1,\"data\":[{\"uuid\":\"4ba21e69-2813-4242-b792-1f0301b2350c\","
                "\"name\":\"Short thumb\",\"url\":\"https://vod.example/w/abc\",\"duration\":60,"
                "\"thumbnailUrl\":\"https://vod.example/t/s.jpg\","
                "\"thumbnailPath\":\"/lazy-static/thumbnails/ok.jpg\","
                "\"account\":{\"name\":\"a\",\"host\":\"vod.example\"}}]}");
        r = ViaSearch(pt, js, (long)strlen(js), &gS);
        CHECK(gS.count == 1 && strcmp(mcpt_thumb(0), "https://vod.example/t/s.jpg") == 0);
    }

    printf("mc_test07b: %d passed, %d failed\n", gPass, gFail);
    return gFail ? 1 : 0;
}
