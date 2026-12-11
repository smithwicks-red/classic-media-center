/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_depth_mac.c -- (0.8) HasDepth / SetDepth on a GDevice. MAC ONLY.
    Shared by Media Center ("Media Center 0.8 G4" and "... G3" targets)
    and tools/depthswitch/DepthSwitch.c. See mc_depth_mac.h.

    SetDepth(gd, depth, whichFlags, flags): whichFlags = 1 << gdDevType
    says "look at the colour/grey bit", flags = 1 for a colour device and
    0 for a grey one, copied from the device itself, so a grey device is
    never turned into a colour one. The device's resolution (gdRect) is
    not an argument: it does not change.
*/
#include <Quickdraw.h>
#include <Palettes.h>   /* (guest fix) HasDepth/SetDepth live here in UI 3.x */
#include "mc_depth_mac.h"

GDHandle mdm_main(void)
{
    return GetMainDevice();
}

GDHandle mdm_device_under(const Rect *globalRect)
{
    GDHandle gd;
    Point    c;
    if (globalRect != NULL)
    {
        c.h = (short)((globalRect->left + globalRect->right) / 2);
        c.v = (short)((globalRect->top + globalRect->bottom) / 2);
        for (gd = GetDeviceList(); gd != NULL; gd = GetNextDevice(gd))
            if (TestDeviceAttribute(gd, screenDevice)
                && TestDeviceAttribute(gd, screenActive)
                && PtInRect(c, &(**gd).gdRect))
                return gd;
    }
    return GetMainDevice();
}

short mdm_depth(GDHandle gd)
{
    if (gd == NULL || *gd == NULL || (**gd).gdPMap == NULL) return 0;
    return (**(**gd).gdPMap).pixelSize;
}

static short ColourFlag(GDHandle gd)
{
    return TestDeviceAttribute(gd, gdDevType) ? 1 : 0;
}

int mdm_has(GDHandle gd, short depth)
{
    if (gd == NULL) return 0;
    return HasDepth(gd, depth, (short)(1 << gdDevType), ColourFlag(gd)) != 0;
}

short mdm_set(GDHandle gd, short depth)
{
    if (gd == NULL) return -1;
    return (short)SetDepth(gd, depth, (short)(1 << gdDevType), ColourFlag(gd));
}
