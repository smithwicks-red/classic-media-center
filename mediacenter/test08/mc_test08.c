/*
    mc_test08.c -- (0.8) host tests: variant/CPU notes, options + prefs
    lines, the depth state machine (every transition), the Depth Switch
    helpers, smooth-first rendition order of every provider, the YouTube
    "may stutter" mark. C89, no Mac headers.
    mc_test08 ROOT      (ROOT = the mediacenter directory)
    Built with -DMC_VARIANT_G3=0 and =1 (the variant only changes what the
    tests EXPECT of mc_variant.h's macros and of mo_defaults).
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mc_variant.h"
#include "mc_provider.h"
#include "mc_opts.h"
#include "mc_depth.h"

static int gPass = 0, gFail = 0;
#define CHECK(c) do { if (c) gPass++; else { gFail++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static char gBuf[200000];
static McMeta gM;
static char gPool[MCP_UPOOL];
static const char *gRoot;

static long ReadText(const char *rel, char *buf, long cap)
{
    char path[600];
    FILE *f;
    long n;
    sprintf(path, "%s/%s", gRoot, rel);
    f = fopen(path, "rb");
    if (f == NULL) { printf("cannot read %s\n", path); exit(2); }
    n = (long)fread(buf, 1, (size_t)cap - 1, f);
    fclose(f);
    buf[n] = 0;
    return n;
}

static int ViaItem(const McProvider *p, const char *b, long n, McMeta *m)
{
    long i, step = 7;
    mcp_item_begin(p, m, gPool, (long)sizeof gPool);
    for (i = 0; i < n; i += step)
        if (p->item_feed(m, b + i, n - i < step ? n - i : step) != 0) return -9;
    return p->item_end(m);
}

static int NameEnds(const char *name, const char *suffix)
{
    long n = (long)strlen(name), k = (long)strlen(suffix);
    return n >= k && strcmp(name + n - k, suffix) == 0;
}

/* ---------------- 1. variant macros, CPU notes, options, prefs ---------------- */
static void Variant(void)
{
    char t[80];
    McOpts o, p;
    long n;
    char text[200];

    CHECK(strcmp(MC_VERSION, "0.9.1") == 0);
    CHECK(strcmp(MC_TARGET_NAME, MC_VARIANT_NAME) == 0);   /* (fix 3) host: the banner name follows the variant */
#if MC_VARIANT_G3
    CHECK(strcmp(MC_VARIANT_NAME, "G3") == 0 && strcmp(MC_VERSION_FULL, "0.9.1 G3") == 0);
#else
    CHECK(strcmp(MC_VARIANT_NAME, "G4") == 0 && strcmp(MC_VERSION_FULL, "0.9.1 G4") == 0);
#endif
    /* CPU case table (variant_g3, cpu_g3, altivec) */
    CHECK(mcv_note(1, 0, 1) == MCV_NOTE_G3_ON_G4);       /* G3 build on a G4 */
    CHECK(mcv_note(1, 1, 0) == MCV_NOTE_NONE);           /* G3 build on a G3 */
    CHECK(mcv_note(0, 1, 0) == MCV_NOTE_G4_ON_G3);       /* G4 build on a G3 */
    CHECK(mcv_note(0, 0, 1) == MCV_NOTE_NONE);           /* G4 build on a G4 */
    CHECK(mcv_note(0, 0, 0) == MCV_NOTE_NONE);           /* G4 build, unknown/604 */
    CHECK(mcv_note(1, 0, 0) == MCV_NOTE_NONE);
    CHECK(mcv_note(0, 1, 1) == MCV_NOTE_NONE);           /* odd: cput G3 + altivec bit */
    mcv_banner(1, 0, 1, t, (long)sizeof t);
    CHECK(strcmp(t, "0.9.1 G3 (G3 build on a G4)") == 0);
    mcv_banner(1, 1, 0, t, (long)sizeof t);
    CHECK(strcmp(t, "0.9.1 G3") == 0);
    mcv_banner(0, 0, 1, t, (long)sizeof t);
    CHECK(strcmp(t, "0.9.1 G4") == 0);
    mcv_banner(0, 1, 0, t, (long)sizeof t);
    CHECK(strcmp(t, "0.9.1 G4") == 0);
    mcv_banner(1, 0, 1, t, 8);
    CHECK(strlen(t) == 7);
    CHECK(mcv_altivec_from_ppcf(0x10UL) == 1 && mcv_altivec_from_ppcf(0xFFFFFFEFUL) == 0
          && mcv_altivec_from_ppcf(0UL) == 0 && mcv_altivec_from_ppcf(0x1UL) == 0);

    /* options: defaults per variant */
    mo_defaults(&o, 1);
    CHECK(o.depth16 == 1 && o.smooth == 1 && o.skip_never == 0 && o.hint_shown == 0);
    mo_defaults(&o, 0);
    CHECK(o.depth16 == 0 && o.smooth == 1 && o.skip_never == 0 && o.hint_shown == 0);
    /* (fix 4) the three lines are ALWAYS written, explicitly, either build */
    mo_defaults(&o, 0);
    CHECK(mo_prefs_text(&o, 0, text, (long)sizeof text) > 0);
    CHECK(strcmp(text, "depth16=off\015order=smooth\015decoder_skip=auto\015") == 0);
    mo_defaults(&o, 1);
    mo_prefs_text(&o, 1, text, (long)sizeof text);
    CHECK(strcmp(text, "depth16=on\015order=smooth\015decoder_skip=auto\015") == 0);
    /* (fix 4) G3 writes depth16=off, G4 loads+saves, G3 reads: still off */
    {
        McOpts g3, g4, g3b;
        char   f1[200], f2[200];
        mo_defaults(&g3, 1);
        g3.depth16 = 0;
        mo_prefs_text(&g3, 1, f1, (long)sizeof f1);
        mo_defaults(&g4, 0);
        CHECK(mo_prefs_apply(&g4, f1) == 3 && g4.depth16 == 0);
        mo_prefs_text(&g4, 0, f2, (long)sizeof f2);        /* the G4 build saves */
        mo_defaults(&g3b, 1);
        CHECK(mo_prefs_apply(&g3b, f2) == 3);
        CHECK(g3b.depth16 == 0);                           /* the user's choice survived */
        /* and the other way round: G4 user turned it on, G3 saves, G4 reads */
        mo_defaults(&g4, 0);
        g4.depth16 = 1;
        mo_prefs_text(&g4, 0, f1, (long)sizeof f1);
        mo_defaults(&g3, 1);
        mo_prefs_apply(&g3, f1);
        mo_prefs_text(&g3, 1, f2, (long)sizeof f2);
        mo_defaults(&g4, 0);
        mo_prefs_apply(&g4, f2);
        CHECK(g4.depth16 == 1);
    }
    /* every non-default line, CR line ends */
    mo_defaults(&o, 0);
    o.depth16 = 1; o.smooth = 0; o.skip_never = 1; o.hint_shown = 1;
    n = mo_prefs_text(&o, 0, text, (long)sizeof text);
    CHECK(n == (long)strlen(text));
    CHECK(strcmp(text, "depth16=on\015order=sharp\015decoder_skip=never\015g4_hint=shown\015") == 0);
    mo_defaults(&p, 0);
    CHECK(mo_prefs_apply(&p, text) == 4);
    CHECK(p.depth16 == 1 && p.smooth == 0 && p.skip_never == 1 && p.hint_shown == 1);
    mo_defaults(&o, 1);
    o.depth16 = 0;
    mo_prefs_text(&o, 1, text, (long)sizeof text);
    CHECK(strcmp(text, "depth16=off\015order=smooth\015decoder_skip=auto\015") == 0);
    mo_defaults(&p, 1);
    CHECK(mo_prefs_apply(&p, "source=youtube\015sub=x\015depth16=off\012order=smooth\015\012") == 2);
    CHECK(p.depth16 == 0 && p.smooth == 1);
    mo_defaults(&p, 0);                 /* junk is ignored, nothing changes */
    CHECK(mo_prefs_apply(&p, "depth16=maybe\015order=\015=on\015decoder_skip\015g4_hint=no\015  \015") == 0);
    CHECK(p.depth16 == 0 && p.smooth == 1 && p.skip_never == 0 && p.hint_shown == 0);
    CHECK(mo_prefs_apply(&p, "  depth16=on  \015") == 1 && p.depth16 == 1);
    CHECK(mo_prefs_apply(&p, "") == 0);
    /* the 0.7 lines still apply with the new ones present, and vice versa */
    mcp_select("archive");
    {
        char both[300], mine[100];
        McOpts q;
        mcp_prefs_text(both, (long)sizeof both);
        mo_defaults(&q, 0);
        q.depth16 = 1;
        mo_prefs_text(&q, 0, mine, (long)sizeof mine);
        strcat(both, mine);
        CHECK(mcp_prefs_apply(both) == 0);                  /* source line still read */
        mo_defaults(&p, 0);
        CHECK(mo_prefs_apply(&p, both) == 3 && p.depth16 == 1);
    }
    /* (fix 5) smooth is active only when asked for AND this is the G3 build:
       the G4 build is 0.7b whatever the CPU */
    mo_defaults(&o, 0);
    CHECK(mo_smooth_active(&o, 0, 0) == 0);           /* G4 build on a G4: never */
    CHECK(mo_smooth_active(&o, 0, 1) == 0);           /* G4 build on a G3: 0.7b order, no reordering */
    CHECK(mo_smooth_active(&o, 1, 0) == 1);           /* G3 build on a G4: forced */
    CHECK(mo_smooth_active(&o, 1, 1) == 1);
    o.smooth = 0;
    CHECK(mo_smooth_active(&o, 0, 1) == 0 && mo_smooth_active(&o, 1, 0) == 0);
}

/* ---------------- 2. the depth state machine ---------------- */
static McDepthAct Ev(McDepth *d, int ev, int cur, int has16, int to_player)
{
    return mcd_event(d, ev, cur, has16, to_player);
}

static void Depth(void)
{
    McDepth d;
    McDepthAct a;

    /* play at 32 -> SET 16; stop -> RESTORE 32 */
    mcd_init(&d, 1);
    a = Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    CHECK(a.act == MCD_A_SET && a.depth == 16 && mcd_active(&d) && d.saved == 32);
    a = Ev(&d, MCD_EV_STOP, 16, 1, 0);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && !mcd_active(&d) && !d.playing);
    a = Ev(&d, MCD_EV_STOP, 32, 1, 0);                  /* stop when idle */
    CHECK(a.act == MCD_A_NONE);
    /* millions (24 reported as 32 on OS 9, but 24 too) and 8 bit */
    mcd_init(&d, 1);
    a = Ev(&d, MCD_EV_PLAY, 24, 1, 0);
    CHECK(a.act == MCD_A_SET && d.saved == 24);
    a = Ev(&d, MCD_EV_CLOSE, 16, 1, 0);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 24);
    mcd_init(&d, 1);
    a = Ev(&d, MCD_EV_PLAY, 16, 1, 0);                  /* already thousands */
    CHECK(a.act == MCD_A_NONE && d.playing && !mcd_active(&d));
    a = Ev(&d, MCD_EV_STOP, 16, 1, 0);
    CHECK(a.act == MCD_A_NONE);
    mcd_init(&d, 1);
    a = Ev(&d, MCD_EV_PLAY, 8, 1, 0);                   /* 256 colours: never deepened */
    CHECK(a.act == MCD_A_NONE && !mcd_active(&d));
    mcd_init(&d, 1);
    a = Ev(&d, MCD_EV_PLAY, 32, 0, 0);                  /* no 16 offered */
    CHECK(a.act == MCD_A_NONE && !mcd_active(&d));
    mcd_init(&d, 1);
    a = Ev(&d, MCD_EV_PLAY, 0, 1, 0);                   /* depth unknown */
    CHECK(a.act == MCD_A_NONE);
    mcd_init(&d, 0);                                    /* preference off */
    a = Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE && d.playing && !mcd_active(&d));
    a = Ev(&d, MCD_EV_STOP, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE);

    /* double play keeps the FIRST saved depth */
    mcd_init(&d, 1);
    a = Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    CHECK(a.act == MCD_A_SET);
    a = Ev(&d, MCD_EV_PLAY, 16, 1, 0);                  /* now 16: must not save 16 */
    CHECK(a.act == MCD_A_NONE && d.saved == 32 && d.sets == 1);
    a = Ev(&d, MCD_EV_STOP, 16, 1, 0);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && d.restores == 1);
    /* play -> play (nothing switched the first time) -> evaluates again */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 16, 1, 0);
    a = Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    CHECK(a.act == MCD_A_SET && d.saved == 32);

    /* quit while playing */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = Ev(&d, MCD_EV_QUIT, 16, 1, 0);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && !d.playing);
    a = Ev(&d, MCD_EV_QUIT, 32, 1, 0);                  /* quit twice */
    CHECK(a.act == MCD_A_NONE);
    mcd_init(&d, 1);                                    /* quit when idle */
    a = Ev(&d, MCD_EV_QUIT, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE);

    /* (fix 1) SUSPEND decides nothing; another app in front (poll) restores;
       resume while playing: switch again */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    CHECK(a.act == MCD_A_NONE && d.suspended && mcd_active(&d));
    a = mcd_front(&d, 16, 1, 0, 0, 1);                   /* Finder in front */
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && !mcd_active(&d) && d.bg_restored);
    a = Ev(&d, MCD_EV_RESUME, 32, 1, 0);
    CHECK(a.act == MCD_A_SET && a.depth == 16 && !d.suspended && mcd_active(&d) && d.saved == 32);
    a = Ev(&d, MCD_EV_STOP, 16, 1, 0);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32);
    /* suspend, then the film is stopped while suspended, resume: nothing */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    a = Ev(&d, MCD_EV_STOP, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE && !d.playing);
    a = Ev(&d, MCD_EV_RESUME, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE && !mcd_active(&d));
    /* QUIT WHILE SUSPENDED (depth already restored by the suspend) */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    mcd_front(&d, 16, 1, 0, 0, 1);                       /* restored for the Finder */
    a = Ev(&d, MCD_EV_QUIT, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE && !d.playing && d.restores == 1);
    /* quit while suspended with the depth KEPT (player in front): restore once */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = Ev(&d, MCD_EV_SUSPEND, 16, 1, 1);
    CHECK(a.act == MCD_A_NONE && d.suspended && mcd_active(&d));
    a = Ev(&d, MCD_EV_QUIT, 16, 1, 0);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && d.restores == 1);
    /* kept over suspend, resume: nothing to do; if someone raised it: set again */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 1);
    a = Ev(&d, MCD_EV_RESUME, 16, 1, 0);
    CHECK(a.act == MCD_A_NONE && mcd_active(&d));
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 1);
    a = Ev(&d, MCD_EV_RESUME, 32, 1, 0);
    CHECK(a.act == MCD_A_SET && a.depth == 16 && d.saved == 32);
    a = Ev(&d, MCD_EV_CLOSE, 16, 1, 0);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32);
    /* suspend when not playing: no action; play while suspended: wait for resume */
    mcd_init(&d, 1);
    a = Ev(&d, MCD_EV_SUSPEND, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE && d.suspended);
    a = Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE && d.playing && !mcd_active(&d));
    a = Ev(&d, MCD_EV_RESUME, 32, 1, 0);
    CHECK(a.act == MCD_A_SET && d.saved == 32);
    Ev(&d, MCD_EV_STOP, 16, 1, 0);
    a = Ev(&d, MCD_EV_RESUME, 32, 1, 0);                /* resume with nothing playing */
    CHECK(a.act == MCD_A_NONE);
    /* resume without a prior suspend: harmless */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = Ev(&d, MCD_EV_RESUME, 16, 1, 0);
    CHECK(a.act == MCD_A_NONE && d.saved == 32);
    /* the preference toggled during play */
    mcd_init(&d, 0);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = Ev(&d, MCD_EV_ENABLE, 32, 1, 0);
    CHECK(a.act == MCD_A_SET && d.saved == 32);
    a = Ev(&d, MCD_EV_DISABLE, 16, 1, 0);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && !d.enabled);
    a = Ev(&d, MCD_EV_DISABLE, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE);
    mcd_init(&d, 0);                                    /* enable while idle: nothing yet */
    a = Ev(&d, MCD_EV_ENABLE, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE && d.enabled);
    a = Ev(&d, 99, 32, 1, 0);                           /* unknown event */
    CHECK(a.act == MCD_A_NONE);
    /* never anything but 16 or the saved depth */
    {
        int ev, cur, bad = 0, k;
        for (k = 0; k < 2000; k++)
        {
            McDepth z;
            unsigned long seed = (unsigned long)k * 7919UL + 13UL; int j;
            mcd_init(&z, k & 1);
            for (j = 0; j < 12; j++)
            {
                seed = (seed * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
                ev = 1 + (int)((seed >> 8) % 8UL);
                seed = (seed * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
                cur = ((seed >> 8) % 3UL == 0) ? 8 : ((seed >> 8) % 3UL == 1) ? 16 : 32;
                a = mcd_event(&z, ev, cur, (int)((seed >> 12) & 1UL), (int)((seed >> 13) & 1UL));
                if (a.act == MCD_A_SET && a.depth != 16) bad++;
                if (a.act == MCD_A_RESTORE && a.depth != z.saved) bad++;
                if (a.act == MCD_A_SET && cur <= 16) bad++;
                if (z.switched && !z.playing) bad++;       /* never held without a film */
            }
            a = mcd_event(&z, MCD_EV_QUIT, 16, 1, 0);
            if (z.switched) bad++;                          /* quit always lets go */
        }
        CHECK(bad == 0);
    }
}

/* ---------------- 2b. (fix round 1) background decision by polling ---------------- */
/* mcd_front(d, cur, has16, front_is_player, front_is_self, player_running) */
static void DepthFront(void)
{
    McDepth d;
    McDepthAct a;

    /* QT in front after the hand-over: keep 16 (no restore at the suspend) */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);                 /* hint only, even to_player=0 */
    CHECK(a.act == MCD_A_NONE && mcd_active(&d));
    a = mcd_front(&d, 16, 1, 0, 1, 0);                    /* still Media Center, QT not yet up */
    CHECK(a.act == MCD_A_NONE && mcd_active(&d));
    a = mcd_front(&d, 16, 1, 1, 0, 1);                    /* QT in front */
    CHECK(a.act == MCD_A_NONE && mcd_active(&d) && d.restores == 0);
    a = mcd_front(&d, 16, 1, 1, 0, 1);
    CHECK(a.act == MCD_A_NONE && mcd_active(&d));
    /* Finder in front after QT: restore, remember; QT in front again: re-switch */
    a = mcd_front(&d, 16, 1, 0, 0, 1);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && !mcd_active(&d) && d.bg_restored && d.playing);
    a = mcd_front(&d, 32, 1, 0, 0, 1);                    /* still Finder: nothing again */
    CHECK(a.act == MCD_A_NONE && d.restores == 1);
    a = mcd_front(&d, 32, 1, 1, 0, 1);
    CHECK(a.act == MCD_A_SET && a.depth == 16 && mcd_active(&d) && d.saved == 32 && !d.bg_restored);
    /* QT quit while Media Center is in the background: film over -> CLOSE */
    a = mcd_front(&d, 16, 1, 0, 0, 0);                    /* Finder in front, no QT */
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && !d.playing && !mcd_active(&d) && !d.bg_restored);
    a = mcd_front(&d, 32, 1, 0, 0, 0);
    CHECK(a.act == MCD_A_NONE);

    /* QT quit while MC is in the background and the depth is kept (QT was front) */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    mcd_front(&d, 16, 1, 1, 0, 1);
    a = mcd_front(&d, 16, 1, 0, 0, 0);                    /* QT gone, the front is whatever */
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && !d.playing);
    mcd_init(&d, 1);                                      /* ... and when MC is already the front */
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    mcd_front(&d, 16, 1, 1, 0, 1);
    a = mcd_front(&d, 16, 1, 0, 1, 0);
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && !d.playing);

    /* QT not yet launched at the first polls: no premature CLOSE */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    a = mcd_front(&d, 16, 1, 0, 1, 0);
    CHECK(a.act == MCD_A_NONE && d.playing && mcd_active(&d));

    /* the user closes the film (QT keeps running), goes to the Finder: restored;
       MC brought to the front: RESUME re-switches while "playing" (QT cannot say more) */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    mcd_front(&d, 16, 1, 1, 0, 1);
    a = mcd_front(&d, 16, 1, 0, 0, 1);                    /* Finder */
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32);
    a = Ev(&d, MCD_EV_RESUME, 32, 1, 0);                  /* MC brought to the front */
    CHECK(a.act == MCD_A_SET && a.depth == 16 && !d.suspended && !d.bg_restored);
    a = mcd_front(&d, 16, 1, 0, 0, 1);                    /* not suspended: the poll does nothing */
    CHECK(a.act == MCD_A_NONE && mcd_active(&d));
    a = Ev(&d, MCD_EV_STOP, 16, 1, 0);                    /* Stop button */
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && !d.playing);

    /* MC brought front again while the depth was kept: nothing to do */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    mcd_front(&d, 16, 1, 1, 0, 1);
    a = Ev(&d, MCD_EV_RESUME, 16, 1, 0);
    CHECK(a.act == MCD_A_NONE && mcd_active(&d) && d.sets == 1 && d.saved == 32);

    /* double play: the second PLAY neither re-saves nor resets what the poll knows */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    mcd_front(&d, 16, 1, 1, 0, 1);                        /* player seen */
    a = Ev(&d, MCD_EV_PLAY, 16, 1, 0);                    /* second film while suspended */
    CHECK(a.act == MCD_A_NONE && d.saved == 32 && d.sets == 1 && d.player_seen && mcd_active(&d));
    a = mcd_front(&d, 16, 1, 0, 0, 0);                    /* QT quit */
    CHECK(a.act == MCD_A_RESTORE && a.depth == 32 && d.restores == 1);

    /* PLAY while already suspended: switched when QT comes to the front */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_SUSPEND, 32, 1, 0);
    a = Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    CHECK(a.act == MCD_A_NONE && !mcd_active(&d));
    a = mcd_front(&d, 32, 1, 1, 0, 1);
    CHECK(a.act == MCD_A_SET && a.depth == 16 && d.saved == 32);

    /* preference off, or nothing playing, or not suspended: the poll is silent */
    mcd_init(&d, 0);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 32, 1, 0);
    a = mcd_front(&d, 32, 1, 1, 0, 1);
    CHECK(a.act == MCD_A_NONE);
    mcd_init(&d, 1);
    a = mcd_front(&d, 32, 1, 0, 0, 0);
    CHECK(a.act == MCD_A_NONE && !d.playing);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = mcd_front(&d, 16, 1, 0, 0, 0);                    /* not suspended */
    CHECK(a.act == MCD_A_NONE && mcd_active(&d));

    /* (fix 6) restore only if the device is still at 16 bits */
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = Ev(&d, MCD_EV_STOP, 8, 1, 0);                     /* the user chose 256 colours */
    CHECK(a.act == MCD_A_NONE && !mcd_active(&d) && d.restores == 0 && !d.playing);
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = Ev(&d, MCD_EV_QUIT, 32, 1, 0);                    /* ... or back to millions */
    CHECK(a.act == MCD_A_NONE && !mcd_active(&d) && d.restores == 0);
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    a = Ev(&d, MCD_EV_DISABLE, 8, 1, 0);
    CHECK(a.act == MCD_A_NONE && !mcd_active(&d));
    mcd_init(&d, 1);                                      /* changed while in the background */
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    a = mcd_front(&d, 8, 1, 0, 0, 1);                     /* Finder in front, user set 256 */
    CHECK(a.act == MCD_A_NONE && !mcd_active(&d) && !d.bg_restored && d.restores == 0);
    mcd_init(&d, 1);
    Ev(&d, MCD_EV_PLAY, 32, 1, 0);
    Ev(&d, MCD_EV_SUSPEND, 16, 1, 0);
    a = mcd_front(&d, 8, 1, 1, 0, 1);                     /* QT in front, user set 256: let go */
    CHECK(a.act == MCD_A_NONE && !mcd_active(&d));
    a = mcd_front(&d, 8, 1, 0, 0, 0);
    CHECK(a.act == MCD_A_NONE);

    /* random walks with the poll: only ever 16 or the saved depth, never held without a film,
       quit lets go */
    {
        int k, j, bad = 0;
        for (k = 0; k < 2000; k++)
        {
            McDepth z;
            unsigned long seed = (unsigned long)k * 6007UL + 5UL;
            mcd_init(&z, k & 1);
            for (j = 0; j < 14; j++)
            {
                int ev, cur;
                seed = (seed * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
                ev = 1 + (int)((seed >> 8) % 9UL);
                seed = (seed * 1103515245UL + 12345UL) & 0x7FFFFFFFUL;
                cur = ((seed >> 8) % 3UL == 0) ? 8 : ((seed >> 8) % 3UL == 1) ? 16 : 32;
                if (ev == 9)
                    a = mcd_front(&z, cur, (int)((seed >> 12) & 1UL), (int)((seed >> 13) & 1UL),
                                  (int)((seed >> 14) & 1UL), (int)((seed >> 15) & 1UL));
                else a = mcd_event(&z, ev, cur, (int)((seed >> 12) & 1UL), 0);
                if (a.act == MCD_A_SET && (a.depth != 16 || cur <= 16)) bad++;
                if (a.act == MCD_A_RESTORE && (a.depth != z.saved || cur != 16)) bad++;
                if (z.switched && !z.playing) bad++;
            }
            a = mcd_event(&z, MCD_EV_QUIT, 16, 1, 0);
            if (z.switched) bad++;
        }
        CHECK(bad == 0);
    }
}

/* ---------------- 3. Depth Switch helpers ---------------- */
static void Tool(void)
{
    int t = 0;
    char out[160];
    CHECK(mcd_parse_mode("16", 2, &t) == 1 && t == 16);
    CHECK(mcd_parse_mode("32\015", 3, &t) == 1 && t == 32);
    CHECK(mcd_parse_mode(" 16 \012", 5, &t) == 1 && t == 16);
    CHECK(mcd_parse_mode("24", 2, &t) == 0);
    CHECK(mcd_parse_mode("", 0, &t) == 0);
    CHECK(mcd_parse_mode("16 bit", 6, &t) == 0);
    CHECK(mcd_parse_mode("abc", 3, &t) == 0);
    CHECK(mcd_parse_mode("\015\012", 2, &t) == 0);
    CHECK(mcd_parse_mode(NULL, 0, &t) == 0);
    CHECK(mcd_tool_target(1, 16, 32) == 16 && mcd_tool_target(1, 32, 32) == 32
          && mcd_tool_target(1, 32, 16) == 32 && mcd_tool_target(1, 16, 16) == 16);
    CHECK(mcd_tool_target(0, 0, 32) == 16 && mcd_tool_target(0, 0, 16) == 32
          && mcd_tool_target(0, 0, 8) == 32 && mcd_tool_target(0, 0, 24) == 16);
    CHECK(mcd_tool_target(1, 24, 32) == 16);                   /* a bad mode toggles */
    mcd_fmt_time(0UL, out);
    CHECK(strcmp(out, "1904-01-01 00:00:00") == 0);
    mcd_fmt_time(2082844800UL, out);
    CHECK(strcmp(out, "1970-01-01 00:00:00") == 0);
    mcd_fmt_time(3786911999UL, out);
    CHECK(strcmp(out, "2023-12-31 23:59:59") == 0);
    mcd_fmt_time(3918286861UL, out);
    CHECK(strcmp(out, "2028-02-29 13:01:01") == 0);
    mcd_log_line(2082844800UL, 32, 16, 1, 16, 0, out, (long)sizeof out);
    CHECK(strcmp(out, "1970-01-01 00:00:00 before 32 after 16 (mode file: 16)\015") == 0);
    mcd_log_line(2082844800UL, 16, 16, 0, 0, 1, out, (long)sizeof out);
    CHECK(strcmp(out, "1970-01-01 00:00:00 before 16 after 16 (toggle) SetDepth failed\015") == 0);
    mcd_log_line(0UL, 8, 8, 0, 0, 0, out, 10);
    CHECK(strlen(out) == 9);
}

/* ---------------- 4. smooth-first order of every provider ---------------- */
static void IaOrder(void)
{
    const McProvider *ia = &mc_prov_archive;
    long n;
    int i, r;
    char *b = gBuf;

    /* off: 0.7b order (h.264 first by file order, High last) */
    mc_set_smooth(0);
    n = ReadText("fixtures/meta_g3_h264.json", b, (long)sizeof gBuf);
    CHECK(ViaItem(ia, b, n, &gM) == 0 && gM.ncand == 4);
    CHECK(NameEnds(gM.cand[0].name, "film.mp4") && NameEnds(gM.cand[1].name, "film_small.mp4")
          && NameEnds(gM.cand[2].name, "film_nosize.mp4") && NameEnds(gM.cand[3].name, "film.ia.mp4"));
    mc_set_smooth(1);
    CHECK(ViaItem(ia, b, n, &gM) == 0 && gM.ncand == 4);
    CHECK(NameEnds(gM.cand[0].name, "film_small.mp4")      /* 320x240 */
          && NameEnds(gM.cand[1].name, "film.mp4")         /* 480x360 */
          && NameEnds(gM.cand[2].name, "film_nosize.mp4")  /* unknown size last of h.264 */
          && NameEnds(gM.cand[3].name, "film.ia.mp4"));    /* High profile last */
    /* the file list (what the user sees) is not touched */
    CHECK(gM.nfiles == 4);
    n = ReadText("fixtures/meta_g3_512.json", b, (long)sizeof gBuf);
    CHECK(ViaItem(ia, b, n, &gM) == 0 && gM.ncand == 3 && gM.cand[0].rank == MC_RANK_512KB
          && NameEnds(gM.cand[0].name, "voyager_512kb.mp4"));
    n = ReadText("fixtures/meta_multi.json", b, (long)sizeof gBuf);
    mc_set_smooth(0);
    r = ViaItem(ia, b, n, &gM);
    CHECK(r == 0);
    {
        int classic[16], k = gM.ncand;
        for (i = 0; i < k; i++) classic[i] = gM.cand[i].rank;
        for (i = 1; i < k; i++) CHECK(classic[i - 1] <= classic[i]);       /* 0.7b: 512,mpeg4,h264,IA */
    }
    mc_set_smooth(1);
    r = ViaItem(ia, b, n, &gM);
    CHECK(r == 0);
    {   /* 512Kb, then every h.264, then MPEG4, then IA */
        int phase = 0, ok = 1, lastTier = -1;
        for (i = 0; i < gM.ncand; i++)
        {
            int t = gM.cand[i].rank == MC_RANK_512KB ? 0 : gM.cand[i].rank == MC_RANK_H264 ? 1
                    : gM.cand[i].rank == MC_RANK_MPEG4 ? 2 : 3;
            if (t < lastTier) ok = 0;
            lastTier = t;
            phase += t;
        }
        CHECK(ok && gM.cand[0].rank == MC_RANK_512KB && phase > 0);
        CHECK(gM.ncand == 8);                       /* MC_MAXCAND, as in 0.7b */
    }
    /* smooth order is a permutation of the same candidates */
    {
        McMeta a, bm;
        int found = 0, j;
        mc_set_smooth(0);
        ViaItem(ia, b, n, &a);
        mc_set_smooth(1);
        ViaItem(ia, b, n, &bm);
        CHECK(a.ncand == bm.ncand);
        for (i = 0; i < a.ncand; i++)
            for (j = 0; j < bm.ncand; j++)
                if (strcmp(a.cand[i].name, bm.cand[j].name) == 0) { found++; break; }
        CHECK(found == a.ncand);
    }
    /* the collections provider shares it */
    mc_set_smooth(1);
    n = ReadText("fixtures/meta_g3_h264.json", b, (long)sizeof gBuf);
    CHECK(ViaItem(&mc_prov_collections, b, n, &gM) == 0 && NameEnds(gM.cand[0].name, "film_small.mp4"));
    mc_set_smooth(0);
}

static void NasaOrder(void)
{
    const McProvider *p = &mc_prov_nasa;
    long n = ReadText("test07d/fixtures/nasa_asset_synth.json", gBuf, (long)sizeof gBuf);
    McReq rq;
    static const char *smooth[5] = { "~small.mp4", "~mobile.mp4", "~medium.mp4", "~large.mp4", "~orig.mp4" };
    static const char *classic[5] = { "~medium.mp4", "~small.mp4", "~mobile.mp4", "~large.mp4", "~orig.mp4" };
    int i;
    mc_nasa_test_host = NULL;
    mc_set_cpu(0, 0L);
    mc_set_smooth(0);
    p->item_req(p, "Apollo_11_Highlights", &rq);
    CHECK(ViaItem(p, gBuf, n, &gM) == 0 && gM.ncand == 5);
    for (i = 0; i < 5; i++) CHECK(NameEnds(gM.cand[i].name, classic[i]));
    mc_set_smooth(1);
    CHECK(ViaItem(p, gBuf, n, &gM) == 0 && gM.ncand == 5);
    for (i = 0; i < 5; i++) CHECK(NameEnds(gM.cand[i].name, smooth[i]));
    CHECK(!NameEnds(gM.cand[0].name, "~orig.mp4") && !NameEnds(gM.cand[0].name, "~large.mp4"));
    /* smooth also on a (fake) G3 cpu: the same order, whatever the MHz */
    mc_set_cpu(1, 400L);
    CHECK(ViaItem(p, gBuf, n, &gM) == 0);
    for (i = 0; i < 5; i++) CHECK(NameEnds(gM.cand[i].name, smooth[i]));
    mc_set_cpu(0, 0L);
    /* a master .mov with no mp4 at all is still offered (last) */
    {
        const char *only =
            "{\"collection\":{\"items\":[{\"href\":\"http://images-assets.nasa.gov/video/X/X~orig.mov\"},"
            "{\"href\":\"http://images-assets.nasa.gov/video/X/X~large.mp4\"},"
            "{\"href\":\"http://images-assets.nasa.gov/video/X/X~preview.mp4\"},"
            "{\"href\":\"http://images-assets.nasa.gov/video/X/X~small.mp4\"}]}}";
        p->item_req(p, "X", &rq);
        CHECK(ViaItem(p, only, (long)strlen(only), &gM) == 0 && gM.ncand == 3);
        CHECK(NameEnds(gM.cand[0].name, "~small.mp4") && NameEnds(gM.cand[1].name, "~large.mp4")
              && NameEnds(gM.cand[2].name, "~preview.mp4"));
    }
    mc_set_smooth(0);
}

static void PtOrder(void)
{
    const McProvider *p = &mc_prov_peertube;
    long n = ReadText("test07b/fixtures/pt_video_popeye_pres.json", gBuf, (long)sizeof gBuf);
    McReq rq;
    int i, last;
    mc_set_decoder_level(1);
    mc_set_cpu(0, 0L);
    mc_set_smooth(0);
    mc_pt_forget_hosts();
    p->item_req(p, "vod.newellijay.tv/57340f77-6eba-4b6b-af3d-582ac2558149", &rq);
    CHECK(ViaItem(p, gBuf, n, &gM) == 0 && gM.ncand == 4);
    CHECK(gM.cand[0].height == 360);                         /* 0.7b G4: 360 first */
    mc_set_smooth(1);
    mc_pt_forget_hosts();
    p->item_req(p, "vod.newellijay.tv/57340f77-6eba-4b6b-af3d-582ac2558149", &rq);
    CHECK(ViaItem(p, gBuf, n, &gM) == 0 && gM.ncand == 4);
    CHECK(gM.cand[0].height == 144 && gM.cand[1].height == 360 && gM.cand[2].height == 720
          && gM.cand[3].height == 1080);
    last = 0;
    for (i = 0; i < gM.ncand; i++) { CHECK(gM.cand[i].height >= last); last = gM.cand[i].height; }
    mc_set_smooth(0);
    mc_pt_forget_hosts();
}

static void YtOrder(void)
{
    const McProvider *p = &mc_prov_youtube;
    long n;
    int i;
    mc_yt_forget();
    n = ReadText("test07c/fixtures/id1_pl_and.json", gBuf, (long)sizeof gBuf);
    mc_set_cpu(0, 0L);
    mc_set_smooth(0);
    CHECK(ViaItem(p, gBuf, n, &gM) == 0 && gM.nfiles >= 1);
    for (i = 0; i < gM.nfiles; i++) CHECK(gM.files[i].note == MC_FILE_NOTE_NONE);   /* G4/G4: no mark */
    mc_yt_forget();
    mc_set_cpu(1, 400L);
    CHECK(ViaItem(p, gBuf, n, &gM) == 0 && gM.nfiles >= 1);
    for (i = 0; i < gM.nfiles; i++)
        CHECK(gM.files[i].note == MC_FILE_NOTE_STUTTER);   /* G3: shown, streamed, "may stutter" */
    CHECK(gM.ncand == gM.nfiles && gM.cand[0].uoff != 0);   /* still playable */
    {
        int has18 = 0;
        for (i = 0; i < gM.nfiles; i++) if (gM.files[i].itag == 18) has18 = 1;
        CHECK(has18);
    }
    mc_yt_forget();
    mc_set_smooth(1);
    CHECK(ViaItem(p, gBuf, n, &gM) == 0);
    for (i = 1; i < gM.ncand; i++) CHECK(gM.cand[i - 1].height <= gM.cand[i].height);
    mc_set_cpu(0, 0L);
    mc_set_smooth(0);
    mc_yt_forget();
}

int main(int argc, char **argv)
{
    gRoot = argc > 1 ? argv[1] : ".";
    mcp_register(&mc_prov_peertube);
    mcp_register(&mc_prov_youtube);
    mcp_register(&mc_prov_collections);
    mcp_register(&mc_prov_nasa);
    Variant();
    Depth();
    DepthFront();
    Tool();
    IaOrder();
    NasaOrder();
    PtOrder();
    YtOrder();
    printf("mc_test08 (MC_VARIANT_G3=%d): %d passed, %d failed\n", MC_VARIANT_G3, gPass, gFail);
    return gFail ? 1 : 0;
}
