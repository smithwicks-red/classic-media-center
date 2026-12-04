/*
    mc_test07c.c -- (0.7c) host test of the YouTube provider (mc_prov_yt.c),
    the McJson long-string sink and deepSkip, against REAL answers recorded
    on the OS 9 VM (test07c/fixtures). Expected values come from Python's
    json module (gen_expect.py -> EXPDIR). No network, no Mac headers. C89.
        mc_test07c FIXDIR EXPDIR
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mc_provider.h"

static int gPass = 0, gFail = 0;
#define CHECK(c) do { if (c) gPass++; else { gFail++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static char gBuf[400000];
static char gExp[40000];
static unsigned char gHead[1500000];   /* 18b: 1.33 MB moov */
static McSearch gS;
static McMeta gM;
static char gPool[MCP_UPOOL];
static char gUrls[MC_MAXATTEMPT][MC_URLMAX];
static const char *gFix, *gExpDir;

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
    ((char *)dst)[n] = 0;
    return n;
}

/* stream a (possibly 3 MB) fixture through the search parser in chunks
   of csz bytes: bounded memory, as on the Mac */
static int SearchFile(const McProvider *p, const char *name, long csz, long *total)
{
    char path[512], chunk[4096];
    FILE *f;
    long n;
    int  bad = 0;
    sprintf(path, "%s/%s", gFix, name);
    f = fopen(path, "rb");
    if (f == NULL) { printf("cannot read %s\n", path); exit(2); }
    if (csz > (long)sizeof chunk) csz = (long)sizeof chunk;
    p->search_begin(&gS);
    gS.prov = p->id;
    *total = 0;
    while ((n = (long)fread(chunk, 1, (size_t)csz, f)) > 0)
    {
        *total += n;
        if (!bad && p->search_feed(&gS, chunk, n) != 0) bad = 1;
    }
    fclose(f);
    if (bad) return -9;
    return p->search_end(&gS);
}

static int ItemBuf(const McProvider *p, const char *b, long n, long csz)
{
    long i;
    mcp_item_begin(p, &gM, gPool, (long)sizeof gPool);
    for (i = 0; i < n; i += csz)
        if (p->item_feed(&gM, b + i, n - i < csz ? n - i : csz) != 0) return -9;
    return p->item_end(&gM);
}

/* replace every a by b in buf (cap bytes), new length */
static long Replace(char *buf, long n, long cap, const char *a, const char *b)
{
    long la = (long)strlen(a), lb = (long)strlen(b), i = 0;
    while (i + la <= n)
    {
        if (memcmp(buf + i, a, (size_t)la) == 0)
        {
            if (n + lb - la > cap) return n;
            memmove(buf + i + lb, buf + i + la, (size_t)(n - i - la));
            memcpy(buf + i, b, (size_t)lb);
            n += lb - la;
            i += lb;
        }
        else i++;
    }
    return n;
}

/* line k (0-based) of the expectation file, into out */
static void ExpLine(int k, char *out, long cap)
{
    const char *s = gExp;
    long n = 0;
    while (k > 0 && *s) { if (*s++ == '\n') k--; }
    while (s[n] && s[n] != '\n' && n < cap - 1) { out[n] = s[n]; n++; }
    out[n] = 0;
}

static void CheckSearch(const McProvider *yt, const char *name, long csz)
{
    char fn[80], line[1200], tok[1200], want[300];
    long total;
    int  r, i, nexp, ok = 1;
    sprintf(fn, "exp_%s.txt", name);
    ReadTo(gExpDir, fn, gExp, (long)sizeof gExp);
    ExpLine(0, line, (long)sizeof line);
    nexp = atoi(line);
    ExpLine(1, tok, (long)sizeof tok);
    sprintf(fn, "%s.json", name);
    {   /* the search request first: page 2's token is kept for its words */
        static McReq rq1;
        memset(&rq1, 0, sizeof rq1);
        CHECK(yt->search_req(yt, "popeye cartoon", 0, 1, &rq1) == 0);
    }
    r = SearchFile(yt, fn, csz, &total);
    printf("  %s: %ld bytes in %ld-byte chunks -> %d hits (python %d), more=%d, token %ld chars\n",
           name, total, csz, r, nexp, gS.more, (long)strlen(tok));
    CHECK(r == nexp && gS.count == nexp);
    CHECK(gS.more == 1 && tok[0] != 0);
    for (i = 0; i < gS.count && i < nexp; i++)
    {
        char *a, *b, *c;
        ExpLine(2 + i, line, (long)sizeof line);
        a = strchr(line, '\t'); b = a ? strchr(a + 1, '\t') : NULL; c = b ? strchr(b + 1, '\t') : NULL;
        if (!a || !b || !c) { ok = 0; break; }
        *a = *b = *c = 0;
        if (strcmp(gS.hits[i].identifier, line) != 0 || gS.hits[i].dur_s != atol(a + 1)) ok = 0;
        if (strcmp(b + 1, "*") != 0 && strcmp(gS.hits[i].title, b + 1) != 0) ok = 0;
        if (strcmp(mc_yt_hit_published(i), c + 1) != 0) ok = 0;
        if (gS.hits[i].author[0] == 0) ok = 0;
        if (!ok) { printf("  hit %d: %s %ld [%s] [%s] vs %s\n", i, gS.hits[i].identifier,
                          gS.hits[i].dur_s, gS.hits[i].title, mc_yt_hit_published(i), line); break; }
    }
    CHECK(ok);
    /* the next page's request carries exactly that token */
    {
        static McReq rq;
        memset(&rq, 0, sizeof rq);
        CHECK(yt->search_req(yt, "popeye cartoon", 0, 2, &rq) == 0);
        sprintf(want, "\"continuation\":\"");
        CHECK(rq.body != NULL && strstr(rq.body, want) != NULL
              && strncmp(strstr(rq.body, want) + strlen(want), tok, strlen(tok)) == 0
              && strstr(rq.body, "\"query\"") == NULL);
    }
}

static int MoovHead(const char *name, int level, McAvcInfo *info, char *msg)
{
    long n = ReadTo(gFix, name, gHead, (long)sizeof gHead), off, msz;
    int  found;
    off = ((long)gHead[0] << 24) | ((long)gHead[1] << 16) | ((long)gHead[2] << 8) | gHead[3];
    if (memcmp(gHead + 4, "ftyp", 4) != 0 || off <= 0 || off > 256) return -98;
    msz = ((long)gHead[off] << 24) | ((long)gHead[off + 1] << 16)
          | ((long)gHead[off + 2] << 8) | gHead[off + 3];
    if (memcmp(gHead + off + 4, "moov", 4) != 0 || msz + off > (long)sizeof gHead) return -99;
    memset(gHead + n, 0, (size_t)(msz + off - n));
    printf("  %s: moov at %ld, %ld bytes (head %ld, zero-padded)\n", name, off, msz, n);
    mc_set_decoder_level(level);
    found = mc_avc_profile(gHead + off, msz, info);
    return mc_avc_verdict(info, found, msg, 300);
}

static unsigned long gNow = 1000;
static unsigned long FakeClock(void) { return gNow; }

static void Ev(void *u, const McJson *j, int kind, const char *v, long n)
{
    long *cnt = (long *)u;
    (void)j; (void)v; (void)n;
    if (kind == MC_J_STR) cnt[0]++;
    if (kind == MC_J_STR && j->lsink != NULL && j->lsinkLen > cnt[1]) cnt[1] = j->lsinkLen;
}

int main(int argc, char **argv)
{
    const McProvider *yt;
    static McReq rq;
    static McCand rc;
    char msg[300], line[2200];
    long n, cnt[2];
    int  r, i;
    McAvcInfo info;
    McJson j;
    static char deep[400], sink[64];

    gFix = argc > 1 ? argv[1] : "test07c/fixtures";
    gExpDir = argc > 2 ? argv[2] : "/tmp";
    CHECK(mcp_register(&mc_prov_peertube) >= 0);
    CHECK(mcp_register(&mc_prov_youtube) >= 0);
    CHECK(mcp_select("youtube") == 0);
    yt = mcp_current();
    CHECK(yt == &mc_prov_youtube && yt->id == MCP_ID_YOUTUBE);
    CHECK((yt->flags & (MCP_F_HTTPS | MCP_F_VIA_PROXY | MCP_F_EXPIRING))
          == (MCP_F_HTTPS | MCP_F_VIA_PROXY | MCP_F_EXPIRING));
    CHECK(sizeof(McMeta) < 32000UL);
    printf("sizeof McJson %lu, McSearch %lu, McMeta %lu, McReq %lu\n",
           (unsigned long)sizeof(McJson), (unsigned long)sizeof(McSearch),
           (unsigned long)sizeof(McMeta), (unsigned long)sizeof(McReq));

    /* ---- 1. McJson: deepSkip and the long-string sink ---- */
    for (i = 0; i < 30; i++) deep[i] = '[';
    strcpy(deep + 30, "\"x\"");
    for (i = 0; i < 30; i++) deep[33 + i] = ']';
    deep[63] = 0;
    cnt[0] = cnt[1] = 0;
    mc_json_init(&j, Ev, cnt);
    CHECK(mc_json_feed(&j, deep, (long)strlen(deep)) == -1);      /* archive.org rule */
    mc_json_init(&j, Ev, cnt);
    j.deepSkip = 1;
    strcpy(line, "{\"a\":");
    strcat(line, deep);
    strcat(line, ",\"b\":\"ok\",\"c\":[1,{\"d\":\"]}\\\"[{\"}]}");
    CHECK(mc_json_feed(&j, line, (long)strlen(line)) == 0 && mc_json_finish(&j) == 0);
    CHECK(cnt[0] == 2);              /* "ok" and "]}\"[{" seen; "x" (too deep) not */
    /* sink: a 300-char string arrives whole; one longer than the sink is flagged */
    cnt[0] = cnt[1] = 0;
    mc_json_init(&j, Ev, cnt);
    j.lsink = gUrls[0];
    j.lsinkMax = MC_URLMAX;
    strcpy(line, "[\"");
    for (i = 0; i < 1500; i++) line[2 + i] = (char)('a' + i % 26);
    strcpy(line + 1502, "\"]");
    CHECK(mc_json_feed(&j, line, (long)strlen(line)) == 0 && mc_json_finish(&j) == 0);
    CHECK(cnt[1] == 1500 && strncmp(gUrls[0], line + 2, 1500) == 0 && gUrls[0][1500] == 0);
    CHECK(j.truncated == 1);
    mc_json_init(&j, Ev, cnt);
    j.lsink = sink;
    j.lsinkMax = (long)sizeof sink;
    CHECK(mc_json_feed(&j, line, (long)strlen(line)) == 0 && j.lsinkLen == (long)sizeof sink);

    /* ---- 2. request bodies = the ones the VM sent, byte for byte ---- */
    mc_yt_cfg_reset();
    memset(&rq, 0, sizeof rq);
    CHECK(yt->item_req(yt, "1NlPCBFgzSY", &rq) == 0);
    n = ReadTo(gFix, "id1_body_and.json", gBuf, (long)sizeof gBuf);
    while (n > 0 && (gBuf[n - 1] == '\n' || gBuf[n - 1] == '\r')) gBuf[--n] = 0;
    CHECK(rq.body != NULL && rq.bodyLen == n && memcmp(rq.body, gBuf, (size_t)n) == 0);
    CHECK(strcmp(rq.url, "https://www.youtube.com/youtubei/v1/player?prettyPrint=false") == 0);
    CHECK(strcmp(rq.headers, "Content-Type: application/json\015\012X-YouTube-Client-Name: 3\015\012"
                 "X-YouTube-Client-Version: 21.26.364\015\012") == 0);
    CHECK(strcmp(rq.ua, "com.google.android.youtube/21.26.364 (Linux; U; Android 11) gzip") == 0);
    CHECK(yt->item_req(yt, "bad id\"x", &rq) == -1);
    memset(&rq, 0, sizeof rq);
    CHECK(yt->search_req(yt, " popeye cartoon ", 0, 1, &rq) == 0);
    n = ReadTo(gFix, "b_web.json", gBuf, (long)sizeof gBuf);
    while (n > 0 && (gBuf[n - 1] == '\n' || gBuf[n - 1] == '\r')) gBuf[--n] = 0;
    CHECK(rq.bodyLen == n && memcmp(rq.body, gBuf, (size_t)n) == 0);
    CHECK(strstr(rq.headers, "X-YouTube-Client-Name: 1\015\012") != NULL
          && strstr(rq.ua, "Chrome/138") != NULL && strcmp(rq.logq, "popeye cartoon") == 0);
    CHECK(strstr(rq.url, "/youtubei/v1/search?prettyPrint=false") != NULL);
    memset(&rq, 0, sizeof rq);
    CHECK(yt->search_req(yt, "say \"hi\" \\ now", 0, 1, &rq) == 0
          && strstr(rq.body, "\"query\":\"say \\\"hi\\\" \\\\ now\"}") != NULL);
    CHECK(yt->search_req(yt, "   ", 0, 1, &rq) == -1);
    CHECK(mcp_host_allowed("www.youtube.com") == 1 && mcp_host_allowed("evil.example") == 0);

    /* ---- 3. search: WEB (the real path) and the ANDROID fallback ---- */
    mc_yt_forget();
    CheckSearch(yt, "yt_s_web", 1);
    CheckSearch(yt, "yt_s_web", 4096);
    CHECK(gS.numFound > 1000 && strcmp(gS.hits[0].identifier, "74cnCRclywg") == 0);
    CHECK(strcmp(gS.hits[0].author, "BlimeyTV | Restored Classic Movies") == 0
          && gS.hits[0].dur_s == 376);
    CHECK(strcmp(mc_yt_hit_views(0), "49,007 views") == 0
          && strcmp(mc_yt_hit_published(0), "6 days ago") == 0);
    CHECK(strstr(gS.hits[0].title, "Parlez Vous Woo (1956) ? - Refurbished") != NULL);
    CheckSearch(yt, "yt_s_and_v", 4096);
    CheckSearch(yt, "yt_s_and_c", 1000);
    /* a continuation answer in the WEB shape (yt-dlp: NEEDS-GUEST) */
    mc_yt_forget();
    strcpy(gBuf, "{\"onResponseReceivedCommands\":[{\"appendContinuationItemsAction\":"
           "{\"continuationItems\":[{\"itemSectionRenderer\":{\"contents\":[{\"videoRenderer\":"
           "{\"videoId\":\"abcdefghijk\",\"title\":{\"runs\":[{\"text\":\"Page two\"}]},"
           "\"ownerText\":{\"runs\":[{\"text\":\"Chan\"}]},\"lengthText\":{\"simpleText\":\"1:02:03\"}}},"
           "{\"videoRenderer\":{\"videoId\":\"livelivel01\",\"title\":{\"runs\":[{\"text\":\"Live\"}]}}}]}},"
           "{\"continuationItemRenderer\":{\"continuationEndpoint\":{\"continuationCommand\":"
           "{\"token\":\"T2TOKEN\"}}}}]}}]}");
    memset(&rq, 0, sizeof rq);
    CHECK(yt->search_req(yt, "x", 0, 1, &rq) == 0);
    yt->search_begin(&gS);
    CHECK(yt->search_feed(&gS, gBuf, (long)strlen(gBuf)) == 0 && yt->search_end(&gS) == 1);
    CHECK(strcmp(gS.hits[0].title, "Page two") == 0 && gS.hits[0].dur_s == 3723 && gS.more == 1);
    CHECK(yt->search_req(yt, "x", 0, 2, &rq) == 0 && strstr(rq.body, "\"continuation\":\"T2TOKEN\"}") != NULL);
    CHECK(yt->search_req(yt, "y", 0, 2, &rq) == 0 && strstr(rq.body, "\"query\":\"y\"") != NULL);
    yt->search_begin(&gS);
    CHECK(yt->search_feed(&gS, "{\"error\":{\"code\":400}}", 22) == 0 && yt->search_end(&gS) == -1);
    yt->search_begin(&gS);
    CHECK(yt->search_feed(&gS, "{\"contents\":[", 13) == 0 && yt->search_end(&gS) == -1);

    /* ---- 4. player answers ---- */
    mc_yt_forget();
    mc_set_cpu(0, 0L);
    n = ReadTo(gFix, "id1_pl_and.json", gBuf, (long)sizeof gBuf);
    ReadTo(gExpDir, "exp_id1_pl_and.txt", gExp, (long)sizeof gExp);
    r = ItemBuf(yt, gBuf, n, 7);
    ExpLine(1, line, (long)sizeof line);
    printf("  id1_pl_and: r=%d files=%d url %ld chars (python %ld) pool %ld\n", r, gM.nfiles,
           (long)strlen(mcp_pool_get(&gM, gM.files[0].uoff)), (long)strlen(line), gM.upoolLen);
    CHECK(r == 0 && gM.nfiles == 1 && gM.ncand == 1);
    CHECK(strcmp(mcp_pool_get(&gM, gM.files[0].uoff), line) == 0 && strlen(line) == 1129);
    CHECK(gM.files[0].itag == 18 && gM.files[0].width == 480 && gM.files[0].height == 360);
    CHECK(gM.dur_s == 369 && strcmp(gM.title, "Popeye The Sailor - The Paneless Window Washer (1937)") == 0
          && strcmp(gM.author, "Cult Cinema Classics") == 0);
    CHECK(strcmp(gM.files[0].name, "1NlPCBFgzSY-18.mp4") == 0 && strcmp(gM.files[0].format, "h.264") == 0
          && strcmp(gM.files[0].codec, "avc1") == 0 && strcmp(gM.files[0].title, "360p") == 0
          && gM.files[0].kbps == 534 && gM.files[0].size == 0);
    {
        char host[120];
        const char *u = mcp_pool_get(&gM, gM.files[0].uoff) + 8;
        long k = 0;
        while (u[k] != '/' && k < 119) { host[k] = u[k]; k++; }
        host[k] = 0;
        CHECK(strstr(host, ".googlevideo.com") != NULL && mcp_host_allowed(host) == 1);
        CHECK(mcp_host_allowed("rr9---sn-other.googlevideo.com") == 0);
    }
    CHECK(yt->media_urls(yt, "1NlPCBFgzSY", &gM, &gM.cand[0], gUrls, MC_MAXATTEMPT) == 1
          && strcmp(gUrls[0], line) == 0);
    /* whole answer at once: same */
    r = ItemBuf(yt, gBuf, n, n);
    CHECK(r == 0 && strcmp(mcp_pool_get(&gM, gM.files[0].uoff), line) == 0);

    n = ReadTo(gFix, "id1_pl_and2.json", gBuf, (long)sizeof gBuf);
    ReadTo(gExpDir, "exp_id1_pl_and2.txt", gExp, (long)sizeof gExp);
    ExpLine(1, line, (long)sizeof line);
    r = ItemBuf(yt, gBuf, n, 4096);
    CHECK(r == 0 && gM.nfiles == 1 && gM.files[0].width == 640 && gM.dur_s == 2632
          && strcmp(mcp_pool_get(&gM, gM.files[0].uoff), line) == 0 && strlen(line) == 1120);

    n = ReadTo(gFix, "id1_pl_avr60.json", gBuf, (long)sizeof gBuf);
    r = ItemBuf(yt, gBuf, n, 3);
    printf("  id1_pl_avr60: r=%d \"%s\"\n", r, mcp_refusal());
    CHECK(r == MCP_ITEM_REFUSED && gM.nfiles == 0);
    CHECK(strcmp(mcp_refusal(), "YouTube refused this video: Sign in to confirm you're not a bot") == 0);
    n = ReadTo(gFix, "id1_pl_ios.json", gBuf, (long)sizeof gBuf);
    r = ItemBuf(yt, gBuf, n, 4096);
    printf("  id1_pl_ios: r=%d \"%s\"\n", r, mcp_refusal());
    CHECK(r == MCP_ITEM_REFUSED && strcmp(mcp_refusal(), "YouTube refused this video: only SABR streams, no direct file.") == 0);
    CHECK(mcp_refusal_retry() == 15L);                  /* (M70-F4) SABR-only may be temporary */
    n = ReadTo(gFix, "id1_pl_avr60.json", gBuf, (long)sizeof gBuf);
    CHECK(ItemBuf(yt, gBuf, n, 3) == MCP_ITEM_REFUSED && mcp_refusal_retry() == 15L);
    strcpy(gBuf, "{\"playabilityStatus\":{\"status\":\"UNPLAYABLE\",\"reason\":\"Video unavailable\"}}");
    CHECK(ItemBuf(yt, gBuf, (long)strlen(gBuf), 5) == MCP_ITEM_REFUSED
          && mcp_refusal_retry() == 0L);                /* a real "no" is not retried */
    /* (M70-F4) redirect rule: googlevideo node -> node over https only */
    CHECK(yt->redirect_ok != NULL);
    CHECK(yt->redirect_ok("rr2---sn-jpup1xon-gv5s.googlevideo.com", "rr5---sn-5ualdnzl.googlevideo.com", 1) == 1);
    CHECK(yt->redirect_ok("rr2---sn-jpup1xon-gv5s.googlevideo.com", "rr5---sn-5ualdnzl.googlevideo.com", 0) == 0);
    CHECK(yt->redirect_ok("rr2---sn-a.googlevideo.com", "evil.example", 1) == 0);
    CHECK(yt->redirect_ok("rr2---sn-a.googlevideo.com", "evilgooglevideo.com", 1) == 0);
    CHECK(yt->redirect_ok("www.youtube.com", "consent.youtube.com", 1) == -1);
    CHECK(mcp_redirect_allowed("rr2---sn-a.googlevideo.com", "rr9---sn-b.googlevideo.com", 1) == 1);
    CHECK(mcp_redirect_allowed("rr2---sn-a.googlevideo.com", "evil.example", 1) == 0);
    CHECK(mcp_redirect_allowed("archive.org", "ia800000.us.archive.org", 1) == 1);
    strcpy(gBuf, "{\"playabilityStatus\":{\"status\":\"UNPLAYABLE\",\"reason\":\"Video unavailable\"}}");
    CHECK(ItemBuf(yt, gBuf, (long)strlen(gBuf), 5)
          == MCP_ITEM_REFUSED && strstr(mcp_refusal(), ": Video unavailable") != NULL);
    strcpy(gBuf, "{\"playabilityStatus\":{\"status\":\"OK\"},\"streamingData\":{\"formats\":[{\"itag\":18,"
                  "\"signatureCipher\":\"s=x\",\"mimeType\":\"video/mp4\"}]}}");
    CHECK(ItemBuf(yt, gBuf, (long)strlen(gBuf), 9) == MCP_ITEM_REFUSED
          && strstr(mcp_refusal(), "signature") != NULL);
    CHECK(ItemBuf(yt, "{\"x\":1}", 7, 7) == -1);
    CHECK(ItemBuf(yt, "{\"playabilityStatus\":", 21, 7) == -1);

    /* ---- 5. expiring URL: 403 (stale flag) and age -> /player again ---- */
    mc_yt_forget();
    mc_yt_clock = FakeClock;
    gNow = 1000;
    n = ReadTo(gFix, "id1_pl_and.json", gBuf, (long)sizeof gBuf);
    CHECK(ItemBuf(yt, gBuf, n, 4096) == 0);
    rc = gM.cand[0];
    memset(&rq, 0, sizeof rq);
    CHECK(yt->resolve_req(yt, "1NlPCBFgzSY", &gM, &rc, &rq) == 0);        /* fresh */
    gNow += 5L * 3600L;                         /* 5 h: limit = min(5 h, 21540-600 s) */
    CHECK(yt->resolve_req(yt, "1NlPCBFgzSY", &gM, &rc, &rq) == 0);        /* = limit */
    gNow += 1;
    CHECK(yt->resolve_req(yt, "1NlPCBFgzSY", &gM, &rc, &rq) == 1 && strstr(rq.url, "/player?") != NULL);
    n = ReadTo(gFix, "id1_pl_and2.json", gBuf, (long)sizeof gBuf);   /* a "new" answer */
    for (i = 0; i < n; i += 4096)
        CHECK(yt->resolve_feed(&gM, gBuf + i, n - i < 4096 ? n - i : 4096) == 0);
    CHECK(yt->resolve_end(&gM, &rc) == 0 && rc.uoff != gM.cand[0].uoff - 1);
    CHECK(strcmp(mcp_pool_get(&gM, rc.uoff), line) == 0 && gM.files[0].uoff == rc.uoff
          && gM.cand[0].uoff == rc.uoff);
    CHECK(yt->resolve_req(yt, "1NlPCBFgzSY", &gM, &rc, &rq) == 0);         /* renewed */
    mcp_mark_stale();
    CHECK(yt->resolve_req(yt, "1NlPCBFgzSY", &gM, &rc, &rq) == 1);        /* 403 */
    n = ReadTo(gFix, "id1_pl_avr60.json", gBuf, (long)sizeof gBuf);
    CHECK(yt->resolve_feed(&gM, gBuf, n) == 0 && yt->resolve_end(&gM, &rc) == -1
          && strstr(mcp_refusal(), "not a bot") != NULL);
    CHECK(mcp_take_stale() == 0);
    mc_yt_clock = NULL;

    /* ---- 5b. (M70-F3) 50 renewals of one open item (R3 ren.c): the pool is
       reclaimed each time; every file/cand gets its new URL ---- */
    {
        static char b2[1 << 20];
        long n2 = ReadTo(gFix, "id1_pl_and.json", b2, (long)sizeof b2);
        int  k, ok = 1, ci;
        mc_yt_forget();
        mc_yt_clock = FakeClock;
        gNow = 1000;
        CHECK(ItemBuf(yt, b2, n2, 4096) == 0 && gM.ncand >= 1);
        for (k = 1; k <= 50 && ok; k++)
        {
            rc = gM.cand[0];
            memset(&rq, 0, sizeof rq);
            mcp_mark_stale();
            if (yt->resolve_req(yt, "1NlPCBFgzSY", &gM, &rc, &rq) != 1) ok = 0;
            else if (gM.upoolLen != 0) ok = 0;            /* pool reset at once */
            else
            {
                long i2;
                for (i2 = 0; i2 < n2; i2 += 4096)
                    if (yt->resolve_feed(&gM, b2 + i2, n2 - i2 < 4096 ? n2 - i2 : 4096) != 0) ok = 0;
                if (yt->resolve_end(&gM, &rc) != 0) ok = 0;
            }
            for (ci = 0; ok && ci < gM.ncand; ci++)
                if (gM.cand[ci].uoff == 0 || gM.cand[ci].uoff >= gM.upoolLen
                    || strncmp(mcp_pool_get(&gM, gM.cand[ci].uoff), "https://", 8) != 0) ok = 0;
        }
        printf("  renewals ok=%d (k=%d) pool=%ld\n", ok, k - 1, gM.upoolLen);
        CHECK(ok && k == 51);
        mc_yt_clock = NULL;
    }

    /* ---- 5c. (M70-F3) media URLs only on https + *.googlevideo.com ---- */
    {
        static char b2[1 << 20];
        long n2 = ReadTo(gFix, "id1_pl_and.json", b2, (long)sizeof b2), m2, i2;
        const char *bad[] = { "googlevideo.com\\/", "" };
        (void)bad;
        mc_yt_forget();
        CHECK(ItemBuf(yt, b2, n2, 4096) == 0);             /* the real one passes */
        /* evil host: ".googlevideo.com" -> ".xgooglevideo.com" (suffix lost) */
        m2 = Replace(b2, n2, sizeof b2, ".googlevideo.com", ".xgooglevideo.com");
        CHECK(m2 > n2 && ItemBuf(yt, b2, m2, 4096) == MCP_ITEM_REFUSED);
        printf("  evil host -> %s\n", mcp_refusal());
        CHECK(strstr(mcp_refusal(), "signature") != NULL || strstr(mcp_refusal(), "no direct") != NULL);
        /* http: instead of https: */
        n2 = ReadTo(gFix, "id1_pl_and.json", b2, (long)sizeof b2);
        m2 = Replace(b2, n2, sizeof b2, "https://rr", "http://rr");
        CHECK(m2 < n2 && ItemBuf(yt, b2, m2, 4096) == MCP_ITEM_REFUSED);
        /* bare "googlevideo.com" (no dot before) and another domain */
        n2 = ReadTo(gFix, "id1_pl_and.json", b2, (long)sizeof b2);
        m2 = Replace(b2, n2, sizeof b2, "googlevideo.com", "evil.example");
        CHECK(m2 != n2 && ItemBuf(yt, b2, m2, 4096) == MCP_ITEM_REFUSED);
        /* upper case host is accepted (case-insensitive) */
        n2 = ReadTo(gFix, "id1_pl_and.json", b2, (long)sizeof b2);
        m2 = Replace(b2, n2, sizeof b2, ".googlevideo.com", ".GOOGLEVIDEO.COM");
        CHECK(m2 == n2 && ItemBuf(yt, b2, m2, 4096) == 0);
        (void)i2;
    }

    /* ---- 5d. (M70-F3) media User-Agent: YouTube = the ANDROID player UA ---- */
    mc_yt_cfg_reset();
    CHECK(yt->media_ua != NULL && yt->media_ua() != NULL
          && strncmp(mcp_media_ua(yt), "com.google.android.youtube/", 27) == 0);
    CHECK(strcmp(mcp_media_ua(yt), mc_yt_cfg_get("player_user_agent")) == 0);
    CHECK(mcp_media_ua(&mc_prov_archive) == NULL && mcp_media_ua(&mc_prov_peertube) == NULL);

    /* ---- 6. config file ---- */
    mc_yt_cfg_reset();
    strcpy(gBuf, "# Media Center YouTube\015player_client_version = 22.01.100\015\012"
           "player_user_agent=com.google.android.youtube/22.01.100 (Linux; U; Android 11) gzip\012"
           "\012bogus_key=1\015search_client_version=2.20270101.00.00\015hl=de\015"
           "gl=bad\"quote\015api_base=https://localhost:1234\015");
    CHECK(mc_yt_cfg_text(gBuf, (long)strlen(gBuf)) == 5);
    CHECK(strcmp(mc_yt_cfg_get("player_client_version"), "22.01.100") == 0
          && strcmp(mc_yt_cfg_get("gl"), "US") == 0 && mc_yt_cfg_get("bogus_key") == NULL);
    memset(&rq, 0, sizeof rq);
    CHECK(yt->item_req(yt, "1NlPCBFgzSY", &rq) == 0
          && strstr(rq.body, "\"clientVersion\":\"22.01.100\"") != NULL
          && strstr(rq.body, "\"hl\":\"de\"") != NULL
          && strstr(rq.headers, "X-YouTube-Client-Version: 22.01.100\015\012") != NULL
          && strstr(rq.ua, "22.01.100") != NULL
          && strcmp(rq.url, "https://localhost:1234/youtubei/v1/player?prettyPrint=false") == 0);
    CHECK(mcp_host_allowed("localhost") == 1);
    CHECK(mc_yt_cfg_line("player_sdk=") == 1);
    CHECK(yt->item_req(yt, "1NlPCBFgzSY", &rq) == 0 && strstr(rq.body, "androidSdkVersion") == NULL);
    CHECK(mc_yt_cfg_line("nonsense") == -1 && mc_yt_cfg_line("  # x") == 0 && mc_yt_cfg_line("") == 0);
    mc_yt_cfg_reset();
    CHECK(strcmp(mc_yt_cfg_get("player_client_version"), "21.26.364") == 0);

    /* ---- 7. the itag 18 heads: moov at the front, Main profile ---- */
    r = MoovHead("id1_18_head.bin", 1, &info, msg);
    printf("  id1_18_head: %s\n", msg);
    CHECK(r == MC_PLAY_OK && info.profile == 77 && info.level == 21
          && info.width == 480 && info.height == 360);
    r = MoovHead("id1_18_head.bin", 0, &info, msg);
    CHECK(r != MC_PLAY_OK && info.profile == 77);           /* v15: Baseline only */
    r = MoovHead("id1_18b_head.bin", 1, &info, msg);
    printf("  id1_18b_head: %s\n", msg);
    CHECK(r == MC_PLAY_OK && info.profile == 77 && info.level == 30 && info.height == 360);
    mc_set_cpu(1, 400L);
    r = MoovHead("id1_18_head.bin", 1, &info, msg);
    printf("  id1_18_head on a G3 400: %s (note %d)\n", msg, mc_avc_last_note());
    CHECK(r == MC_PLAY_OK && info.bframes == 1 && mc_avc_last_note() >= MC_FILE_NOTE_STUTTER);   /* (1.0) retune: 640x360 Main+B at 400 MHz predicts ~11 fps painted */
    mc_set_cpu(0, 0L);

    /* ---- 8. archive.org untouched: its provider sends no headers/body ---- */
    CHECK(mcp_select("archive") == 0);
    memset(&rq, 0, sizeof rq);
    CHECK(mcp_current()->search_req(mcp_current(), "popeye", MC_SCOPE_TITLE, 1, &rq) == 0
          && rq.body == NULL && rq.headers == NULL && rq.ua == NULL);

    printf("mc_test07c: %d passed, %d failed\n", gPass, gFail);
    return gFail ? 1 : 0;
}
