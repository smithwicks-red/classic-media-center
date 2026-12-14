/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/* mc_dlg_render.c -- (F12) host renders of Preferences / Help / Credits / About in both layouts.
   usage: mc_dlg_render OUTDIR  -> OUTDIR/<name>.xrgb .runs .dim (read by test06/mc_mock.py and test10/fit_test.py) */
#include <stdio.h>
#include <string.h>
#include "mc_dlg.h"
#include "mc_opts.h"
static unsigned char gPix[800 * 600 * 4];
static McRun gRuns[64];
int main(int argc, char **argv)
{
    static const char *const kn[4] = { "prefs", "help", "credits", "about" };
    int kind, mode, g3, n, i;
    if (argc < 2) return 2;
    for (mode = 1; mode <= 2; mode++)
        for (kind = 0; kind < 4; kind++)
            for (g3 = 0; g3 < (kind == MC_DLG_PREFS ? 2 : 1); g3++)
            {
                McDlgGeom g; McCanvas cv; char p[512]; FILE *f;
                mc_ui_layout(mode);
                mc_dlg_geom(kind, mode, g3, &g);
                memset(gPix, 0, sizeof gPix);
                mc_canvas_init(&cv, gPix, (long)g.w * 4, g.w, g.h);
                mc_dlg_render(kind, mode, g3, &cv);
                n = mc_dlg_runs(kind, mode, g3, "Automatic", gRuns, 64);
                sprintf(p, "%s/%d_%s_%s%s.xrgb", argv[1], 30 + mode * 10 + kind, mode == 2 ? "L" : "C", kn[kind], g3 ? "_g3" : "");
                f = fopen(p, "wb"); if (!f) return 1; fwrite(gPix, 1, (size_t)g.w * g.h * 4, f); fclose(f);
                strcpy(p + strlen(p) - 4, "dim"); f = fopen(p, "w"); fprintf(f, "%d %d\n", g.w, g.h); fclose(f);
                strcpy(p + strlen(p) - 3, "runs"); f = fopen(p, "w");
                for (i = 0; i < n; i++)
                {
                    const McRun *u = &gRuns[i]; const unsigned char *t = (const unsigned char *)u->text; int k;
                    fprintf(f, "%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t", u->role, u->size, u->align, u->trunc, u->rgb[0], u->rgb[1], u->rgb[2], u->emboss, u->box.l, u->box.t, u->box.r, u->box.b, u->base);
                    for (k = 0; t[k]; k++) fprintf(f, "%02X", t[k]);
                    fprintf(f, "\n");
                }
                fclose(f);
            }
    return 0;
}
