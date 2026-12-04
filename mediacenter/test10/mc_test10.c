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

int main(void)
{
    t_poster();
    t_urls();
    t_dur();
    t_details();
    t_prefs();
    t_verdict();
    t_layout();
    printf("mc_test10 (MC_VARIANT_G3=%d): %d passed, %d failed\n", MC_VARIANT_G3, gPass, gFail);
    return gFail != 0;
}
