/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_opts.h -- (0.8) variant-dependent options and CPU/variant notes.
    Strict C89, portable (no Mac headers): host-tested.

    PREFS. "Media Center Prefs" keeps its 0.7 lines (source=, sub=, see
    mcp_prefs_text) and gets up to four more, key=value, CR line ends,
    written ONLY when different from the build's default (so a G4 build
    with default options writes exactly the 0.7b file):
        depth16=on|off          Thousands of colours while playing
                                (default: on in the G3 build, off in the G4)
        order=smooth|sharp      rendition order (default smooth)
        decoder_skip=auto|never the decoder's frame-skip level (default auto)
        g4_hint=shown           the one-time "G3 build plays better" hint
    PLANNED reader of decoder_skip (NOT built; the decoder is untouched):
    Media Center will mirror the value into a one-line text file
    "H264 Decoder Prefs" ("skip=auto" or "skip=never" CR) in the
    Preferences folder, which the QuickTime component reads when a movie
    opens; absent file = auto. Until then the line is only stored.
*/
#ifndef MC_OPTS_H
#define MC_OPTS_H

typedef struct McOpts
{
    int depth16;        /* 1 = switch to Thousands while playing        */
    int smooth;         /* 1 = smooth first, 0 = sharp first            */
    int skip_never;     /* 1 = decoder_skip=never, 0 = auto             */
    int hint_shown;     /* 1 = the G4-on-G3 hint was shown before       */
} McOpts;

void mo_defaults(McOpts *o, int variant_g3);
/* the 0.8 lines for the prefs file (not the source=/sub= lines). Empty
   string when everything is at its default. Returns the length. */
long mo_prefs_text(const McOpts *o, int variant_g3, char *out, long outMax);
/* every line of text (CR/LF/CRLF); unknown lines and keys are ignored.
   Returns how many lines were used. */
int  mo_prefs_apply(McOpts *o, const char *text);

/* rendition order really applied: smooth only when asked for AND the
   CPU is a G3 or this is the G3 build (G4 build on a G4: never) */
int  mo_smooth_active(const McOpts *o, int variant_g3, int cpu_g3);

/* ---- CPU facts and the variant ---- */
#define MCV_NOTE_NONE      0
#define MCV_NOTE_G3_ON_G4  1   /* G3 build, AltiVec present: runs normally */
#define MCV_NOTE_G4_ON_G3  2   /* G4 build on a G3: one-time hint          */
/* has_altivec: Gestalt 'ppcf' bit 4 (gestaltPowerPCHasVectorInstructions) */
int  mcv_note(int variant_g3, int cpu_g3, int has_altivec);
/* "0.8 G4" / "0.8 G3" / "0.8 G3 (G3 build on a G4)" */
void mcv_banner(int variant_g3, int cpu_g3, int has_altivec, char *out, long outMax);
/* the one-time hint (G4 build on a G3), a status/LCD line, not an alert */
#define MCV_HINT_G4_ON_G3 "This is the G4 build; the G3 build plays better on this Mac."
/* 'ppcf' value -> AltiVec bit */
int  mcv_altivec_from_ppcf(unsigned long ppcf);

#endif
