/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_depth_mac.h -- (0.8) the Toolbox side of the screen-depth switch.
    MAC ONLY (CodeWarrior, Universal Interfaces 3.4.1: Quickdraw.h).
    The SAME file mc_depth_mac.c is compiled into Media Center (both
    targets) and into the Depth Switch tool. Generic QuickDraw only:
    HasDepth / SetDepth on a GDevice. No ATI, no OpenGL, no DrawSprocket,
    no RAVE, no video overlay. Never changes the resolution.
*/
#ifndef MC_DEPTH_MAC_H
#define MC_DEPTH_MAC_H

#include <Quickdraw.h>

GDHandle mdm_main(void);
/* the device whose rectangle holds the centre of globalRect, else main */
GDHandle mdm_device_under(const Rect *globalRect);
/* current bits per pixel of gd (0 = no device) */
short    mdm_depth(GDHandle gd);
/* 1 = gd offers this depth at its current resolution (HasDepth) */
int      mdm_has(GDHandle gd, short depth);
/* 0 = ok, else the OSErr (or -1 for a bad device). depth must be 8, 16
   or 32; SetDepth keeps the resolution. */
short    mdm_set(GDHandle gd, short depth);

#endif
