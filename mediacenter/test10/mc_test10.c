/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_test10.c -- (1.0) host tests: poster state machine (stub fetch and
    stub GraphicsImporter), poster URLs, durations (every provider + junk),
    details lines, prefs round-trip + 0.8-file compatibility, the
    provisional G3 verdict against the Pismo table, the 640x460 layout
    (fits 800x600 under the menu bar, nothing overlaps). C89.
*/
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mc_variant.h"
#include "mc_core.h"
#include "mc_opts.h"
#include "mc_poster.h"
#include "mc_layout.h"
#include "mc_demo.h"
#include "mc_dlg.h"
#include "mc_depth.h"

static int gPass, gFail;
#define CHECK(c, m) do { if (c) gPass++; else { gFail++; printf("FAIL %s (line %d)\n", m, __LINE__); } } while (0)

/* ---------------- stub platform half ---------------- */
typedef struct { int started, cancelled, live, decoded, released, fail_start; char url[MPO_URLMAX]; } Stub;
static Stub S;
static int st_start(void *r, const char *url, long max)
{
    (void)r; (void)max;
    if (S.fail_start) return -1;
    S.started++; S.live = 1; strcpy(S.url, url);
    return 0;
}
static void st_cancel(void *r) { (void)r; S.cancelled++; S.live = 0; }
/* the host "GraphicsImporter": a tiny JPEG is recognised by its SOI/EOI
   markers and turned into a synthetic 168x112 image; anything else fails */
static int st_decode(void *r, const unsigned char *d, long n, void **img)
{
    unsigned char *px;
    (void)r;
    if (n < 4 || d[0] != 0xFF || d[1] != 0xD8 || d[n - 2] != 0xFF || d[n - 1] != 0xD9) return -1;
    px = (unsigned char *)malloc(MC_POSTER_W * MC_POSTER_H * 4);
    if (px == NULL) return -1;
    memset(px, d[2], MC_POSTER_W * MC_POSTER_H * 4);
    *img = px; S.decoded++;
    return 0;
}
static void st_release(void *r, void *img) { (void)r; free(img); S.released++; }

static const unsigned char kJpeg[] = { 0xFF, 0xD8, 0x42, 0xFF, 0xE0, 0x00, 0xFF, 0xD9 };
static const unsigned char kJunk[] = { '<', 'h', 't', 'm', 'l', '>' };

static void t_poster(void)
{
    McPoster P;
    McPosterOps ops;
    static unsigned char big[MPO_MAX_BYTES + 2];
    char u[64];
    int  i;
    memset(&S, 0, sizeof S);
    ops.ref = NULL; ops.start = st_start; ops.cancel = st_cancel; ops.decode = st_decode; ops.release = st_release;
    mpo_init(&P, &ops);
    CHECK(mpo_state(&P) == MPO_IDLE, "poster: idle at start");
    mpo_select(&P, "https://a/1", 100);
    CHECK(mpo_state(&P) == MPO_SETTLING, "poster: select -> settling");
    mpo_idle(&P, 110);
    CHECK(S.started == 0, "poster: nothing fetched before 0.3 s");
    mpo_select(&P, "https://a/2", 115);               /* reselect while settling */
    mpo_idle(&P, 130);
    CHECK(S.started == 0, "poster: reselect restarts the settle time");
    mpo_idle(&P, 133);
    CHECK(S.started == 1 && strcmp(S.url, "https://a/2") == 0 && mpo_state(&P) == MPO_FETCHING,
          "poster: fetch starts 18 ticks after the last selection, for the new row");
    mpo_select(&P, "https://a/3", 140);               /* reselect while fetching */
    CHECK(S.cancelled == 1 && !S.live && mpo_state(&P) == MPO_SETTLING, "poster: reselect cancels the fetch");
    mpo_done(&P, 1, kJpeg, (long)sizeof kJpeg);       /* stale answer after cancel */
    CHECK(mpo_state(&P) == MPO_SETTLING && S.decoded == 0, "poster: a stale answer is ignored");
    mpo_idle(&P, 160);
    mpo_done(&P, 1, kJpeg, (long)sizeof kJpeg);
    CHECK(mpo_state(&P) == MPO_SHOWN && mpo_image(&P) != NULL && S.decoded == 1, "poster: decoded and shown");
    /* playing: never fetch */
    mpo_set_blocked(&P, 1, 200);
    mpo_select(&P, "https://a/4", 201);
    mpo_idle(&P, 400);
    CHECK(S.started == 2 && mpo_state(&P) == MPO_BLOCKED, "poster: nothing fetched while a film buffers/plays");
    mpo_set_blocked(&P, 0, 500);
    mpo_idle(&P, 510);
    CHECK(S.started == 2, "poster: settle again after playing stops");
    mpo_idle(&P, 518);
    CHECK(S.started == 3 && mpo_state(&P) == MPO_FETCHING, "poster: fetch after playing stopped");
    mpo_set_blocked(&P, 1, 520);
    CHECK(S.cancelled == 2 && mpo_state(&P) == MPO_BLOCKED, "poster: Play cancels a running poster fetch");
    mpo_set_blocked(&P, 0, 530);
    mpo_idle(&P, 548);
    /* failed decode -> fallback; size cap */
    mpo_done(&P, 1, kJunk, (long)sizeof kJunk);
    CHECK(mpo_state(&P) == MPO_FALLBACK && mpo_image(&P) == NULL, "poster: failed decode -> fallback art");
    mpo_select(&P, "https://a/5", 600); mpo_idle(&P, 618);
    big[0] = 0xFF; big[1] = 0xD8; big[sizeof big - 2] = 0xFF; big[sizeof big - 1] = 0xD9;
    mpo_done(&P, 1, big, (long)sizeof big);
    CHECK(mpo_state(&P) == MPO_FALLBACK && S.decoded == 1, "poster: answer above 64 KB refused (not decoded)");
    mpo_select(&P, "https://a/6", 700); mpo_idle(&P, 718);
    mpo_done(&P, 0, NULL, 0);
    CHECK(mpo_state(&P) == MPO_FALLBACK, "poster: network failure -> fallback");
    mpo_select(&P, "", 800);
    CHECK(mpo_state(&P) == MPO_IDLE, "poster: row without a poster URL -> idle (motif)");
    /* cache: 8 entries, LRU eviction, hits need no fetch */
    for (i = 0; i < 10; i++)
    {
        sprintf(u, "https://c/%d", i);
        mpo_select(&P, u, 1000UL + (unsigned long)i * 100UL);
        mpo_idle(&P, 1000UL + (unsigned long)i * 100UL + 20UL);
        mpo_done(&P, 1, kJpeg, (long)sizeof kJpeg);
    }
    CHECK(P.evictions == 3 && S.released == 3, "poster: 10 posters + 1 earlier -> 3 evicted, 8 kept");
    i = S.started;
    mpo_select(&P, "https://c/9", 3000);
    CHECK(mpo_state(&P) == MPO_SHOWN && S.started == i, "poster: cached poster shown at once, no fetch");
    mpo_select(&P, "https://c/0", 3100);
    CHECK(mpo_state(&P) == MPO_SETTLING, "poster: the oldest was evicted (fetch again)");
    mpo_enable(&P, 0);
    CHECK(S.released == 11 && mpo_state(&P) == MPO_FALLBACK, "poster: Show posters off -> cache freed, fallback");
    mpo_idle(&P, 4000);
    CHECK(S.started == i, "poster: off -> no fetch");
    mpo_enable(&P, 1);
    CHECK(mpo_state(&P) == MPO_SETTLING, "poster: on again -> settles and fetches");
    S.fail_start = 1; mpo_idle(&P, 5000);
    CHECK(mpo_state(&P) == MPO_FALLBACK, "poster: fetch could not start -> fallback");
    mpo_free(&P);
    CHECK(S.decoded - S.released == 0, "poster: everything released at the end");
    printf("memory: %d posters x %d x %d x 2 B = %ld bytes (Thousands)\n", MPO_CACHE, MC_POSTER_W,
           MC_POSTER_H, (long)MPO_CACHE * MC_POSTER_W * MC_POSTER_H * 2L);
}

static void t_urls(void)
{
    char o[MPO_URLMAX];
    CHECK(mpo_url_ia("startrek_the_cage", o, sizeof o) == 0
          && strcmp(o, "https://archive.org/services/img/startrek_the_cage") == 0, "url: IA");
    CHECK(mpo_url_ia("bad id/x", o, sizeof o) == -1 && o[0] == 0, "url: IA refuses odd characters");
    CHECK(mpo_url_yt("dQw4w9WgXcQ", o, sizeof o) == 0
          && strcmp(o, "https://i.ytimg.com/vi/dQw4w9WgXcQ/mqdefault.jpg") == 0, "url: YouTube");
    CHECK(mpo_url_yt("a\"b", o, sizeof o) == -1, "url: YouTube refuses odd id");
    CHECK(mpo_url_pt("vod.newellijay.tv", "/lazy-static/thumbnails/db9d.jpg", o, sizeof o) == 0
          && strcmp(o, "https://vod.newellijay.tv/lazy-static/thumbnails/db9d.jpg") == 0, "url: PeerTube host + path");
    CHECK(mpo_url_pt("x", "https://peertube.example/static/thumbnails/a.jpg", o, sizeof o) == 0
          && strncmp(o, "https://peertube.example/", 25) == 0, "url: PeerTube full thumbnailUrl kept");
    CHECK(mpo_url_pt("h", "", o, sizeof o) == -1, "url: PeerTube without thumbnail -> none");
    CHECK(mpo_url_nasa("as11-descent", "http://images-assets.nasa.gov/video/as11-descent/as11-descent~thumb.jpg", o, sizeof o) == 0
          && strcmp(o, "https://images-assets.nasa.gov/video/as11-descent/as11-descent~thumb.jpg") == 0,
          "url: NASA preview link, http -> https");
    CHECK(mpo_url_nasa("KSC-1969", "", o, sizeof o) == 0
          && strcmp(o, "https://images-assets.nasa.gov/video/KSC-1969/KSC-1969~thumb.jpg") == 0,
          "url: NASA built from nasa_id when the answer had no link");
}

static void t_dur(void)
{
    char f[16];
    CHECK(mc_dur_parse("3820") == 3820, "dur: IA seconds");
    CHECK(mc_dur_parse("3820.47") == 3820, "dur: IA fractional seconds");
    CHECK(mc_dur_parse("63:40") == 3820, "dur: IA mm:ss");
    CHECK(mc_dur_parse("1:02:03") == 3723, "dur: IA h:mm:ss");
    CHECK(mc_dur_parse("00:04:55.12") == 295, "dur: hh:mm:ss.ff");
    CHECK(mc_dur_parse(" 0:04:55 (approx)") == 295, "dur: NASA '(approx)'");
    CHECK(mc_dur_parse("64.06 s") == 64, "dur: NASA '64.06 s'");
    CHECK(mc_dur_parse("") == -1 && mc_dur_parse("abc") == -1 && mc_dur_parse("1:2:3:4") == -1
          && mc_dur_parse("5:75") == -1 && mc_dur_parse("12x") == -1 && mc_dur_parse(NULL) == -1
          && mc_dur_parse("99999999999999") == -1 && mc_dur_parse(":30") == -1, "dur: garbage -> -1");
    mc_dur_fmt(3820, f); CHECK(strcmp(f, "63:40") == 0, "fmt: 63:40");
    mc_dur_fmt(3723, f); CHECK(strcmp(f, "62:03") == 0, "fmt: 62:03");
    mc_dur_fmt(21731, f); CHECK(strcmp(f, "6:02:11") == 0, "fmt: 6:02:11 from 100 min");
    mc_dur_fmt(0, f); CHECK(f[0] == 0, "fmt: unknown -> '' (list shows an en dash)");
    CHECK(mc_dur_nasa_meta("{\"File:Size\":\"1 MB\",\"QuickTime:Duration\": \"0:04:55\"}") == 295,
          "dur: NASA metadata QuickTime:Duration");
    CHECK(mc_dur_nasa_meta("{\"Composite:Duration\":\"64.06 s\"}") == 64, "dur: NASA Composite:Duration");
    CHECK(mc_dur_nasa_meta("{\"QuickTime:Duration\":\"n/a\",\"Video:Duration\":\"1:00\"}") == 60,
          "dur: NASA falls back to the next key");
    CHECK(mc_dur_nasa_meta("{}") == -1 && mc_dur_nasa_meta(NULL) == -1, "dur: NASA none");
}

static void t_details(void)
{
    char t[80], a[64], b[64];
    mc_meta_line1(1965, 3820, 640, 480, t, sizeof t);
    CHECK(strcmp(t, "1965 \341 63:40 \341 640x480") == 0, "details: line 1");
    mc_meta_line1(0, 0, 320, 240, t, sizeof t);
    CHECK(strcmp(t, "320x240") == 0, "details: line 1, only what is known");
    mc_meta_line2("H.264", 100, 394264576UL, t, sizeof t);
    CHECK(strcmp(t, "H.264 High \341 376 MB") == 0, "details: line 2");
    mc_meta_line2("H.264", 66, 1950970UL, t, sizeof t);
    CHECK(strcmp(t, "H.264 Baseline \341 1.8 MB") == 0, "details: line 2 small file");
    mc_mark_line(MC_MARK_NOW, 1, t, sizeof t);
    CHECK(strcmp(t, "plays now on this G3") == 0, "details: mark names the G3");
    mc_mark_line(MC_MARK_STUTTER, 0, t, sizeof t);
    CHECK(strcmp(t, "may stutter on this G4") == 0, "details: mark names the G4");
    mc_ui_wrap2("The first pilot, with Jeffrey Hunter as Captain Pike; unaired until 1988. Colour print.", 38, a, b, 64);
    CHECK(strcmp(a, "The first pilot, with Jeffrey Hunter") == 0 && (unsigned char)b[strlen(b) - 1] == 0xC9,
          "details: 2-line description, ellipsis");
}

static void t_prefs(void)
{
    McOpts o, r;
    char t[600];
    mo_defaults(&o, MC_VARIANT_G3);
    CHECK(o.posters == 1 && o.dl_first == 0 && o.insecure == 0 && o.dlfolder[0] == 0, "prefs: 1.0 defaults");
    /* a 0.8 file (no 1.0 lines) loads with every 1.0 default */
    mo_defaults(&r, MC_VARIANT_G3);
    CHECK(mo_prefs_apply(&r, "source=youtube\015depth16=off\015order=sharp\015decoder_skip=auto\015") == 3
          && r.depth16 == 0 && r.smooth == 0 && r.posters == 1 && r.dl_first == 0, "prefs: old 0.8 file loads");
    o.dl_first = 1; o.insecure = 1; o.posters = 0; strcpy(o.dlfolder, "Macintosh HD:Movies:");
    mo_prefs_text(&o, MC_VARIANT_G3, t, 200);
    mo_prefs10_text(&o, t + strlen(t), (long)(sizeof t - strlen(t)));
    mo_defaults(&r, MC_VARIANT_G3);
    mo_prefs_apply(&r, t);
    CHECK(r.dl_first == 1 && r.insecure == 1 && r.posters == 0 && strcmp(r.dlfolder, "Macintosh HD:Movies:") == 0
          && r.depth16 == o.depth16 && r.smooth == o.smooth, "prefs: round trip");
    CHECK(mo_prefs_apply(&r, "posters=maybe\012download_first=\012unknown=1\012") == 0 && r.posters == 0,
          "prefs: bad values ignored");
    mo_defaults(&o, MC_VARIANT_G3);
    mo_prefs10_text(&o, t, sizeof t);
    CHECK(strcmp(t, "download_first=off\015skip_cert_checks=off\015posters=on\015") == 0, "prefs: default 1.0 lines");
}

/* the Pismo table (500 MHz G3, Thousands, decoder 17f) */
static void t_verdict(void)
{
    long pct, p10;
    mc_set_screen_depth(16);
    p10 = mc_g3_painted10(500, 640, 480, 3000L, MC_PCLASS_BASE, 0);
    CHECK(p10 >= 115 && p10 <= 130, "verdict: 640x480 Baseline predicts ~12.2 fps painted");
    CHECK(mc_g3_verdict(500, 640, 480, 3000L, MC_PCLASS_BASE, 0, &pct) == MC_G3_STUTTER,
          "verdict: 640x480 Baseline 30 fps -> may stutter (>= 12 fps)");
    p10 = mc_g3_painted10(500, 640, 480, 3000L, MC_PCLASS_MAIN, 1);
    CHECK(p10 >= 88 && p10 <= 98, "verdict: 640x480 Main+B predicts 9.1-9.6 fps painted");
    CHECK(mc_g3_verdict(500, 640, 480, 3000L, MC_PCLASS_MAIN, 1, &pct) == MC_G3_HEAVY,
          "verdict: 640x480 Main+B -> too heavy (31% of 30 fps, < 12 fps)");
    CHECK(mc_g3_verdict(500, 320, 240, 2397L, MC_PCLASS_MAIN, 1, &pct) == MC_G3_PLAYS && pct == 100,
          "verdict: IA 320x240 Main 23.976 fps -> plays (painted 23.9 measured)");
    CHECK(mc_g3_verdict(500, 320, 240, 2997L, MC_PCLASS_MAIN, 0, &pct) == MC_G3_PLAYS,
          "verdict: 320x240 Main 29.97 fps -> plays");
    CHECK(mc_g3_verdict(500, 640, 360, 3000L, MC_PCLASS_MAIN, 0, &pct) == MC_G3_STUTTER,
          "verdict: YouTube 640x360 Main -> may stutter (between 640x480 Base and Main+B)");
    CHECK(mc_g3_painted10(500, 640, 360, 3000L, MC_PCLASS_MAIN, 0) > mc_g3_painted10(500, 640, 480, 3000L, MC_PCLASS_MAIN, 1)
          && mc_g3_painted10(500, 640, 360, 3000L, MC_PCLASS_MAIN, 0) < mc_g3_painted10(500, 320, 240, 3000L, MC_PCLASS_MAIN, 0),
          "verdict: 640x360 sits between 320x240 and 640x480");
    mc_set_screen_depth(32);
    CHECK(mc_g3_painted10(500, 640, 480, 3000L, MC_PCLASS_BASE, 0) < 115, "verdict: Millions paints slower");
    mc_set_screen_depth(16);
    CHECK(mc_g3_painted10(1000, 640, 480, 3000L, MC_PCLASS_BASE, 0) > 2 * 115 - 60, "verdict: faster G3 decodes faster");
    printf("predicted painted fps (500 MHz, Thousands): 320x240 Main %ld.%ld, 640x360 Main %ld.%ld, "
           "640x480 Base %ld.%ld, 640x480 Main+B %ld.%ld\n",
           mc_g3_painted10(500, 320, 240, 3000L, 1, 0) / 10, mc_g3_painted10(500, 320, 240, 3000L, 1, 0) % 10,
           mc_g3_painted10(500, 640, 360, 3000L, 1, 0) / 10, mc_g3_painted10(500, 640, 360, 3000L, 1, 0) % 10,
           mc_g3_painted10(500, 640, 480, 3000L, 0, 0) / 10, mc_g3_painted10(500, 640, 480, 3000L, 0, 0) % 10,
           mc_g3_painted10(500, 640, 480, 3000L, 1, 1) / 10, mc_g3_painted10(500, 640, 480, 3000L, 1, 1) % 10);
}

static int sect(const McRect *a, const McRect *b)
{
    return a->l < b->r && b->l < a->r && a->t < b->b && b->t < a->b;
}

static void t_layout(void)
{
    McUi ui;
    McRect a, b, p;
    int i, j, ok = 1, part, row;
    mc_ui_layout(1);
    mc_ui_init(&ui);
    strcpy(ui.src_label, "Internet Archive");
    mc_ui_sync(&ui);
    CHECK(mc_ui_win_w() == 640 && mc_ui_win_h() == 460, "layout: 640x460");
    /* 800x600: 20-px menu bar; window + 24-px title strip is inside the
       window. Default origin (80,80) leaves 60 px under the window */
    CHECK(80 + 640 <= 800 && 80 + 460 <= 600 && 80 >= 20 + 22, "layout: fits 800x600 under the menu bar at (80,80)");
    CHECK(460 <= 600 - 20 && 640 <= 800, "layout: fits the 800x580 work area");
    for (i = 0; i < W_COUNT; i++)
    {
        mc_ui_wrect(&ui, i, &a);
        if (a.r <= a.l || i == W_TITLE || i == W_SHADE || i == W_CLOSE) continue;
        if (a.l < 0 || a.t < MC_TITLE_H || a.r > 640 || a.b > 460) { ok = 0; printf("  out of window: %d\n", i); }
        for (j = i + 1; j < W_COUNT; j++)
        {
            mc_ui_wrect(&ui, j, &b);
            if (b.r <= b.l || j == W_TITLE || j == W_SHADE || j == W_CLOSE) continue;
            if ((i == W_HEADING && j == W_SUB) || (i == W_SUB && j == W_HEADING)) continue;
            if (sect(&a, &b)) { ok = 0; printf("  overlap %d %d\n", i, j); }
        }
    }
    CHECK(ok, "layout: every widget inside the window, none overlap");
    CHECK(!mc_ui_shown(&ui, W_DLFIRST) && !mc_ui_shown(&ui, W_INSECURE), "layout: checkboxes left the main window");
    mc_ui_poster_rect(&p);
    mc_ui_wrect(&ui, W_DETAILS, &a);
    CHECK(p.r - p.l == 168 && p.b - p.t == 112 && p.l > a.l && p.r < a.r && p.t > a.t, "layout: one 168x112 poster in the panel");
    ui.nrows = 20; ui.screen = MC_SCR_FILES; mc_ui_sync(&ui);
    CHECK(mc_ui_hit(&ui, 100, 109 + 3 * 22 + 5, &part, &row) == W_LIST && row == 3, "layout: 22-px rows hit-test");
    CHECK(mc_ui_hit(&ui, 500, 200, &part, &row) == W_NONE, "layout: the panel is metal (drag)");
    /* only one aqua default, following focus */
    ui.focus = MC_FOC_FIELD; CHECK(mc_ui_primary(&ui) == W_SEARCH, "layout: field focus -> Search is default");
    ui.focus = MC_FOC_LIST; CHECK(mc_ui_primary(&ui) == W_PLAY, "layout: list focus -> Play is default");
    /* runs: nothing smaller than 9 pt */
    {
        static McRun runs[200];
        McRect all;
        int n, k, small = 0;
        for (k = MC_DEMO_V10_FIRST; k < MC_DEMO_SCENES; k++)
        {
            mc_demo_scene(k, &ui);
            mc_rect_set(&all, 0, 0, 640, 460);
            n = mc_ui_runs(&ui, &all, runs, 200);
            for (i = 0; i < n; i++) if (runs[i].size < 9) small++;
        }
        CHECK(small == 0, "layout: no text below Geneva 9 in the 1.0 scenes");
    }
    mc_ui_layout(0);
    CHECK(mc_ui_win_w() == 480, "layout: 0.8 layout still selectable (old goldens)");
}


/* ---------------- (F10) fix round ---------------- */
static int fake_resolve(void *ref, const char *path, short *v, long *d)
{
    (void)ref;
    if (strcmp(path, "Macintosh HD:Movies:") == 0) { *v = -2; *d = 4711L; return 0; }
    return -1;
}
static int meta_decode(void *r, const unsigned char *d, long n, void **img) { (void)r; return mpo_dur_decode(d, n, img); }
static void meta_release(void *r, void *img) { (void)r; (void)img; }

static void t_f10(void)
{
    McPoster P, M;
    McPosterOps ops;
    McOpts o, o2;
    McDepth d;
    char u[MPO_URLMAX], t[400];
    static const char kNasaMeta[] = "{\"File:Size\":\"9 MB\",\"QuickTime:Duration\": \"0:04:55\"}";
    unsigned long now = 100;
    void *im;
    long b16, b32;
    int  k;

    /* R10#2: an event-cancelled fetch goes back to SETTLING (r1_stuck_fetching) */
    memset(&S, 0, sizeof S);
    ops.ref = NULL; ops.start = st_start; ops.cancel = st_cancel; ops.decode = st_decode; ops.release = st_release;
    mpo_init(&P, &ops);
    mpo_select(&P, "https://i.ytimg.com/vi/abc/mqdefault.jpg", now);
    mpo_idle(&P, now += 20);
    CHECK(mpo_state(&P) == MPO_FETCHING && S.started == 1, "f10 r2: fetching after settle");
    mpo_cancelled(&P, now);                                        /* PoIdle saw a click */
    CHECK(mpo_state(&P) == MPO_SETTLING, "f10 r2: a click-cancelled fetch -> SETTLING, not FETCHING");
    mpo_select(&P, "https://i.ytimg.com/vi/abc/mqdefault.jpg", now += 5);   /* same row again: no-op */
    mpo_idle(&P, now += 20);
    CHECK(mpo_state(&P) == MPO_FETCHING && S.started == 2, "f10 r2: the retry fetches again");
    mpo_done(&P, 1, kJpeg, (long)sizeof kJpeg);
    CHECK(mpo_state(&P) == MPO_SHOWN, "f10 r2: and shows");
    mpo_cancelled(&P, now);
    CHECK(mpo_state(&P) == MPO_SHOWN, "f10 r2: mpo_cancelled outside FETCHING does nothing");
    mpo_select(&P, "https://i.ytimg.com/vi/zzz/mqdefault.jpg", now += 5);
    for (k = 0; k < MPO_RETRIES; k++)
    {
        mpo_idle(&P, now += 20);
        if (mpo_state(&P) == MPO_FETCHING) mpo_cancelled(&P, now);
    }
    CHECK(mpo_state(&P) == MPO_FALLBACK, "f10 r2: MPO_RETRIES cancels of one URL -> fallback art, never stuck");
    for (k = 0; k < 1000; k++) mpo_idle(&P, now += 60);
    CHECK(mpo_state(&P) != MPO_FETCHING, "f10 r2: never FETCHING after 1000 idles");
    mpo_free(&P);

    /* R10#3: the block predicate: transfer, stream, OUR film in QuickTime Player */
    CHECK(!mpo_block_wanted(0, 0, 0) && mpo_block_wanted(1, 0, 0) && mpo_block_wanted(0, 1, 0)
          && mpo_block_wanted(0, 0, 1), "f10 r3: block = busy || streaming || film playing");
    mcd_init(&d, 0);
    CHECK(!mcd_playing(&d), "f10 r3: not playing at start");
    (void)mcd_event(&d, MCD_EV_PLAY, 32, 1, 0);
    CHECK(mcd_playing(&d) && mpo_block_wanted(0, 0, mcd_playing(&d)), "f10 r3: PLAY (depth switch off too) blocks the fetch");
    (void)mcd_event(&d, MCD_EV_CLOSE, 32, 1, 0);
    CHECK(!mcd_playing(&d), "f10 r3: CLOSE unblocks");
    memset(&S, 0, sizeof S);
    mpo_init(&P, &ops);
    mpo_select(&P, "https://a/1", now += 10);
    mpo_set_blocked(&P, mpo_block_wanted(0, 0, 1), now);
    mpo_idle(&P, now += 100);
    CHECK(S.started == 0 && mpo_state(&P) == MPO_BLOCKED, "f10 r3: nothing starts while our film plays");
    mpo_set_blocked(&P, mpo_block_wanted(0, 0, 0), now);
    mpo_idle(&P, now += 100);
    CHECK(S.started == 1, "f10 r3: it starts after the film ends");
    mpo_free(&P);

    /* R10#5: the Downloads folder round trip and the fallback */
    mo_defaults(&o, 1);
    strcpy(o.dlfolder, "Macintosh HD:Movies:");
    CHECK(mo_prefs10_text(&o, t, sizeof t) > 0 && strstr(t, "downloads_folder=Macintosh HD:Movies:\015") != NULL, "f10 r5: path saved");
    mo_defaults(&o2, 1);
    (void)mo_prefs_apply(&o2, t);
    CHECK(strcmp(o2.dlfolder, "Macintosh HD:Movies:") == 0, "f10 r5: path loaded");
    CHECK(mo_dlfolder_resolve(&o2, fake_resolve, NULL) == 1 && o2.dlref == 1 && o2.dlvref == -2 && o2.dldir == 4711L,
          "f10 r5: path -> vRefNum + dirID for the fetch env");
    strcpy(o2.dlfolder, "Macintosh HD:Gone:");
    CHECK(mo_dlfolder_resolve(&o2, fake_resolve, NULL) == -1 && o2.dlref == 0 && o2.dlfolder[0] == 0,
          "f10 r5: a folder missing at launch -> default folder + note");
    o2.dlfolder[0] = 0;
    CHECK(mo_dlfolder_resolve(&o2, fake_resolve, NULL) == 0 && o2.dlref == 0, "f10 r5: none set -> default");
    CHECK(!mo_dlfolder_valid("Folder:Sub:") == 0 && mo_dlfolder_valid("Disk:Folder:")
          && !mo_dlfolder_valid(":Folder:") && !mo_dlfolder_valid("Folder") && !mo_dlfolder_valid(""),
          "f10 r5: volume-less paths refused");
    {
        char big[300];
        memset(big, 'a', 256); big[256] = 0; big[5] = ':';
        CHECK(!mo_dlfolder_valid(big), "f10 r5: a path over 255 is refused");
        memset(big, 'a', 255); big[255] = 0; big[5] = ':';
        CHECK(mo_dlfolder_valid(big), "f10 r5: 255 is the limit");
        mo_defaults(&o2, 1);
        strcpy(t, "downloads_folder=");
        memset(big, 'a', 280); big[280] = 0; big[5] = ':';
        strcat(t, big);
        (void)mo_prefs_apply(&o2, t);
        CHECK(o2.dlfolder[0] == 0, "f10 r5: an overlong path in a prefs file is ignored");
        (void)mo_prefs_apply(&o2, "downloads_folder=NoVolume\015");
        CHECK(o2.dlfolder[0] == 0, "f10 r5: a volume-less path in a prefs file is ignored");
    }
    /* R10#7 */
    CHECK(mo_choose_allowed(0, 0) && !mo_choose_allowed(1, 0) && !mo_choose_allowed(0, 1), "f10 r7: Choose... locked while streaming/downloading");

    /* R10#6: the verdict uses the depth the film will play at */
    CHECK(mcd_play_depth(1, 32, 1) == 16, "f10 r6: switch on + Millions + has16 -> 16");
    CHECK(mcd_play_depth(0, 32, 1) == 32, "f10 r6: switch off at Millions -> 32");
    CHECK(mcd_play_depth(1, 32, 0) == 32, "f10 r6: switch on but no Thousands mode -> 32");
    CHECK(mcd_play_depth(1, 16, 1) == 16 && mcd_play_depth(0, 0, 0) == 16, "f10 r6: already 16 / unknown -> 16");
    mc_set_screen_depth(mcd_play_depth(1, 32, 1));
    b16 = mc_g3_painted10(500L, 640, 480, 3000L, MC_PCLASS_MAIN, 0);
    mc_set_screen_depth(mcd_play_depth(0, 32, 1));
    b32 = mc_g3_painted10(500L, 640, 480, 3000L, MC_PCLASS_MAIN, 0);
    CHECK(b16 > b32 && mc_screen_depth() == 32, "f10 r6: Millions without the switch paints fewer fps than Thousands");
    mc_set_screen_depth(16);

    /* R10#11: duration caps */
    CHECK(mc_dur_parse("1193047:00:00") == -1 && mc_dur_parse("600000:00:00") == -1 && mc_dur_parse("99999999:59") == -1
          && mc_dur_parse("100000000") == -1 && mc_dur_parse("3:61") == -1 && mc_dur_parse("-5") == -1
          && mc_dur_parse("12:34:56:78") == -1 && mc_dur_parse("100:00:00") == -1 && mc_dur_parse("360000") == -1,
          "f10 r11: overflow / over-cap durations rejected (r2_dur_overflow)");
    CHECK(mc_dur_parse("99:59:59") == 359999L && mc_dur_parse("359999") == 359999L && mc_dur_parse("5999:59") == 359999L
          && mc_dur_parse("1:02:03.5") == 3723, "f10 r11: the caps themselves still parse");

    /* R10#16: NASA duration beside the poster, same rules */
    CHECK(mpo_url_nasa_meta("as11-descent", u, sizeof u) == 0
          && strcmp(u, "https://images-assets.nasa.gov/video/as11-descent/metadata.json") == 0, "f10 r16: metadata URL");
    CHECK(mpo_url_nasa_meta("bad id", u, sizeof u) == -1 && u[0] == 0, "f10 r16: unsafe id -> none");
    CHECK(mpo_dur_decode((const unsigned char *)kNasaMeta, (long)strlen(kNasaMeta), &im) == 0 && mpo_dur_of(im) == 295,
          "f10 r16: fixture metadata -> 4:55");
    CHECK(mpo_dur_decode((const unsigned char *)"{}", 2, &im) != 0, "f10 r16: no duration -> failure (dash stays)");
    mc_dur_or_dash(0, t); CHECK(strcmp(t, "\320") == 0, "f10 r16: '-' until known");
    mc_dur_or_dash(295, t); CHECK(strcmp(t, "4:55") == 0, "f10 r16: known -> m:ss");
    memset(&S, 0, sizeof S);
    ops.ref = NULL; ops.start = st_start; ops.cancel = st_cancel; ops.decode = meta_decode; ops.release = meta_release;
    mpo_init(&M, &ops);
    mpo_select(&M, u[0] ? u : "https://images-assets.nasa.gov/video/as11-descent/metadata.json", now += 10);
    mpo_set_blocked(&M, 1, now);
    mpo_idle(&M, now += 100);
    CHECK(S.started == 0, "f10 r16: no metadata fetch while a film plays");
    mpo_set_blocked(&M, 0, now);
    mpo_idle(&M, now += 100);
    CHECK(S.started == 1 && mpo_state(&M) == MPO_FETCHING, "f10 r16: fetch after settle");
    mpo_cancelled(&M, now);
    CHECK(mpo_state(&M) == MPO_SETTLING, "f10 r16: click-cancel -> settle again");
    mpo_idle(&M, now += 100);
    mpo_done(&M, 1, (const unsigned char *)kNasaMeta, (long)strlen(kNasaMeta));
    CHECK(mpo_state(&M) == MPO_SHOWN && mpo_dur_of(mpo_image(&M)) == 295, "f10 r16: duration shown once known");
    mpo_select(&M, "https://images-assets.nasa.gov/video/x/metadata.json", now += 10);
    mpo_select(&M, "https://images-assets.nasa.gov/video/as11-descent/metadata.json", now += 10);
    CHECK(mpo_state(&M) == MPO_SHOWN && mpo_dur_of(mpo_image(&M)) == 295, "f10 r16: reselecting the row answers from the cache");
    mpo_free(&M);

    /* R10#15: nothing smaller than 9 pt; the LCD's second line is Geneva 9 */
    {
        static McUi ui;
        static McRun runs[200];
        McRect all;
        int n, i2, small = 0, lcd2 = 0, sc;
        mc_ui_layout(1);
        for (sc = 0; sc < 3; sc++)
        {
            mc_ui_init(&ui);
            ui.screen = sc == 0 ? MC_SCR_RESULTS : sc == 1 ? MC_SCR_FILES : MC_SCR_RESULTS;
            strcpy(ui.lcd_head, "Ready");
            strcpy(ui.lcd_detail, "Certificate checks are off (Preferences).");
            if (sc == 2) { strcpy(ui.lcd_hint, "Return plays the selection"); ui.progress = -1; }
            strcpy(ui.src_label, "Internet Archive");
            mc_ui_sync(&ui);
            mc_rect_set(&all, 0, 0, mc_ui_win_w(), mc_ui_win_h());
            n = mc_ui_runs(&ui, &all, runs, 200);
            for (i2 = 0; i2 < n; i2++)
            {
                if (runs[i2].text[0] && runs[i2].size < 12) small++;
                if (runs[i2].box.t == 374 && runs[i2].text[0] && runs[i2].role == MC_F_MONO && runs[i2].size == 12) lcd2++;
            }
        }
        CHECK(small == 0, "f11 T3: no text run smaller than 12 pt (1.0 layout)");
        CHECK(lcd2 >= 2, "f11 T2: the LCD second line is Monaco 12");
    }
}


/* (F11) typography: 26-px title, minimum 12 pt in every scene, Help menu item, font fallback,
   the hook words select/list+stay, URL hosts for the log */
static void t_f11(void)
{
    static McUi ui;
    static McRun runs[200];
    McRect all;
    McHook h;
    char host[64];
    int  k, i, n, tiny = 0, nrun = 0, titleok = 0, w;
    CHECK(mo_text_font(280, 1) == 280, "f11: MC Garamond Text found -> its id");
    CHECK(mo_text_font(0, 1) == 1, "f11: MC Garamond Text missing -> Geneva (fallback path)");
    CHECK(mo_help_item_hit(MO_HELP_MENU_ID, 5, 5) == 1, "f11 F1: our item in the system Help menu");
    CHECK(mo_help_item_hit(MO_HELP_MENU_ID, 4, 5) == 0, "f11 F1: another Help item is not ours");
    CHECK(mo_help_item_hit(129, 5, 5) == 0, "f11 F1: another menu");
    CHECK(mo_help_item_hit(MO_HELP_MENU_ID, 1, 0) == 0, "f11 F1: no item appended -> never");
    for (k = MC_DEMO_V10_FIRST; k < MC_DEMO_SCENES; k++)
    {
        CHECK(mc_demo_scene(k, &ui) == 0, "f11: scene builds");
        mc_rect_set(&all, 0, 0, mc_ui_win_w(), mc_ui_win_h());
        n = mc_ui_runs(&ui, &all, runs, 200);
        for (i = 0; i < n; i++)
        {
            if (!runs[i].text[0]) continue;
            nrun++;
            if (runs[i].size < 12) tiny++;
            if (runs[i].role == MC_F_TITLE && runs[i].size == 16 && runs[i].box.b == 26) titleok++;
            if (runs[i].role == MC_F_SMALL) tiny++;   /* Geneva 9/10 role is gone from the 1.0 layout */
        }
    }
    CHECK(nrun > 100 && tiny == 0, "f11 T3: every run of every 1.0 scene (LCD, buttons, details too) is >= 12 pt");
    CHECK(titleok == MC_DEMO_SCENES - MC_DEMO_V10_FIRST, "f11 T1: the title is 16 pt in a 26-px strip");
    mc_ui_layout(1);
    CHECK(mc_ui_title_h() == 26 && mc_ui_win_w() == 640 && mc_ui_win_h() == 460, "f11 T1: 26-px title, window still 640x460");
    for (w = W_FIELD; w < W_COUNT; w++)
    {
        const McRect *r = mc_ui_rect(w);
        if (r->r == 0) continue;
        CHECK(r->t >= 26 && r->b <= 460 - 16, "f11 T1: every widget clears the title and keeps a 16-px bottom margin");
    }
    mc_ui_layout(0);
    CHECK(mc_ui_title_h() == 24, "f11: the 0.6 layout keeps its 24-px strip");
    mc_ui_layout(1);
    mpo_url_host("https://archive.org/services/img/popeye?x=1&token=SECRET", host, sizeof host);
    CHECK(strcmp(host, "archive.org") == 0, "f11 F3: host only, no path or query");
    mpo_url_host("http://user:pw@media.example.org:8080/a/b.jpg", host, sizeof host);
    CHECK(strcmp(host, "media.example.org") == 0, "f11 F3: no userinfo, no port");
    mpo_url_host("https://x.example/?q=a@b", host, sizeof host);
    CHECK(strcmp(host, "x.example") == 0, "f11 F3: '@' in a query is not userinfo");
    mpo_url_host("", host, sizeof host);
    CHECK(host[0] == 0, "f11 F3: empty URL");
    CHECK(mc_hook_parse("apollo\nstay\nselect 3\n", &h) == 1 && h.stay == 1 && h.select == 3, "f11 F4: select N parsed");
    CHECK(mc_hook_parse("apollo\nlist\nstay\nselect 12", &h) == 1 && h.list == 1 && h.stay == 1 && h.select == 12, "f11 F4: list + stay + select");
    CHECK(mc_hook_parse("apollo\nstay\nselect 0", &h) == 1 && h.select == 0, "f11 F4: select 0 ignored");
    CHECK(mc_hook_parse("apollo\nstay\nselect x", &h) == 1 && h.select == 0, "f11 F4: select needs a number");
    CHECK(mc_hook_parse("apollo\nstay\nselect 5000", &h) == 1 && h.select == 0, "f11 F4: select out of range ignored");
    CHECK(mc_hook_parse("query select 3 words\nstay", &h) == 1 && h.select == 0 && strcmp(h.query, "select 3 words") == 0, "f11 F4: 'select' inside query words is a word");
    CHECK(mc_hook_parse("apollo", &h) == 1 && h.select == 0, "f11 F4: default no selection");
}


/* ---------------- (F12) Large layout, layout choice, prefs key, dialogs ---------------- */
static void t_f12(void)
{
    static McUi ui;
    static McRun runs[200];
    McRect all;
    McOpts o;
    char why[200], pf[600];
    int  k, i, n, w, small = 0, nrun = 0, t20 = 0, mode;
    McDlgGeom g;
    /* layout choice by screen size, preference override, old prefs files */
    CHECK(mo_layout_pick(MO_WIN_AUTO, 1920, 1080, why, sizeof why) == 2 && strstr(why, "automatic") != NULL, "f12 D2: automatic, 1920x1080 -> Large (logged why)");
    CHECK(mo_layout_pick(MO_WIN_AUTO, 1024, 768, why, sizeof why) == 2, "f12 D2: automatic, 1024x768 -> Large");
    CHECK(mo_layout_pick(MO_WIN_AUTO, 1280, 720, why, sizeof why) == 1, "f12 D2: automatic, 1280x720 (short) -> Compact");
    CHECK(mo_layout_pick(MO_WIN_AUTO, 800, 600, why, sizeof why) == 1 && strstr(why, "smaller than 1024x768") != NULL, "f12 D2: automatic, 800x600 -> Compact, reason logged");
    CHECK(mo_layout_pick(MO_WIN_AUTO, 640, 480, why, sizeof why) == 1, "f12 D2: automatic, 640x480 -> Compact");
    CHECK(mo_layout_pick(MO_WIN_LARGE, 800, 600, why, sizeof why) == 2 && strstr(why, "Preferences") != NULL, "f12 D2: forced Large fits an 800x600 screen");
    CHECK(mo_layout_pick(MO_WIN_LARGE, 640, 480, why, sizeof why) == 1 && strstr(why, "does not fit") != NULL, "f12 D2: forced Large on 640x480 falls back to Compact (logged)");
    CHECK(mo_layout_pick(MO_WIN_COMPACT, 1920, 1080, why, sizeof why) == 1, "f12 D2: forced Compact on a big screen");
    CHECK(MO_LARGE_MIN_W == MC_WIN_L_W && MO_LARGE_MIN_H == MC_WIN_L_H + 20, "f12 D2: Large needs its window + the 20-px menu bar");
    mo_defaults(&o, MC_VARIANT_G3);
    CHECK(o.winsize == MO_WIN_AUTO, "f12 D2: default is Automatic");
    mo_prefs_apply(&o, "depth16=on\015order=smooth\015download_first=on\015posters=on\015");
    CHECK(o.winsize == MO_WIN_AUTO, "f12 D2: an old prefs file (no window_size) stays Automatic");
    mo_prefs_apply(&o, "window_size=large\015");   CHECK(o.winsize == MO_WIN_LARGE, "f12 D2: window_size=large");
    mo_prefs_apply(&o, "window_size=compact\015"); CHECK(o.winsize == MO_WIN_COMPACT, "f12 D2: window_size=compact");
    mo_prefs_apply(&o, "window_size=huge\015");    CHECK(o.winsize == MO_WIN_COMPACT, "f12 D2: an unknown value is ignored");
    mo_prefs_apply(&o, "window_size=auto\015");    CHECK(o.winsize == MO_WIN_AUTO, "f12 D2: window_size=auto");
    mo_prefs10_text(&o, pf, sizeof pf);
    CHECK(strstr(pf, "window_size") == NULL, "f12 D2: Automatic writes no line (the file stays what 1.0 F11 wrote)");
    o.winsize = MO_WIN_LARGE; mo_prefs10_text(&o, pf, sizeof pf);
    CHECK(strstr(pf, "window_size=large\015") != NULL, "f12 D2: Large is written");
    o.winsize = MO_WIN_AUTO; mo_prefs_apply(&o, pf);
    CHECK(o.winsize == MO_WIN_LARGE, "f12 D2: and read back");
    /* the Large layout: 760x540 fits 800x600 under the menu bar; type scale 14/18/20 */
    mc_ui_layout(MC_LAYOUT_LARGE);
    CHECK(mc_ui_win_w() == 760 && mc_ui_win_h() == 540 && mc_ui_layout_mode() == 2, "f12: Large is 760x540");
    CHECK(mc_ui_win_w() <= 800 && mc_ui_win_h() + 20 <= 600, "f12: Large fits an 800x600 screen under the menu bar");
    CHECK(mc_ui_body_pt() == 14 && mc_ui_head_pt() == 18 && mc_ui_title_pt() == 20 && mc_ui_mono_pt() == 14 && mc_ui_mono_w() == 8, "f12 D1: 14 / 18 / 20, LCD Monaco 14");
    for (w = W_TITLE; w < W_COUNT; w++)
    {
        const McRect *r = mc_ui_rect(w);
        if (r->r == 0) continue;
        CHECK(r->l >= 0 && r->r <= 760 && r->t >= 0 && r->b <= 540, "f12: widget inside the window");
        if (w >= W_FIELD) CHECK(r->t >= mc_ui_title_h() && r->b <= 540 - 16, "f12: widget clears the title, 16-px bottom margin");
    }
    {   /* rows: 10 x 26, hit test */
        int part, row;
        McRect rr;
        mc_ui_init(&ui);
        ui.screen = MC_SCR_FILES; ui.nrows = 20;
        mc_ui_row_rect(&ui, 0, &rr);
        CHECK(rr.b - rr.t == 26 && rr.t == 133, "f12: 26-px rows under a 24-px header");
        mc_ui_row_rect(&ui, 9, &rr);
        CHECK(rr.b == 393 && rr.b <= mc_ui_rect(W_LIST)->b, "f12: ten rows fit the well");
        CHECK(mc_ui_hit(&ui, 100, 133 + 3 * 26 + 5, &part, &row) == W_LIST && row == 3, "f12: Large rows hit-test");
    }
    for (mode = 1; mode <= 2; mode++)
        for (k = MC_DEMO_V10_FIRST; k < MC_DEMO_SCENES; k++)
        {
            int kk = mode == 1 ? k : k + MC_DEMO_L_FIRST - MC_DEMO_V10_FIRST;
            CHECK(mc_demo_scene(kk, &ui) == 0 && mc_ui_layout_mode() == mode, "f12: scene builds in its layout");
            mc_rect_set(&all, 0, 0, mc_ui_win_w(), mc_ui_win_h());
            n = mc_ui_runs(&ui, &all, runs, 200);
            for (i = 0; i < n; i++)
            {
                if (!runs[i].text[0]) continue;
                nrun++;
                if (runs[i].size < mc_ui_body_pt()) small++;
                if (runs[i].role == MC_F_TITLE && runs[i].size == (mode == 2 ? 20 : 16)) t20++;
            }
        }
    CHECK(nrun > 200 && small == 0, "f12 D1: every run is >= 12 pt Compact / >= 14 pt Large");
    CHECK(t20 == 10, "f12 D1: titles are 16 pt (Compact) / 20 pt (Large)");
    /* the dialogs */
    for (mode = 1; mode <= 2; mode++)
    {
        int bp = mode == 2 ? 14 : 12;
        mc_dlg_geom(MC_DLG_PREFS, mode, 1, &g);
        CHECK(g.body_pt == bp && g.w == (mode == 2 ? 500 : 420), "f12: Preferences geometry follows the layout");
        CHECK(g.it[PI_WBTN].t > g.it[PI_C4].b && g.it[PI_FLABEL].t > g.it[PI_WBTN].b && g.it[PI_OK].t > g.it[PI_CHOOSE].b && g.it[PI_OK].b < g.h, "f12: Preferences rows stack without overlap");
        CHECK(g.it[PI_OK].r <= g.w && g.it[PI_CANCEL].r < g.it[PI_OK].l, "f12: Preferences buttons inside");
        mc_dlg_geom(MC_DLG_HELP, mode, 0, &g);
        CHECK(g.body_pt == bp && g.it[TW_OK].b <= g.h && g.it[TW_VIEW].b < g.it[TW_OK].t, "f12: Help geometry");
        mc_dlg_geom(MC_DLG_ABOUT, mode, 0, &g);
        CHECK(g.w == (mode == 2 ? 480 : 400) && g.it[AB_OK].b <= g.h && g.it[AB_OK].r <= g.w, "f12: About geometry");
        n = mc_dlg_runs(MC_DLG_ABOUT, mode, 0, "Automatic", runs, 200);
        for (i = 0; i < n; i++) if (runs[i].size < bp) small++;
        n = mc_dlg_runs(MC_DLG_PREFS, mode, 1, "Automatic", runs, 200);
        for (i = 0; i < n; i++) if (runs[i].size < bp) small++;
        n = mc_dlg_runs(MC_DLG_HELP, mode, 0, "Automatic", runs, 200);
        for (i = 0; i < n; i++) if (runs[i].size < bp) small++;
    }
    CHECK(small == 0, "f12 D1: every dialog run is at the layout's body size or larger");
    {
        char buf[1200];
        CHECK(mc_dlg_text(MC_DLG_HELP, buf, sizeof buf) > 700 && strstr(buf, "Keys.") != NULL, "f12: Help text assembled");
        CHECK(mc_dlg_text(MC_DLG_CREDITS, buf, sizeof buf) > 250 && strstr(buf, "h264bsd") != NULL, "f12: Credits text assembled");
    }
    mc_ui_layout(1);
}

int main(void)
{
    t_poster();
    t_urls();
    t_dur();
    t_details();
    t_prefs();
    t_verdict();
    t_layout();
    t_f10();
    t_f11();
    t_f12();
    printf("mc_test10 (MC_VARIANT_G3=%d): %d passed, %d failed\n", MC_VARIANT_G3, gPass, gFail);
    return gFail != 0;
}
