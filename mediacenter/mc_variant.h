/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_variant.h -- (0.8) the build variant of Classic Media Center.

    ONE source tree, TWO CodeWarrior targets in the one project:
      "Media Center 0.8 G4"  MC_VARIANT_G3 = 0  (behaves exactly like 0.7b)
      "Media Center 0.8 G3"  MC_VARIANT_G3 = 1

    Macros only (no prototypes, no types): safe to include first in any
    .c file, Mac-only or portable. NOT a CodeWarrior "prefix file": the
    0.6 project once died with "illegal precompiled header version" when
    a prefix file was set, so every source that needs the variant
    #includes THIS header itself. The value comes from, in this order:
      1. -DMC_VARIANT_G3=0|1 on the compiler line (the host proofs;
         a host compiler without it gets 0);
      2. CodeWarrior (__MWERKS__): #include "mc_target.h": a small file that exists TWICE,
         in the folders "MC08 target G4" and "MC08 target G3", SIBLINGS of
         the project folder (never inside it: {Project} is searched
         recursively). Each CodeWarrior target lists only its own folder
         as a NON-recursive access path (BUILD_NOTES_08.md). A target with
         neither folder fails loudly ("mc_target.h not found"); the file
         carries MC_TARGET_NAME / MC_TARGET_ID, checked here, and the
         launch log prints the name ("target file G3").
*/
#ifndef MC_VARIANT_H
#define MC_VARIANT_H

#ifndef MC_VARIANT_G3
#ifdef __MWERKS__
#include "mc_target.h"
/* the file must say who it is (fix round 1): both macros and they must agree */
#ifndef MC_TARGET_NAME
#error mc_target.h does not define MC_TARGET_NAME
#endif
#ifndef MC_TARGET_ID
#error mc_target.h does not define MC_TARGET_ID
#endif
#if MC_VARIANT_G3 && (MC_TARGET_ID != 3)
#error mc_target.h: MC_VARIANT_G3 is 1 but MC_TARGET_ID is not 3
#endif
#if !MC_VARIANT_G3 && (MC_TARGET_ID != 4)
#error mc_target.h: MC_VARIANT_G3 is 0 but MC_TARGET_ID is not 4
#endif
#else
#define MC_VARIANT_G3 0     /* host compilers: 0 unless -DMC_VARIANT_G3=1 */
#endif
#endif

/* what the launch log prints as "target file": the NAME that the
   mc_target.h found by CodeWarrior carries. Host builds (no file): the
   variant's own name. A wrong/shared file shows up in the log. */
#ifndef MC_TARGET_NAME
#if MC_VARIANT_G3
#define MC_TARGET_NAME "G3"
#else
#define MC_TARGET_NAME "G4"
#endif
#endif

#define MC_VERSION "0.8"

#if MC_VARIANT_G3
#define MC_VARIANT_NAME "G3"
#else
#define MC_VARIANT_NAME "G4"
#endif

/* "0.8 G3" / "0.8 G4" */
#define MC_VERSION_FULL MC_VERSION " " MC_VARIANT_NAME

#endif
