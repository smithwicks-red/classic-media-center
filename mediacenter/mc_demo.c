/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_demo.c -- Classic Media Center 0.6: demo scenes, the U2 font test
    scene and the dump header. See mc_demo.h. The scenes are the U1b
    mock-ups (moved here from mc_skin_render.c unchanged, so the host
    PNGs and the guest's "MC dump N" files show the same thing).
*/
#include <stdio.h>
#include <string.h>
#include "mc_demo.h"

/* ---------------- sample content ---------------- */
static const char *const kHits[] =
{
    "Star Trek: The Original Series (1966-1969)",
    "Star Trek - Where No Man Has Gone Before (pilot, 1965)",
    "Star Trek: The Animated Series",
    "Star Trek Phase II - Come What May",
    "Star Trek Continues - Pilgrim of Eternity",
    "Star Trek: The Motion Picture - trailer (1979)",
    "Leonard Nimoy on The Mike Douglas Show (1975)",
    "Star Trek blooper reel, seasons 1-2",
    "Trek Talk: a fan film documentary",
    "Star Trek Deep Space Nine - promotional reel",
    "Inside Star Trek (Columbia Records, 1976)",
    "Star Trek: New Voyages - In Harm's Way",
    "Star Trek convention, Los Angeles 1986",
    "Starship Exeter - The Savage Empire",
    "Star Trek TOS - The Cage (unaired pilot)",
    "Star Trek: The Next Generation - promo 1987",
    "Star Trek Lives! - 1974 convention film",
    "Star Trek Axanar - Prelude to Axanar",
    "Star Trek fan film - Hidden Frontier",
    "Star Trek Enterprise - launch promo",
    "Star Trek II trailer (1982)",
    "Star Trek: The Experience - Las Vegas",
    "Star Trek Communicator replica review",
    "William Shatner interview, 1968",
    "Star Trek Tribute - 40 years"
};

typedef struct { const char *label, *fmt, *mb, *mark; int dot; int note; } FileRow;

/* labels and sizes: fixtures/jimmy_files.txt (the real item's rows);
   marks: a mix to show every kind; "may stutter" comes from the
   per-file note (McRow.note = MC_NOTE_STUTTER), not from the mark text */
static const FileRow kFiles[] =
{
    { "1x01 - The Cage",                       "h.264",    "376.4", "PLAYS NOW",     MC_DOT_OK, MC_NOTE_NONE },
    { "1x02 - Where No Man Has Gone Before",   "h.264",    "298.7", "plays now?",    MC_DOT_OK_GUESS, MC_NOTE_NONE },
    { "1x03 - The Corbomite Maneuver",         "h.264",    "299.5", "plays now?",    MC_DOT_OK_GUESS, MC_NOTE_STUTTER },
    { "1x04 - Mudd's Women",                   "h.264 IA", "299.0", "will not play", MC_DOT_NO, MC_NOTE_NONE },
    { "1x05 - The Enemy Within",               "h.264",    "298.7", "plays now?",    MC_DOT_OK_GUESS, MC_NOTE_NONE },
    { "1x06 - The Man Trap",                   "h.264",    "299.2", "plays now?",    MC_DOT_OK_GUESS, MC_NOTE_NONE },
    { "1x07 - The Naked Time",                 "MPEG4",    "299.1", "may not play?", MC_DOT_NO_GUESS, MC_NOTE_NONE },
    { "1x08 - Charlie X",                      "h.264",    "299.0", "plays now?",    MC_DOT_OK_GUESS, MC_NOTE_NONE },
    { "1x09 - Balance of Terror",              "h.264",    "299.5", "plays now?",    MC_DOT_OK_GUESS, MC_NOTE_NONE },
    { "1x10 - What are Little Girls Made of",  "h.264",    "298.9", "plays now?",    MC_DOT_OK_GUESS, MC_NOTE_NONE },
    { "1x11 - Dagger of the Mind",             "h.264",    "298.9", "plays now?",    MC_DOT_OK_GUESS, MC_NOTE_NONE },
    { "1x12 - Miri",                           "h.264",    "298.5", "plays now?",    MC_DOT_OK_GUESS, MC_NOTE_NONE }
};

static void cpy(char *d, const char *s, size_t n)
{
    size_t k = strlen(s);
    if (k >= n) k = n - 1;
    memcpy(d, s, k);
    d[k] = 0;
}

static void lcd(McUi *ui, const char *head, const char *detail, const char *right,
                int progress, int glyph)
{
    cpy(ui->lcd_head, head, sizeof ui->lcd_head);
    cpy(ui->lcd_detail, detail, sizeof ui->lcd_detail);
    cpy(ui->lcd_right, right, sizeof ui->lcd_right);
    ui->progress = progress;
    ui->glyph = glyph;
}

static void results(McUi *ui)
{
    int i, n = (int)(sizeof kHits / sizeof kHits[0]);
    ui->screen = MC_SCR_RESULTS;
    cpy(ui->field, "star trek", sizeof ui->field);
    /* MacRoman: 0xD2/0xD3 curly quotes, 0xE1 middle dot */
    cpy(ui->heading, "Results for \xD2star trek\xD3", sizeof ui->heading);
    cpy(ui->head_right, "412 items \xE1 1-25", sizeof ui->head_right);
    for (i = 0; i < n; i++) cpy(ui->rows[i].text, kHits[i], sizeof ui->rows[i].text);
    ui->nrows = n;
    ui->sel = 0;
    ui->more_avail = 1;
    ui->focus = MC_FOC_LIST;
    lcd(ui, "412 items found, showing 1-25.",
        "Pick one and click Play (or press Enter) to see its videos.", "", -1, 0);
}

static void files(McUi *ui)
{
    int i, n = (int)(sizeof kFiles / sizeof kFiles[0]);
    ui->screen = MC_SCR_FILES;
    cpy(ui->field, "star trek", sizeof ui->field);
    cpy(ui->heading, "Star Trek: The Original Series", sizeof ui->heading);
    cpy(ui->head_right, "30 video files", sizeof ui->head_right);
    for (i = 0; i < n; i++)
    {
        McRow *r = &ui->rows[i];
        cpy(r->text, kFiles[i].label, sizeof r->text);
        cpy(r->fmt, kFiles[i].fmt, sizeof r->fmt);
        sprintf(r->size, "%s MB", kFiles[i].mb);
        cpy(r->mark, kFiles[i].mark, sizeof r->mark);
        r->dot = (unsigned char)kFiles[i].dot;
        r->note = (unsigned char)kFiles[i].note;
    }
    ui->nrows = 30;           /* 30 in the item; 12 sample rows + ... */
    for (i = n; i < 30; i++)
    {
        McRow *r = &ui->rows[i];
        sprintf(r->text, "1x%02d - (episode %d)", i + 1, i + 1);
        cpy(r->fmt, "h.264", sizeof r->fmt);
        cpy(r->size, "299.0 MB", sizeof r->size);
        cpy(r->mark, "plays now?", sizeof r->mark);
        r->dot = MC_DOT_OK_GUESS;
    }
    ui->sel = 1;
    ui->focus = MC_FOC_LIST;
    lcd(ui, "30 video files. Pick one and click Play.",
        "\xD2plays now?\xD3 is a guess until you try it; the mark then becomes a fact.",
        "", -1, 0);
}

static const char *const kScene[MC_DEMO_SCENES] =
{
    "1_search", "2_results", "2b_results_play_pressed", "3_files",
    "4_download", "5_confirm", "5b_error", "6_streaming", "6b_quit_warning", "7_inactive",
    "8_youtube_results", "9_collections_browse", "10_nasa_results", "11_youtube_search",
    "20_v10_ia_files", "21_v10_youtube", "22_v10_idle", "23_v10_marks", "24_v10_longest"
};

/* (0.7) source scenes: placeholder rows (title, who, length) */
typedef struct { const char *t, *w, *l; } DemoRow;
static const DemoRow kYt[] =
{
    { "The Computer Chronicles - Macintosh (1984)", "Computer Chronicles", "28:45" },
    { "Mac OS 9 in 2026: is it still usable?", "RetroMacCast", "17:02" },
    { "PowerBook G3 Pismo restoration, part 1", "Vintage Apple Bench", "42:18" },
    { "QuickTime 6 and the H.264 question", "Classic Mac Lab", "9:31" },
    { "Apple Keynote Macworld 1999 (full)", "Apple Archive Channel", "1:52:07" },
    { "How AirPort worked: the 1999 Wi-Fi revolution", "Old Tech Explained", "12:44" },
    { "iMac G3 unboxing, Bondi Blue, sealed box", "Box of Bits", "21:09" },
    { "Mac OS 9 vs Mac OS X 10.0 side by side", "Platinum & Aqua", "15:56" },
    { "Hypercard: the software Apple forgot", "Stack Overflowed", "33:20" },
    { "Copland: the Mac OS that never shipped", "Lost Software Museum", "25:41" },
    { "Booting a Power Mac G4 Cube in 2026", "Cube Fan Club", "11:13" }
};
static const DemoRow kCc[] =
{
    { "Computer Chronicles - Macintosh (1984)", "", "" },
    { "Computer Chronicles - Personal Computers (1983)", "", "" },
    { "Computer Chronicles - Laptops (1984)", "", "" },
    { "Computer Chronicles - Hypercard (1987)", "", "" },
    { "Computer Chronicles - Desktop Publishing (1986)", "", "" },
    { "Computer Chronicles - Macintosh II (1987)", "", "" },
    { "Computer Chronicles - Computer Music (1985)", "", "" },
    { "Computer Chronicles - The Internet (1993)", "", "" },
    { "Computer Chronicles - Power Macintosh (1994)", "", "" },
    { "Computer Chronicles - Mac Clones (1995)", "", "" },
    { "Computer Chronicles - Comdex 1996", "", "" }
};
static const DemoRow kNasa[] =
{
    { "Apollo 11 Launch (as11-launch-16mm)", "KSC, 1969", "" },
    { "Apollo 11 Mission Highlights", "JSC, 1969", "" },
    { "One Small Step: Apollo 11 EVA", "JSC, 1969", "" },
    { "Apollo 11 Crew Press Conference", "MSFC, 1969", "" },
    { "Apollo 11 Splashdown and Recovery", "JSC, 1969", "" },
    { "Saturn V First Stage Separation", "MSFC, 1969", "" },
    { "Apollo 11 50th Anniversary Projection", "HQ, 2019", "" },
    { "Eagle Has Landed: Lunar Module Footage", "JSC, 1969", "" },
    { "Apollo 11 Quarantine Facility Tour", "JSC, 1969", "" },
    { "Mission Control during the landing", "JSC, 1969", "" }
};

static void src_rows(McUi *ui, const DemoRow *r, int n, int cols)
{
    int i;
    ui->screen = MC_SCR_RESULTS;
    for (i = 0; i < n; i++)
    {
        cpy(ui->rows[i].text, r[i].t, sizeof ui->rows[i].text);
        cpy(ui->rows[i].who, r[i].w, sizeof ui->rows[i].who);
        cpy(ui->rows[i].size, r[i].l, sizeof ui->rows[i].size);
    }
    ui->nrows = n;
    ui->cols = cols;
    ui->sel = 1;
    ui->more_avail = 1;
    ui->focus = MC_FOC_LIST;
}

/* ---------------- (1.0) the 640x460 scenes (D1 mock-ups) ---------------- */
typedef struct { const char *t, *d; int dot, note; const char *mark; } V10Row;
static const V10Row kV10Ia[] =
{
    { "The Cage (pilot, colour print)", "63:40", MC_DOT_OK, 0, "plays now" },
    { "1x01 - The Man Trap", "50:12", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "1x02 - Charlie X", "50:18", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "1x03 - Where No Man Has Gone Before", "50:20", MC_DOT_OK, MC_NOTE_STUTTER, "plays now" },
    { "1x04 - The Naked Time", "", MC_DOT_OK, MC_NOTE_HEAVY, "plays now" },
    { "1x05 - The Enemy Within", "50:31", MC_DOT_NO, 0, "will not play" },
    { "1x06 - Mudd's Women", "50:47", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "1x07 - What Are Little Girls Made Of?", "50:05", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "1x08 - Miri", "50:22", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "1x09 - Dagger of the Mind", "50:57", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "1x10 - The Corbomite Maneuver", "50:30", MC_DOT_OK_GUESS, 0, "plays now?" }
};
static const V10Row kV10Yt[] =
{
    { "Apollo 11 launch, restored 4K to 360p", "8:14", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "Eagle has landed: the full descent", "12:03", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "Lunar module descent, colour film", "4:55", MC_DOT_OK, 0, "plays now" },
    { "Armstrong's first step, remastered", "3:21", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "Splashdown and recovery (1969)", "21:40", MC_DOT_OK_GUESS, MC_NOTE_STUTTER, "plays now?" },
    { "Mission control audio, 6 hours", "6:02:11", MC_DOT_OK_GUESS, 0, "plays now?" }
};

/* a synthetic 168x112 poster (host demo only): sky gradient, horizon, a
   bright disc; deterministic integer maths */
static unsigned char gDemoPoster[MC_POSTER_W * MC_POSTER_H * 4];
static const unsigned char *demo_poster(void)
{
    int x, y;
    for (y = 0; y < MC_POSTER_H; y++)
        for (x = 0; x < MC_POSTER_W; x++)
        {
            unsigned char *p = gDemoPoster + ((long)y * MC_POSTER_W + x) * 4;
            long dx = x - 120, dy = y - 34;
            int r, g, b;
            if (dx * dx + dy * dy < 196) { r = 250; g = 236; b = 190; }
            else if (y < 76) { r = 40 + y; g = 60 + y; b = 120 + y; }
            else { r = 70 - (y - 76); g = 64 - (y - 76) / 2; b = 50; }
            if (x < 12 || x >= MC_POSTER_W - 12) { r = g = b = 30; }   /* letterbox */
            p[0] = 0; p[1] = (unsigned char)r; p[2] = (unsigned char)g; p[3] = (unsigned char)b;
        }
    return gDemoPoster;
}

static void v10_rows(McUi *ui, const V10Row *r, int n, int screen)
{
    int i;
    ui->screen = screen;
    for (i = 0; i < n; i++)
    {
        McRow *w = &ui->rows[i];
        cpy(w->text, r[i].t, sizeof w->text);
        cpy(w->dur, r[i].d, sizeof w->dur);
        cpy(w->mark, r[i].mark, sizeof w->mark);
        w->dot = (unsigned char)r[i].dot;
        w->note = (unsigned char)r[i].note;
    }
    ui->nrows = n;
    ui->focus = MC_FOC_LIST;
}

static const V10Row kV10Long[] =
{
    { "A very long title that has to be truncated with an ellipsis at the column edge", "9:59:59", MC_DOT_NO, 0, "will not play" },
    { "Second row, the widest marks", "6:02:11", MC_DOT_OK_GUESS, 0, "plays now?" },
    { "Third row: stutter", "1:02:03", MC_DOT_OK, MC_NOTE_STUTTER, "may stutter" },
    { "Fourth row: heavy", "88:88", MC_DOT_OK, MC_NOTE_HEAVY, "too heavy" },
    { "Fifth row: plays now", "0:59", MC_DOT_OK, 0, "plays now" }
};

static void v10_scene(int k, McUi *ui)
{
    cpy(ui->src_label, k == 15 ? "YouTube" : "Internet Archive", sizeof ui->src_label);
    switch (k)
    {
    case 14:
        cpy(ui->field, "star trek", sizeof ui->field);
        cpy(ui->heading, "Star Trek: The Original Series", sizeof ui->heading);
        cpy(ui->head_right, "50 video files", sizeof ui->head_right);
        v10_rows(ui, kV10Ia, (int)(sizeof kV10Ia / sizeof kV10Ia[0]), MC_SCR_FILES);
        ui->nrows = 50;
        { int i; for (i = 11; i < 50; i++) { sprintf(ui->rows[i].text, "1x%02d", i); ui->rows[i].dot = MC_DOT_OK_GUESS; cpy(ui->rows[i].mark, "plays now?", sizeof ui->rows[i].mark); } }
        ui->sel = 0;
        ui->busy = 0; ui->serving = 1;
        cpy(ui->det_title, "The Cage", sizeof ui->det_title);
        cpy(ui->det_meta1, "1965 \341 63:40 \341 640x480", sizeof ui->det_meta1);
        cpy(ui->det_meta2, "H.264 High \341 376 MB", sizeof ui->det_meta2);
        mc_ui_wrap2("The first pilot, with Jeffrey Hunter as Captain Pike; unaired until 1988. Colour print.",
                    mc_ui_desc_cols(), ui->det_desc[0], ui->det_desc[1], (int)sizeof ui->det_desc[0]);
        cpy(ui->det_mark, "plays now on this G4", sizeof ui->det_mark);
        ui->det_dot = MC_DOT_OK;
        ui->poster = MC_PST_IMAGE;
        ui->poster_xrgb = demo_poster();
        lcd(ui, "Streaming over the secure proxy \341 buffering 64%", "", "426 KB/s", 640, 0);
        cpy(ui->lcd_hint, "The Cage \341 23.5 of 36.7 MB buffered \341 Stop or Command-period cancels",
            sizeof ui->lcd_hint);
        break;
    case 15:
        cpy(ui->field, "apollo 11 restored", sizeof ui->field);
        cpy(ui->heading, "YouTube: \322apollo 11 restored\323", sizeof ui->heading);
        cpy(ui->head_right, "20 results \341 page 1", sizeof ui->head_right);
        v10_rows(ui, kV10Yt, (int)(sizeof kV10Yt / sizeof kV10Yt[0]), MC_SCR_RESULTS);
        ui->cols = 1;
        ui->more_avail = 1;
        ui->sel = 2;
        cpy(ui->det_title, "Lunar module descent, colour film", sizeof ui->det_title);
        cpy(ui->det_meta1, "2019 \341 4:55 \341 640x360", sizeof ui->det_meta1);
        cpy(ui->det_meta2, "H.264 Baseline \341 18 MB", sizeof ui->det_meta2);
        mc_ui_wrap2("Sixteen-millimetre footage from the descent camera, cleaned and re-timed.",
                    mc_ui_desc_cols(), ui->det_desc[0], ui->det_desc[1], (int)sizeof ui->det_desc[0]);
        cpy(ui->det_mark, "plays now on this G4", sizeof ui->det_mark);
        ui->det_dot = MC_DOT_OK;
        ui->poster = MC_PST_LOADING;
        ui->poster_prog = 200;
        lcd(ui, "Ready \341 20 results from YouTube (via proxy)", "", "", -1, 0);
        cpy(ui->lcd_hint, "Return plays the selection \341 Command-] shows more results", sizeof ui->lcd_hint);
        break;
    case 16:
        cpy(ui->placeholder, "Search Internet Archive", sizeof ui->placeholder);
        cpy(ui->heading, "Classic Media Center", sizeof ui->heading);
        cpy(ui->list_hint, "Type a title, then press Return.", sizeof ui->list_hint);
        lcd(ui, "Ready.", "", "", -1, 0);
        cpy(ui->lcd_hint, "Type a search above. Options \310 Download First helps on slow links.",
            sizeof ui->lcd_hint);
        break;
    case 18:                    /* (F11) longest strings: every box at its widest */
        cpy(ui->src_label, "Archive Collections", sizeof ui->src_label);
        cpy(ui->sub_label, "Moving Image Archive", sizeof ui->sub_label);
        cpy(ui->field, "wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww", sizeof ui->field);
        cpy(ui->heading, "Collection: Prelinger Archives", sizeof ui->heading);
        cpy(ui->head_right, "50 video files", sizeof ui->head_right);
        v10_rows(ui, kV10Long, (int)(sizeof kV10Long / sizeof kV10Long[0]), MC_SCR_FILES);
        ui->sel = 0;
        cpy(ui->det_title, "A very long film title that must not run out of its panel", sizeof ui->det_title);
        cpy(ui->det_meta1, "1966 \341 1:02:03 \341 1920x1080", sizeof ui->det_meta1);
        cpy(ui->det_meta2, "H.264 Baseline \341 1.94 GB", sizeof ui->det_meta2);
        mc_ui_wrap2("A rather long description that keeps going well past two lines of the details panel, so the second line must end with an ellipsis.",
                    mc_ui_desc_cols(), ui->det_desc[0], ui->det_desc[1], (int)sizeof ui->det_desc[0]);
        cpy(ui->det_mark, "may stutter on this G3", sizeof ui->det_mark);
        ui->det_dot = MC_DOT_WARN;
        ui->poster = MC_PST_LOADING; ui->poster_prog = 500;
        lcd(ui, "Predicted 12.2 fps painted of 29.97 on this G3 (500 MHz) and more", "", "1426 KB/s", 500, MC_GLYPH_WARN);
        cpy(ui->lcd_hint, "A hint line that is far longer than the LCD can hold in one line, so it is cut in the middle with an ellipsis, as the drawing code does", sizeof ui->lcd_hint);
        break;
    default:                    /* 17: every mark, G3 build, inactive poster off */
        cpy(ui->heading, "Marks on a G3", sizeof ui->heading);
        cpy(ui->head_right, "11 video files", sizeof ui->head_right);
        v10_rows(ui, kV10Ia, (int)(sizeof kV10Ia / sizeof kV10Ia[0]), MC_SCR_FILES);
        ui->sel = 3;
        cpy(ui->det_title, "1x03 - Where No Man Has Gone Before", sizeof ui->det_title);
        cpy(ui->det_meta1, "1966 \341 50:20 \341 640x480", sizeof ui->det_meta1);
        cpy(ui->det_meta2, "H.264 Baseline \341 290 MB", sizeof ui->det_meta2);
        cpy(ui->det_mark, "may stutter on this G3", sizeof ui->det_mark);
        ui->det_dot = MC_DOT_WARN;
        ui->poster = MC_PST_FALLBACK;
        lcd(ui, "Predicted 12.2 fps painted of 29.97 on this G3 (500 MHz)", "", "", -1, MC_GLYPH_WARN);
        cpy(ui->lcd_hint, "Try a 320x240 file, or Download First.", sizeof ui->lcd_hint);
        break;
    }
}

int mc_demo_scene(int k, McUi *ui)
{
    int large = k >= MC_DEMO_L_FIRST && k <= MC_DEMO_L_LAST;
    if (!large && (k < 0 || k >= MC_DEMO_SCENES)) return -1;
    if (large) k -= MC_DEMO_L_FIRST - MC_DEMO_V10_FIRST;       /* (F12) the same five scenes in the Large layout */
    mc_ui_layout(large ? MC_LAYOUT_LARGE : k >= MC_DEMO_V10_FIRST);
    mc_ui_init(ui);
    if (k >= MC_DEMO_V10_FIRST)
    {
        ui->draw_field_text = 1;
        v10_scene(k, ui);
        mc_ui_sync(ui);
        mc_ui_dirty_all(ui);
        return 0;
    }
    ui->draw_field_text = 1;
    switch (k)
    {
    case 0:
        cpy(ui->list_hint, "Films from the Internet Archive", sizeof ui->list_hint);
        lcd(ui, "Type a word or two (e.g. popeye) and press Return.",
            "Decoder 17 + AVCDecLib found: Baseline, Main and High films play.",
            "", -1, 0);
        break;
    case 1: results(ui); break;
    case 2: results(ui); ui->pressed = W_PLAY; break;
    case 3: files(ui); ui->dl_first = 1; break;
    case 4:
        files(ui);
        ui->busy = 1;
        lcd(ui, "Downloading 41%",
            "1x02 - Where No Man Has Gone Before.mov \xE1 122.5 of 298.7 MB \xE1 about 7 min left",
            "426 KB/s", 410, 0);
        break;
    case 5:
        files(ui);
        lcd(ui, "This film is 298 MB: about 12 minutes to download.",
            "At 430 KB/s. Click Play again to download it; anything else cancels.",
            "", -1, MC_GLYPH_WARN);
        break;
    case 6:
        cpy(ui->field, "popeye", sizeof ui->field);
        ui->focus = MC_FOC_FIELD;
        cpy(ui->list_hint, "No results", sizeof ui->list_hint);
        lcd(ui, "Could not connect to the server (error -3155).",
            "archive.org did not answer. Check the network, then Search again.",
            "", -1, MC_GLYPH_ERROR);
        break;
    case 7:
        files(ui);
        ui->busy = 1;           /* buffering: busy AND serving; Stop ends both */
        ui->serving = 1;
        lcd(ui, "Streaming via secure proxy \xE1 buffering 64%",
            "QuickTime Player opens it at 100% \xE1 ia601304.us.archive.org (https)",
            "212 KB/s", 640, MC_GLYPH_BUSY);
        break;
    case 8:
        files(ui);              /* streaming, QuickTime already playing: idle but serving */
        ui->serving = 1;
        mc_ui_sync(ui);
        lcd(ui, "Streaming to QuickTime Player.", "ia601304.us.archive.org (https)",
            "212 KB/s", -1, MC_GLYPH_BUSY);
        mc_ui_quit_request(ui);      /* first Quit: the LCD warning */
        break;
    case 9:
        results(ui);
        ui->active = 0;
        break;
    case 10:                    /* (0.7) YouTube results: title | channel | m:ss */
        cpy(ui->src_label, "YouTube", sizeof ui->src_label);
        cpy(ui->field, "mac os 9", sizeof ui->field);
        cpy(ui->heading, "Results for \xD2mac os 9\xD3", sizeof ui->heading);
        cpy(ui->head_right, "1-20", sizeof ui->head_right);
        src_rows(ui, kYt, (int)(sizeof kYt / sizeof kYt[0]), 1);
        lcd(ui, "YouTube \xE1 360p \xE1 via local proxy",
            "Showing 1-20. Pick one and click Play (or press Enter) to see its videos.", "", -1, 0);
        break;
    case 11:                    /* (0.7) Archive Collections: the 2nd pop-up, browse */
        cpy(ui->src_label, "Archive Collections", sizeof ui->src_label);
        cpy(ui->sub_label, "Computer Chronicles", sizeof ui->sub_label);
        cpy(ui->placeholder, "Browse Computer Chronicles", sizeof ui->placeholder);
        cpy(ui->heading, "Computer Chronicles", sizeof ui->heading);
        cpy(ui->head_right, "312 items \xE1 1-25", sizeof ui->head_right);
        src_rows(ui, kCc, (int)(sizeof kCc / sizeof kCc[0]), 0);
        lcd(ui, "Archive Collections \xE1 Computer Chronicles",
            "312 items, showing 1-25. Pick one and click Play to see its videos.", "", -1, 0);
        break;
    case 12:                    /* (0.7) NASA: center, year */
        cpy(ui->src_label, "NASA", sizeof ui->src_label);
        cpy(ui->field, "apollo 11", sizeof ui->field);
        cpy(ui->heading, "Results for \xD2" "apollo 11\xD3", sizeof ui->heading);
        cpy(ui->head_right, "188 items \xE1 1-25", sizeof ui->head_right);
        src_rows(ui, kNasa, (int)(sizeof kNasa / sizeof kNasa[0]), 1);
        lcd(ui, "NASA Image and Video Library \xE1 via local proxy",
            "188 items found, showing 1-25. Pick one and click Play to see its videos.", "", -1, 0);
        break;
    case 13:                    /* (0.7) a new source picked: empty, its placeholder */
        cpy(ui->src_label, "YouTube", sizeof ui->src_label);
        cpy(ui->placeholder, "Search YouTube", sizeof ui->placeholder);
        cpy(ui->list_hint, "Videos from YouTube", sizeof ui->list_hint);
        lcd(ui, "YouTube \xE1 360p \xE1 via local proxy",
            "Type a word or two and press Return.", "", -1, 0);
        break;
    }
    mc_ui_sync(ui);
    mc_ui_dirty_all(ui);
    return 0;
}

const char *mc_demo_name(int n)
{
    if (n >= 0 && n < MC_DEMO_SCENES) return kScene[n];
    if (n >= MC_DEMO_L_FIRST && n <= MC_DEMO_L_LAST)
    {   /* (F12) */
        static const char *const kL[5] = { "60_L_ia_files", "61_L_youtube", "62_L_idle", "63_L_marks", "64_L_longest" };
        return kL[n - MC_DEMO_L_FIRST];
    }
    if (n == MC_DEMO_FONTTEST) return "50_font_test";
    if (n == MC_DEMO_LIVE) return "99_live";
    return NULL;
}

/* ---------------- the U2 font test ---------------- */
#define FT_TOP    30
#define FT_ROW_H  38
#define FT_LEFT_L 14
#define FT_LEFT_R 236
#define FT_WELL_L 244
#define FT_WELL_R 468

typedef struct { int role, size; const char *label; } FtRow;
static const FtRow kFt[MC_FT_ROWS] =
{
    { MC_F_HEAD,      18, "heading chain, 18 pt" },
    { MC_F_TEST_MCG,  14, "MC Garamond 14 pt" },
    { MC_F_TEST_MCG,  18, "MC Garamond 18 pt" },
    { MC_F_TEST_MCG,  20, "MC Garamond 20 pt" },
    { MC_F_TEST_MCG,  24, "MC Garamond 24 pt" },
    { MC_F_TEST_HOEF, 18, "Hoefler Text 18 pt" },
    { MC_F_TEST_PAL,  18, "Palatino 18 pt" }
};

static void ft_well(McRect *r)
{
    mc_rect_set(r, FT_WELL_L, FT_TOP - 2, FT_WELL_R, FT_TOP + MC_FT_ROWS * FT_ROW_H + 2);
}

static void ft_info(McRect *r)
{
    mc_rect_set(r, 12, 304, 468, 352);
}

void mc_demo_font_render(McCanvas *cv, const McRect *clip)
{
    McRect c, r;
    McRect save = cv->clip;
    if (!mc_rect_sect(clip, &cv->clip, &c)) return;
    cv->clip = c;
    mc_skin_metal(cv, &c);
    mc_skin_frame(cv, MC_TITLE_H);
    ft_well(&r);
    mc_skin_list_well(cv, &r, 0);
    ft_info(&r);
    mc_skin_lcd(cv, &r);
    cv->clip = save;
}

static void ft_run(McRun *u, const char *text, int l, int t, int r, int b,
                   int base, int role, int size, int v, int emboss)
{
    size_t k = strlen(text);
    if (k >= sizeof u->text) k = sizeof u->text - 1;
    memcpy(u->text, text, k);
    u->text[k] = 0;
    mc_rect_set(&u->box, l, t, r, b);
    u->base = (short)base;
    u->role = (unsigned char)role;
    u->size = (unsigned char)size;
    u->align = (unsigned char)(role == MC_F_TITLE ? MC_AL_CENTER : MC_AL_LEFT);
    u->trunc = MC_TR_END;
    u->rgb[0] = u->rgb[1] = (unsigned char)v;
    u->rgb[2] = (unsigned char)(v + 2 > 255 ? 255 : v + 2);
    u->emboss = (unsigned char)emboss;
}

int mc_demo_font_runs(const McRect *clip, const char *info1,
                      const char *info2, McRun *out, int max)
{
    McRun  tmp;
    McRect o;
    int    n = 0, i, side;
    /* MacRoman 0xD2/0xD3: curly quotes */
    const char *sample = "Results for \xD2star trek\xD3";

#define FT_ADD(args) do { ft_run args; \
        if (n < max && mc_rect_sect(&tmp.box, clip, &o)) out[n++] = tmp; } while (0)

    FT_ADD((&tmp, "U2 font test", 44, 0, 436, MC_TITLE_H, 17, MC_F_TITLE, 16, 34, 1));
    for (i = 0; i < MC_FT_ROWS; i++)
    {
        int y0 = FT_TOP + i * FT_ROW_H;
        for (side = 0; side < 2; side++)
        {
            int l = side ? FT_WELL_L + 8 : FT_LEFT_L;
            int r = side ? FT_WELL_R - 6 : FT_LEFT_R;
            FT_ADD((&tmp, kFt[i].label, l, y0, r, y0 + 12, y0 + 10, MC_F_SMALL, 9,
                    side ? 110 : 70, 0));
            FT_ADD((&tmp, sample, l, y0 + 12, r, y0 + FT_ROW_H, y0 + 33,
                    kFt[i].role, kFt[i].size, side ? 20 : 30, side ? 0 : 1));
        }
    }
    if (info1 != NULL)
        FT_ADD((&tmp, info1, 22, 306, 458, 326, 321, MC_F_LCD, 12, 34, 0));
    if (info2 != NULL)
        FT_ADD((&tmp, info2, 22, 328, 458, 346, 341, MC_F_SMALL, 10, 70, 0));
#undef FT_ADD
    return n;
}

/* ---------------- dump header ---------------- */
static void be32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)((v >> 24) & 0xFFUL);
    p[1] = (unsigned char)((v >> 16) & 0xFFUL);
    p[2] = (unsigned char)((v >> 8) & 0xFFUL);
    p[3] = (unsigned char)(v & 0xFFUL);
}

void mc_dump_header(unsigned char *h, long width, long height, long rowBytes)
{
    h[0] = 'M'; h[1] = 'C'; h[2] = 'D'; h[3] = '1';
    be32(h + 4, (unsigned long)width);
    be32(h + 8, (unsigned long)height);
    be32(h + 12, (unsigned long)rowBytes);
}
