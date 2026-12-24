/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_layout.c -- Classic Media Center 0.6 UI model (U1b + U3: no
    collapse button). See mc_layout.h.
*/
#include <string.h>
#include "mc_layout.h"
#include "mc_dlg.h"
#include "mc_variant.h"

/* ---------------- the widget tables (l, t, r, b) ---------------- */
/* (0.6) 480x360 */
static const McRect kRects06[W_COUNT] =
{
    {   0,   0, 480,  24 },     /* W_TITLE    */
    {   9,   6,  21,  18 },     /* W_CLOSE    */
    {  25,   6,  37,  18 },     /* W_SHADE    */
    {  12,  31, 382,  53 },     /* W_FIELD    */
    { 390,  30, 468,  54 },     /* W_SEARCH   */
    {  14,  58, 466,  76 },     /* W_HEADING  */
    {  12,  77, 468, 239 },     /* W_LIST     */
    {  12, 245, 468, 291 },     /* W_LCD      */
    {  14, 298, 126, 313 },     /* W_DLFIRST  (box + label) */
    { 134, 298, 356, 313 },     /* W_INSECURE */
    {  12, 321,  80, 345 },     /* W_BACK     */
    {  86, 321, 186, 345 },     /* W_MORE     */
    { 300, 321, 372, 345 },     /* W_STOP     */
    { 384, 321, 468, 345 },     /* W_PLAY     */
    {  12,  31, 140,  53 },     /* W_SOURCE   (0.7) */
    { 300,  57, 466,  75 },     /* W_SUB      (0.7) */
    {   0,   0,   0,   0 }      /* W_DETAILS  (1.0 only) */
};
/* (0.7) the field beside the source pop-up (0.6 layout only) */
static const McRect kFieldSrc = { 146, 31, 382, 53 };

/* (F12) the 1.0 layouts: ONE table per layout, every number the drawing code uses. Compact = the F11b 640x460 (12 pt
   body); Large = 760x540 (14 pt body, 18 pt headings, 20 pt title), picked on screens >= 1024x768 (mc_opts: mo_layout_pick).
   The 0.6 layout keeps its own constants (kRects06, LIST_IN macros below), so its goldens stay byte-identical. */
typedef struct { short l, t, r, b, base; } McTb;      /* a text box and its baseline */
enum { DT_TITLE, DT_M1, DT_M2, DT_D0, DT_D1, DT_MARK, DT_NO0, DT_NO1, DT_NO2, DT_COUNT };
typedef struct
{
    short w, h, title_h, title_pt, title_base, head_pt, body_pt, dtitle_pt, mono_pt, mono_w, desc_cols;
    McRect rect[W_COUNT];
    McRect in;                       /* rows + scroller inside the list well */
    short  scroll_w, row_h;
    McRect hdr; short hdr_base;      /* column header fill (the rule is the row below hdr.b) */
    short  c_title_l, c_title_r, c_len_l, c_len_r, c_dot, c_mark_l, c_mark_r;
    short  row_base, dot_dy, hint_dy;
    short  ctl_base, btn_base, sub_base, head_base, hr_dy, fld_dx, fld_dy, ph_dx, src_dx, src_rx, sub_dx, sub_rx, caret_in;
    short  head_sub_r, hr_sub_l, hr_sub_r, head_r, hr_l, hr_r;     /* heading / count line, with and without the sub pop-up */
    McRect poster;
    McTb   d[DT_COUNT];
    short  det_dot_x, det_dot_y;
    McRect lcd_glyph, lcd_prog; short lcd_bang_base;
    short  lcd_tl_g, lcd_tl, lcd_rl, lcd_r, lcd_rr;                /* text left (glyph / none), right box l, r edge, head r when no rate */
    McTb   lcd_row1, lcd_hint_p, lcd_hint;                          /* status row; hint with / without the progress bar */
    short  close_l, close_t;
} McGeom;

static const McGeom kGeom10[2] =
{
 {  /* Compact 640x460 (F11b, unchanged) */
    640, 460, 26, 16, 19, 16, 12, 14, 12, 7, 32,
    {
        {   0,   0, 640,  26 }, {   9,   7,  21,  19 }, {  25,   7,  37,  19 }, { 174,  41, 514,  63 },
        { 524,  40, 624,  64 }, {  16,  68, 404,  90 }, {  16,  92, 404, 334 }, {  16, 346, 624, 406 },
        {   0,   0,   0,   0 }, {   0,   0,   0,   0 }, {  16, 416, 102, 440 }, { 112, 416, 224, 440 },
        { 432, 416, 518, 440 }, { 528, 416, 624, 440 }, {  16,  41, 164,  63 }, { 254,  69, 404,  89 },
        { 416,  92, 624, 334 }
    },
    {  17, 113, 403, 333 }, 15, 22,
    {  17,  93, 402, 112 }, 107,
    26, 236, 238, 296, 310, 320, 386,
    15, 11, 4,
    15, 16, 14, 16, 2, 8, 2, 12, 10, 22, 8, 20, 5,
    156, 158, 250, 280, 282, 404,
    { 436, 104, 604, 216 },
    {   /* DT_TITLE */ { 436, 222, 604, 242, 236 }, { 436, 243, 604, 258, 254 }, { 436, 258, 604, 273, 269 },
        { 436, 275, 604, 290, 287 }, { 436, 290, 604, 305, 302 }, { 450, 309, 614, 326, 322 },
        { 420, 224, 620, 244, 240 }, { 420, 248, 620, 264, 261 }, { 420, 264, 620, 280, 277 } },
    440, 318,
    {  24, 353,  40, 369 }, {  32, 375, 608, 385 }, 365,
    46, 32, 504, 608, 608,
    {  0, 352, 0, 370, 366 }, {  0, 387, 608, 402, 399 }, {  0, 374, 608, 392, 388 },
    9, 7
 },
 {  /* Large 760x540: 14 pt body, 18 pt headings, 20 pt title, Monaco 14 (8 px per character) */
    760, 540, 30, 20, 22, 18, 14, 18, 14, 8, 36,
    {
        {   0,   0, 760,  30 }, {  10,   9,  22,  21 }, {  26,   9,  38,  21 }, { 192,  42, 630,  68 },
        { 640,  41, 744,  69 }, {  16,  76, 472, 102 }, {  16, 108, 472, 394 }, {  16, 406, 744, 478 },
        {   0,   0,   0,   0 }, {   0,   0,   0,   0 }, {  16, 492, 114, 520 }, { 126, 492, 254, 520 },
        { 526, 492, 628, 520 }, { 640, 492, 744, 520 }, {  16,  42, 182,  68 }, { 306,  77, 472, 101 },
        { 484, 108, 744, 394 }
    },
    {  17, 133, 471, 393 }, 15, 26,
    {  17, 109, 470, 132 }, 126,
    28, 262, 264, 340, 356, 368, 452,
    18, 13, 5,
    17, 19, 17, 19, 2, 8, 2, 12, 12, 24, 8, 24, 6,
    170, 172, 300, 320, 322, 472,
    { 530, 122, 698, 234 },
    {   { 500, 244, 728, 270, 262 }, { 500, 272, 728, 292, 287 }, { 500, 293, 728, 313, 308 },
        { 500, 318, 728, 338, 333 }, { 500, 339, 728, 359, 354 }, { 518, 364, 736, 384, 379 },
        { 492, 244, 736, 270, 262 }, { 492, 276, 736, 296, 291 }, { 492, 296, 736, 316, 311 } },
    508, 374,
    {  26, 414,  44, 432 }, {  34, 438, 726, 449 }, 428,
    54, 34, 616, 732, 732,
    {  0, 413, 0, 433, 428 }, {  0, 452, 732, 470, 466 }, {  0, 437, 732, 457, 451 },
    10, 9
 }
};
static const McGeom *G = &kGeom10[0];
static const McRect *kRects = kRects06;
static int gV10 = 0, gMode = 0;

static const char *const kLabels[W_COUNT] =
{
    "Classic Media Center", "", "", "", "Search", "", "", "",
    "Download first", "Skip certificate checks (unsafe)",
    "Back", "More results", "Stop", "Play", "", ""
};

/* inside the list well: rows on the left, the scroller on the right ((1.0) under the column header) */
#define LIST_IN_L (gV10 ? G->in.l : 13)
#define LIST_IN_T (gV10 ? G->in.t : 78)
#define LIST_IN_R (gV10 ? G->in.r : 467)
#define LIST_IN_B (gV10 ? G->in.b : 238)
#define SCROLL_W  (gV10 ? G->scroll_w : 12)
#define ROW_H     (gV10 ? G->row_h : MC_ROW_H)

/* the LCD's insides (0.6) */
#define LCD_GLYPH_L 20
#define LCD_GLYPH_T 252
#define LCD_TEXT_L  22
#define LCD_TEXT_LG 42

static void copy(char *d, const char *s, size_t n)
{
    size_t k = strlen(s);
    if (k >= n) k = n - 1;
    memcpy(d, s, k);
    d[k] = 0;
}

void mc_ui_layout(int mode)
{
    gMode = mode <= 0 ? 0 : (mode >= MC_LAYOUT_LARGE ? MC_LAYOUT_LARGE : MC_LAYOUT_COMPACT);
    gV10 = gMode != 0;
    G = &kGeom10[gMode == MC_LAYOUT_LARGE ? 1 : 0];
    kRects = gV10 ? G->rect : kRects06;
}
int mc_ui_layout_v10(void) { return gV10; }
int mc_ui_layout_mode(void) { return gMode; }
int mc_ui_win_w(void) { return gV10 ? G->w : MC_WIN_W; }
int mc_ui_win_h(void) { return gV10 ? G->h : MC_WIN_H; }
void mc_ui_poster_rect(McRect *r) { *r = G->poster; }
int mc_ui_title_h(void) { return gV10 ? G->title_h : MC_TITLE_H; }
int mc_ui_body_pt(void) { return gV10 ? G->body_pt : 12; }
int mc_ui_head_pt(void) { return gV10 ? G->head_pt : 16; }
int mc_ui_title_pt(void) { return gV10 ? G->title_pt : 16; }
int mc_ui_mono_pt(void) { return gV10 ? G->mono_pt : 12; }
int mc_ui_mono_w(void) { return gV10 ? G->mono_w : 7; }
int mc_ui_desc_cols(void) { return gV10 ? G->desc_cols : MC_DESC_COLS; }

void mc_ui_wrap2(const char *text, int cols, char *l1, char *l2, int max)
{
    int n = (int)strlen(text), cut, k;
    l1[0] = l2[0] = 0;
    if (cols >= max) cols = max - 1;
    if (cols < 4) return;
    while (*text == ' ') { text++; n--; }
    if (n <= cols) { copy(l1, text, (size_t)max); return; }
    for (cut = cols; cut > 0 && text[cut] != ' '; cut--) ;
    if (cut == 0) cut = cols;
    memcpy(l1, text, (size_t)cut); l1[cut] = 0;
    text += cut; while (*text == ' ') text++;
    n = (int)strlen(text);
    if (n <= cols) { copy(l2, text, (size_t)max); return; }
    for (k = cols - 1; k > 0 && text[k] != ' '; k--) ;
    if (k < cols / 2) k = cols - 1;
    memcpy(l2, text, (size_t)k);
    while (k > 0 && l2[k - 1] == ' ') k--;
    l2[k] = (char)0xC9; l2[k + 1] = 0;   /* MacRoman ellipsis */
}

const McRect *mc_ui_rect(int w)
{
    return &kRects[w];
}

void mc_ui_dirty(McUi *ui, int w)
{
    McRect r = kRects[w];
    /* glow and shadows reach 3 px out */
    r.l -= 4; r.t -= 4; r.r += 4; r.b += 4;
    if (w == W_TITLE) { r.l = 0; r.t = 0; r.r = (short)mc_ui_win_w(); r.b = (short)(mc_ui_title_h() + 2); }
    mc_rect_union(&ui->dirty, &r);
}

void mc_ui_dirty_all(McUi *ui)
{
    mc_rect_set(&ui->dirty, 0, 0, mc_ui_win_w(), mc_ui_win_h());
}

void mc_ui_init(McUi *ui)
{
    memset(ui, 0, sizeof *ui);
    ui->screen = MC_SCR_SEARCH;
    ui->active = 1;
    ui->focus = MC_FOC_FIELD;
    ui->sel = -1;
    ui->progress = -1;
    ui->pressed = W_NONE;
    ui->v10 = gV10;
    ui->poster_prog = -1;
    mc_ui_sync(ui);
    mc_ui_dirty_all(ui);
}

int mc_ui_shown(const McUi *ui, int w)
{
    if (w == W_SOURCE) return ui->src_label[0] != 0;
    if (w == W_SUB) return ui->src_label[0] != 0 && ui->sub_label[0] != 0;
    if (w == W_DETAILS) return gV10;
    if (w == W_DLFIRST || w == W_INSECURE) return !gV10;
    return w >= 0 && w < W_COUNT;
}

void mc_ui_wrect(const McUi *ui, int w, McRect *r)
{
    if (!mc_ui_shown(ui, w)) { mc_rect_set(r, 0, 0, 0, 0); return; }
    if (w == W_FIELD && ui->src_label[0] && !gV10) { *r = kFieldSrc; return; }
    *r = kRects[w];
}

int mc_ui_primary(const McUi *ui)
{
    if (ui->screen == MC_SCR_SEARCH || ui->focus == MC_FOC_FIELD) return W_SEARCH;
    return W_PLAY;
}

static void setflag(McUi *ui, int w, int bit, int on)
{
    unsigned char old = ui->flags[w];
    if (on) ui->flags[w] |= (unsigned char)bit;
    else ui->flags[w] &= (unsigned char)~bit;
    if (old != ui->flags[w]) mc_ui_dirty(ui, w);
}

void mc_ui_sync(McUi *ui)
{
    int idle = !ui->busy;
    int prim = mc_ui_primary(ui);
    int i;
    /* 0.4: UpdateButtons + Busy; while busy only Stop (CbIdle) works */
    setflag(ui, W_TITLE,   MC_WF_ENABLED, 1);
    setflag(ui, W_CLOSE,   MC_WF_ENABLED, 1);
    setflag(ui, W_SHADE,   MC_WF_ENABLED, 1);
    setflag(ui, W_HEADING, MC_WF_ENABLED, 1);
    setflag(ui, W_LCD,     MC_WF_ENABLED, 1);
    setflag(ui, W_FIELD,   MC_WF_ENABLED, idle);
    setflag(ui, W_SEARCH,  MC_WF_ENABLED, idle);
    setflag(ui, W_LIST,    MC_WF_ENABLED, idle);
    setflag(ui, W_SOURCE,  MC_WF_ENABLED, idle && mc_ui_shown(ui, W_SOURCE));
    setflag(ui, W_SUB,     MC_WF_ENABLED, idle && mc_ui_shown(ui, W_SUB));
    setflag(ui, W_DLFIRST, MC_WF_ENABLED, idle);
    setflag(ui, W_INSECURE, MC_WF_ENABLED, idle);
    setflag(ui, W_PLAY,    MC_WF_ENABLED, idle && ui->screen != MC_SCR_SEARCH
                                          && ui->nrows > 0);
    setflag(ui, W_MORE,    MC_WF_ENABLED, idle && ui->screen == MC_SCR_RESULTS
                                          && ui->more_avail);
    setflag(ui, W_BACK,    MC_WF_ENABLED, idle && ui->screen == MC_SCR_FILES);
    setflag(ui, W_STOP,    MC_WF_ENABLED, ui->busy || ui->serving);
    setflag(ui, W_DLFIRST, MC_WF_CHECKED, ui->dl_first);
    setflag(ui, W_INSECURE, MC_WF_CHECKED, ui->insecure);
    for (i = 0; i < W_COUNT; i++)
        setflag(ui, i, MC_WF_PRESSED, i == ui->pressed);
    /* the aqua button may have moved */
    mc_ui_dirty(ui, W_SEARCH);
    mc_ui_dirty(ui, W_PLAY);
    (void)prim;
}

/* ---------------- list maths ---------------- */
void mc_ui_list_rows_rect(McRect *r)
{
    mc_rect_set(r, LIST_IN_L, LIST_IN_T, LIST_IN_R - SCROLL_W, LIST_IN_B);
}

static void scroller_rect(McRect *r)
{
    mc_rect_set(r, LIST_IN_R - SCROLL_W, LIST_IN_T, LIST_IN_R, LIST_IN_B);
}

void mc_ui_scroller_rect(McRect *r)        /* (0.6) for thumb drags */
{
    scroller_rect(r);
}

void mc_ui_row_rect(const McUi *ui, int row, McRect *r)
{
    int k = row - ui->top;
    if (row < 0 || row >= ui->nrows || k < 0 || k >= MC_LIST_ROWS)
    {
        mc_rect_set(r, 0, 0, 0, 0);
        return;
    }
    mc_rect_set(r, LIST_IN_L, LIST_IN_T + k * ROW_H,
                LIST_IN_R - SCROLL_W, LIST_IN_T + (k + 1) * ROW_H);
}

int mc_ui_max_top(const McUi *ui)
{
    return ui->nrows > MC_LIST_ROWS ? ui->nrows - MC_LIST_ROWS : 0;
}

void mc_ui_scroll(McUi *ui, int newTop)
{
    if (newTop > mc_ui_max_top(ui)) newTop = mc_ui_max_top(ui);
    if (newTop < 0) newTop = 0;
    if (newTop != ui->top)
    {
        ui->top = newTop;
        mc_ui_dirty(ui, W_LIST);
    }
}

void mc_ui_select(McUi *ui, int row)
{
    McRect r;
    if (row >= ui->nrows) row = ui->nrows - 1;
    if (row < -1) row = -1;
    if (row == ui->sel) return;
    mc_ui_row_rect(ui, ui->sel, &r);
    mc_rect_union(&ui->dirty, &r);
    ui->sel = row;
    if (row >= 0)
    {
        if (row < ui->top) mc_ui_scroll(ui, row);
        else if (row >= ui->top + MC_LIST_ROWS) mc_ui_scroll(ui, row - MC_LIST_ROWS + 1);
    }
    mc_ui_row_rect(ui, ui->sel, &r);
    mc_rect_union(&ui->dirty, &r);
}

int mc_ui_list_key(McUi *ui, int key)
{
    int old = ui->sel, s = ui->sel;
    if (ui->nrows <= 0) return 0;
    switch (key)
    {
    case 1: s = s < 0 ? 0 : s - 1; break;
    case 2: s = s < 0 ? 0 : s + 1; break;
    case 3: s = (s < 0 ? 0 : s) - (MC_LIST_ROWS - 1); break;
    case 4: s = (s < 0 ? 0 : s) + (MC_LIST_ROWS - 1); break;
    case 5: s = 0; break;
    case 6: s = ui->nrows - 1; break;
    default: return 0;
    }
    if (s < 0) s = 0;
    if (s >= ui->nrows) s = ui->nrows - 1;
    mc_ui_select(ui, s);
    return ui->sel != old;
}

static int inrect(const McRect *r, int x, int y)
{
    return x >= r->l && x < r->r && y >= r->t && y < r->b;
}

int mc_ui_hit(const McUi *ui, int x, int y, int *part, int *row)
{
    int    w;
    McRect s, th, rr, k;
    *part = MC_PART_ROW;
    *row = -1;
    for (w = W_COUNT - 1; w >= W_CLOSE; w--)   /* (0.7) W_SUB lies on W_HEADING */
    {
        if (w == W_HEADING || w == W_LCD || w == W_SHADE || w == W_DETAILS)
            continue;                                   /* metal: drag */
        mc_ui_wrect(ui, w, &k);
        if (!inrect(&k, x, y)) continue;
        if (w == W_LIST)
        {
            scroller_rect(&s);
            if (inrect(&s, x, y))
            {
                if (y >= s.b - MC_SCROLL_ARROW) *part = MC_PART_DOWN;
                else if (y >= s.b - 2 * MC_SCROLL_ARROW) *part = MC_PART_UP;
                else
                {
                    mc_skin_thumb(&s, ui->nrows, MC_LIST_ROWS, ui->top, &th);
                    if (th.b <= th.t) *part = MC_PART_ROW;   /* no thumb */
                    else if (y < th.t) *part = MC_PART_PAGEUP;
                    else if (y >= th.b) *part = MC_PART_PAGEDN;
                    else *part = MC_PART_THUMB;
                }
                return w;
            }
            mc_ui_list_rows_rect(&rr);
            if (inrect(&rr, x, y))
            {
                int k = ui->top + (y - LIST_IN_T) / ROW_H;
                if (k < ui->nrows) *row = k;
            }
        }
        return w;
    }
    return W_NONE;
}

/* ---------------- notes -> dot and mark ---------------- */
int mc_ui_row_dot(const McRow *r)
{
    /* (1.0) too heavy has its own red dot; will not play is grey */
    if (r->note == MC_NOTE_HEAVY && r->dot != MC_DOT_NO && r->dot != MC_DOT_NO_GUESS)
        return MC_DOT_HEAVY;
    if (r->note == MC_NOTE_STUTTER && r->dot != MC_DOT_NO && r->dot != MC_DOT_NO_GUESS)
        return MC_DOT_WARN;
    return r->dot;
}

/* (0.6.1) the mark column is 64 px of Geneva 10: "may not play?" and
   "needs newer decoder?" were cut to "may not pl..." on the guest */
const char *mc_ui_row_mark(const McRow *r)
{
    if (r->note == MC_NOTE_HEAVY && r->dot != MC_DOT_NO && r->dot != MC_DOT_NO_GUESS)
        return "too heavy";   /* (0.6.1) G3 only; "too heavy (G3)" (14) would be cut like "may not play?" (13) */
    if (r->note == MC_NOTE_STUTTER && r->dot != MC_DOT_NO && r->dot != MC_DOT_NO_GUESS)
        return "may stutter";
    if (strcmp(r->mark, "may not play?") == 0) return "may fail?";
    if (strcmp(r->mark, "needs newer decoder?") == 0) return "old decoder?";
    if (strcmp(r->mark, "needs newer decoder") == 0) return "old decoder";
    return r->mark;
}

/* ---------------- keyboard ---------------- */
int mc_ui_act_button(int act)
{
    switch (act)
    {
    case MC_ACT_SEARCH: return W_SEARCH;
    case MC_ACT_PLAY:   return W_PLAY;
    case MC_ACT_BACK:   return W_BACK;
    case MC_ACT_STOP:   return W_STOP;
    default:            return W_NONE;
    }
}

static void set_focus(McUi *ui, int f)
{
    if (ui->focus == f) return;
    ui->focus = f;
    mc_ui_dirty(ui, W_FIELD);
    mc_ui_dirty(ui, W_LIST);
    mc_ui_dirty(ui, W_SEARCH);
    mc_ui_dirty(ui, W_PLAY);
}

static void forget_quit(McUi *ui)
{
    if (ui->quit_pending)
    {
        ui->quit_pending = 0;
        ui->glyph = MC_GLYPH_NONE;
        ui->lcd_head[0] = 0;       /* the shell restores its status line */
        ui->lcd_detail[0] = 0;
        mc_ui_dirty(ui, W_LCD);
    }
}

int mc_ui_quit_request(McUi *ui)
{
    if (ui->serving && !ui->quit_pending)
    {
        ui->quit_pending = 1;
        copy(ui->lcd_head, "Still streaming. Quit again to stop and quit.", sizeof ui->lcd_head);
        copy(ui->lcd_detail,
             "Quitting now cuts QuickTime off mid-film. Press Stop first, or Quit again.",
             sizeof ui->lcd_detail);
        ui->lcd_right[0] = 0;
        ui->progress = -1;
        ui->glyph = MC_GLYPH_WARN;
        mc_ui_dirty(ui, W_LCD);
        return 0;
    }
    return 1;
}

void mc_ui_note_stop(McUi *ui)
{
    forget_quit(ui);
    ui->confirm = 0;
}

int mc_ui_key(McUi *ui, int ch, int mods)
{
    int cmd = (mods & MC_MOD_CMD) != 0;
    int act;
    int running = ui->busy;   /* serving only: Esc/Cmd-. = Back, as 0.5u */

    if (cmd)
    {
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
        if (ch == 'q')
            return mc_ui_quit_request(ui) ? MC_ACT_QUIT : MC_ACT_NONE;
    }
    /* any key but a second Quit forgets the quit warning */
    forget_quit(ui);

    /* cancel: Esc, Cmd-. : stop / cancel the question / back. Never quit */
    if ((!cmd && ch == MC_K_ESC) || (cmd && ch == '.'))
    {
        if (running) { mc_ui_note_stop(ui); return MC_ACT_STOP; }
        if (ui->confirm) { ui->confirm = 0; return MC_ACT_CANCEL; }
        if (ui->screen == MC_SCR_FILES && (ui->flags[W_BACK] & MC_WF_ENABLED))
            return MC_ACT_BACK;
        return MC_ACT_NONE;
    }
    /* while busy only Stop (and Quit, above) work */
    if (ui->busy) return MC_ACT_NONE;

    if (cmd)
    {
        switch (ch)
        {
        case 'p': act = (ui->flags[W_PLAY] & MC_WF_ENABLED) ? MC_ACT_PLAY : MC_ACT_NONE; return act;
        case '[': return (ui->flags[W_BACK] & MC_WF_ENABLED) ? MC_ACT_BACK : MC_ACT_NONE;
        case 'x': return MC_ACT_CUT;
        case 'c': return MC_ACT_COPY;
        case 'v': return MC_ACT_PASTE;
        case 'a': return MC_ACT_SELALL;
        default:  return MC_ACT_NONE;
        }
    }
    switch (ch)
    {
    case MC_K_ENTER:
        return (ui->flags[W_PLAY] & MC_WF_ENABLED) ? MC_ACT_PLAY : MC_ACT_NONE;
    case MC_K_RETURN:
        if (ui->focus == MC_FOC_LIST)
            return (ui->flags[W_PLAY] & MC_WF_ENABLED) ? MC_ACT_PLAY : MC_ACT_NONE;
        return MC_ACT_SEARCH;
    case MC_K_TAB:
        if (ui->nrows > 0 || ui->focus == MC_FOC_LIST)
            set_focus(ui, ui->focus == MC_FOC_FIELD ? MC_FOC_LIST : MC_FOC_FIELD);
        if (ui->focus == MC_FOC_LIST && ui->sel < 0 && ui->nrows > 0)
            mc_ui_select(ui, 0);
        return MC_ACT_MOVED;
    case MC_K_UP:   return mc_ui_list_key(ui, 1) ? MC_ACT_MOVED : MC_ACT_NONE;
    case MC_K_DOWN: return mc_ui_list_key(ui, 2) ? MC_ACT_MOVED : MC_ACT_NONE;
    case MC_K_PGUP: return mc_ui_list_key(ui, 3) ? MC_ACT_MOVED : MC_ACT_NONE;
    case MC_K_PGDN: return mc_ui_list_key(ui, 4) ? MC_ACT_MOVED : MC_ACT_NONE;
    case MC_K_HOME:
    case MC_K_END:
        if (ui->focus == MC_FOC_LIST)
            return mc_ui_list_key(ui, ch == MC_K_HOME ? 5 : 6) ? MC_ACT_MOVED : MC_ACT_NONE;
        return MC_ACT_TYPE;            /* the field: line start / end  */
    case MC_K_LEFT: case MC_K_RIGHT:
        if (ui->focus == MC_FOC_LIST) return MC_ACT_NONE;
        return MC_ACT_TYPE;
    default:
        break;
    }
    /* anything else is typing: it goes to the field */
    set_focus(ui, MC_FOC_FIELD);
    return MC_ACT_TYPE;
}

/* ---------------- pixels ---------------- */
static int st(const McUi *ui, int w)
{
    if (!(ui->flags[w] & MC_WF_ENABLED)) return MC_ST_DISABLED;
    if (ui->flags[w] & MC_WF_PRESSED) return MC_ST_PRESSED;
    return MC_ST_NORMAL;
}

static int touches(const McRect *clip, int w)
{
    McRect r = kRects[w], o;
    if (r.r <= r.l) return 0;
    r.l -= 4; r.t -= 4; r.r += 4; r.b += 4;
    return mc_rect_sect(&r, clip, &o);
}

static void checkbox_box(int w, McRect *b)
{
    mc_rect_set(b, kRects[w].l, kRects[w].t + 1, kRects[w].l + 13, kRects[w].t + 14);
}

static void render_list(const McUi *ui, McCanvas *cv)
{
    McRect s, r;
    int    i, en = (ui->flags[W_LIST] & MC_WF_ENABLED) != 0;
    mc_skin_list_well(cv, &kRects[W_LIST], ui->focus == MC_FOC_LIST && ui->active && en);
    if (gV10)
    {   /* (1.0) column header, stripes, dot column at x306 */
        r = G->hdr;
        mc_skin_fill(cv, &r, 0, 0xE4, 0xE4, 0xE1, 256);
        mc_rect_set(&r, G->hdr.l, G->hdr.b, G->hdr.r, G->hdr.b + 1);
        mc_skin_fill(cv, &r, 0, 0xB5, 0xB5, 0xB0, 256);
        for (i = ui->top; i < ui->nrows && i < ui->top + MC_LIST_ROWS; i++)
        {
            int d = mc_ui_row_dot(&ui->rows[i]);
            mc_ui_row_rect(ui, i, &r);
            if (i == ui->sel) mc_skin_selection(cv, &r, ui->active && en);
            else if ((i - ui->top) & 1) mc_skin_fill(cv, &r, 0, 0xF3, 0xF5, 0xF8, 256);
            if (d && i == ui->sel && ui->active && en) mc_skin_dot_halo(cv, G->c_dot, r.t + G->dot_dy, d);
            else if (d) mc_skin_dot(cv, G->c_dot, r.t + G->dot_dy, d);
        }
        scroller_rect(&s);
        mc_skin_scroller(cv, &s, ui->nrows, MC_LIST_ROWS, ui->top, en);
        return;
    }
    for (i = ui->top; i < ui->nrows && i < ui->top + MC_LIST_ROWS; i++)
    {
        mc_ui_row_rect(ui, i, &r);
        if (i == ui->sel) mc_skin_selection(cv, &r, ui->active && en);
        if (ui->screen == MC_SCR_FILES && mc_ui_row_dot(&ui->rows[i]))
            mc_skin_dot(cv, 383, r.t + 8, mc_ui_row_dot(&ui->rows[i]));
    }
    scroller_rect(&s);
    mc_skin_scroller(cv, &s, ui->nrows, MC_LIST_ROWS, ui->top, en);
}

/* (1.0) the details panel: poster (image / loading / motif), facts */
static void render_details(const McUi *ui, McCanvas *cv)
{
    McRect p, b;
    mc_skin_panel(cv, &kRects[W_DETAILS]);
    mc_ui_poster_rect(&p);
    if (ui->det_title[0] == 0)
    {   /* nothing selected: the motif, no frame */
        mc_skin_motif(cv, &p, 1);
        return;
    }
    b = p; b.l--; b.t--; b.r++; b.b++;
    mc_skin_frame_rect(cv, &b, 0xA3, 0xA3, 0x9E);
    mc_skin_fill(cv, &p, 0, 0x1E, 0x1E, 0x1C, 256);
    if (ui->poster == MC_PST_IMAGE)
    {
        if (ui->poster_xrgb != NULL)
            mc_skin_blit32(cv, p.l, p.t, ui->poster_xrgb, MC_POSTER_W, MC_POSTER_H,
                           (long)MC_POSTER_W * 4);
    }
    else if (ui->poster == MC_PST_LOADING)
    {
        mc_rect_set(&b, p.l + 44, p.t + 14, p.r - 44, p.b - 30);
        mc_skin_motif(cv, &b, 0);
        mc_rect_set(&b, p.l + 44, p.b - 9, p.r - 44, p.b - 5);
        mc_skin_frame_rect(cv, &b, 0x70, 0x70, 0x6C);
        if (ui->poster_prog > 0)
        {
            b.l++; b.t++; b.b--;
            b.r = (short)(b.l + ((long)(p.r - 44 - 1 - b.l) * ui->poster_prog) / 1000L);
            mc_skin_fill(cv, &b, 0, 0x6C, 0xCB, 0x3A, 256);
        }
    }
    else
    {
        mc_rect_set(&b, p.l + 30, p.t + 10, p.r - 30, p.b - 10);
        mc_skin_motif(cv, &b, 1);
    }
    if (ui->det_dot) mc_skin_dot(cv, G->det_dot_x, G->det_dot_y, ui->det_dot);
}

void mc_ui_render(const McUi *ui, McCanvas *cv, const McRect *clip)
{
    McRect c, b;
    int    prim = mc_ui_primary(ui);
    int    w;
    if (!mc_rect_sect(clip, &cv->clip, &c)) return;
    {
        McRect save = cv->clip;
        cv->clip = c;
        mc_skin_metal(cv, &c);
        mc_skin_frame(cv, mc_ui_title_h());
        for (w = 0; w < W_COUNT; w++)
        {
            if (!touches(&c, w)) continue;
            switch (w)
            {
            case W_CLOSE:
                mc_skin_round_button(cv, &kRects[w], 0, ui->active ? st(ui, w) : MC_ST_DISABLED);
                break;
            case W_SHADE:
                /* 0.6: no collapse button (owner decision, U3): metal only */
                break;
            case W_DETAILS:
                render_details(ui, cv);
                break;
            case W_SOURCE: case W_SUB:
                if (mc_ui_shown(ui, w)) mc_skin_popup(cv, &kRects[w], st(ui, w));
                break;
            case W_FIELD:
                mc_ui_wrect(ui, w, &b);
                mc_skin_field(cv, &b, ui->focus == MC_FOC_FIELD && ui->active
                              && (ui->flags[w] & MC_WF_ENABLED),
                              (ui->flags[w] & MC_WF_ENABLED) != 0);
                if (ui->draw_field_text && ui->focus == MC_FOC_FIELD && ui->active
                    && !ui->busy && ui->field[0] == 0)
                {
                    /* the host's stand-in for TextEdit's caret */
                    if (gV10) mc_skin_caret(cv, b.l + 8, b.t + G->caret_in, b.b - G->caret_in);
                    else mc_skin_caret(cv, b.l + 11, 36, 49);
                }
                break;
            case W_SEARCH: case W_BACK: case W_MORE: case W_STOP: case W_PLAY:
                mc_skin_button(cv, &kRects[w],
                               (w == prim && ui->active && st(ui, w) != MC_ST_DISABLED)
                               ? MC_BTN_PRIMARY : MC_BTN_PLAIN, st(ui, w));
                break;
            case W_LIST:
                render_list(ui, cv);
                break;
            case W_LCD:
                if (gV10) mc_skin_lcd10(cv, &kRects[w]);
                else mc_skin_lcd(cv, &kRects[w]);
                if (gV10)
                {
                    if (ui->glyph != MC_GLYPH_NONE)
                    {
                        mc_skin_glyph(cv, &G->lcd_glyph, ui->glyph);
                    }
                    mc_skin_progress10(cv, &G->lcd_prog, ui->progress);
                    break;
                }
                if (ui->glyph != MC_GLYPH_NONE)
                {
                    mc_rect_set(&b, LCD_GLYPH_L, LCD_GLYPH_T, LCD_GLYPH_L + 16, LCD_GLYPH_T + 16);
                    mc_skin_glyph(cv, &b, ui->glyph);
                }
                mc_rect_set(&b, 22, 279, 446, 286);
                mc_skin_progress(cv, &b, ui->progress);
                break;
            case W_DLFIRST: case W_INSECURE:
                if (!mc_ui_shown(ui, w)) break;
                checkbox_box(w, &b);
                mc_skin_checkbox(cv, &b, (ui->flags[w] & MC_WF_CHECKED) != 0, st(ui, w));
                break;
            default:
                break;
            }
        }
        cv->clip = save;
    }
}

/* ---------------- text runs ---------------- */
typedef struct { McRun *out; int n, max; const McRect *clip; } Runs;

static void run(Runs *R, const char *text, int l, int t, int r, int b, int base,
                int role, int size, int align, int v0, int v1, int v2, int emboss)
{
    McRun *u;
    McRect box, o;
    if (text == NULL || text[0] == 0 || R->n >= R->max) return;
    mc_rect_set(&box, l, t, r, b);
    if (!mc_rect_sect(&box, R->clip, &o)) return;
    u = &R->out[R->n++];
    copy(u->text, text, sizeof u->text);
    u->box = box;
    u->base = (short)base;
    u->role = (unsigned char)role;
    u->size = (unsigned char)size;
    u->align = (unsigned char)align;
    u->trunc = MC_TR_END;
    u->rgb[0] = (unsigned char)v0; u->rgb[1] = (unsigned char)v1; u->rgb[2] = (unsigned char)v2;
    u->emboss = (unsigned char)emboss;
}

static void grey(int en, int *v) { *v = en ? 20 : 150; }

/* (1.0) the text of the 640x460 layout (D1 spec sections 4 and 6) */
#define INK 30, 30, 28
#define DIM 85, 85, 79
#define DIS 140, 140, 136
/* (F11b) McRun.text holds 127 chars: a longer LCD line is cut in the MIDDLE here (head 60 + ellipsis + tail 60),
   so the tail survives and the shell's measured middle truncation (Monaco 12) does the rest */
static const char *mid_cut(const char *t, char *buf)
{
    size_t n = strlen(t);
    if (n < 120) return t;
    memcpy(buf, t, 60); buf[60] = (char)0xC9; memcpy(buf + 61, t + n - 60, 60); buf[121] = 0;
    return buf;
}
static int runs10(const McUi *ui, Runs *R)
{
    char cutA[130], cutB[130];   /* (F11) every text run is >= the layout's body size (Compact 12, Large 14): UI roles are MC Garamond Text (Mac: FOND 280), headings MC Garamond */
    int  w, v, i, en, tl, bp = G->body_pt, mp = G->mono_pt;
    McRect r, o;
    const McRect *k;

    run(R, kLabels[W_TITLE], 44, 0, G->w - 44, G->title_h, G->title_base, MC_F_TITLE, G->title_pt,
        MC_AL_CENTER, ui->active ? 34 : 120, ui->active ? 34 : 120,
        ui->active ? 36 : 122, 1);
    mc_ui_wrect(ui, W_FIELD, &r);
    if (ui->field[0] && ui->draw_field_text)
        run(R, ui->field, r.l + G->fld_dx, r.t + G->fld_dy, r.r - G->fld_dx, r.b - G->fld_dy, r.t + G->ctl_base, MC_F_UI, bp, MC_AL_LEFT, 0, 0, 0, 0);
    else if (ui->field[0] == 0)
        run(R, ui->placeholder[0] ? ui->placeholder : "Search Internet Archive",
            r.l + G->ph_dx, r.t + G->fld_dy, r.r - G->fld_dx, r.b - G->fld_dy, r.t + G->ctl_base, MC_F_UI, bp, MC_AL_LEFT, 158, 158, 162, 0);
    if (mc_ui_shown(ui, W_SOURCE))
    {
        k = &kRects[W_SOURCE];
        en = (ui->flags[W_SOURCE] & MC_WF_ENABLED) != 0;
        grey(en, &v);
        run(R, ui->src_label, k->l + G->src_dx, k->t, k->r - G->src_rx, k->b, k->t + G->ctl_base, MC_F_UI, bp, MC_AL_LEFT, v, v, v, 0);
    }
    k = &kRects[W_HEADING];
    if (mc_ui_shown(ui, W_SUB))
    {
        const McRect *s = &kRects[W_SUB];
        en = (ui->flags[W_SUB] & MC_WF_ENABLED) != 0;
        grey(en, &v);
        run(R, ui->sub_label, s->l + G->sub_dx, s->t, s->r - G->sub_rx, s->b, s->t + G->sub_base, MC_F_UI, bp,
            MC_AL_LEFT, v, v, v, 0);
        run(R, ui->heading, k->l, k->t, G->head_sub_r, k->b, k->t + G->head_base, MC_F_HEAD, G->head_pt, MC_AL_LEFT, INK, 0);
        run(R, ui->head_right, G->hr_sub_l, k->t + G->hr_dy, G->hr_sub_r, k->b, k->t + G->head_base, MC_F_UI, bp, MC_AL_RIGHT, DIM, 0);
    }
    else
    {
        run(R, ui->heading, k->l, k->t, G->head_r, k->b, k->t + G->head_base, MC_F_HEAD, G->head_pt, MC_AL_LEFT, INK, 0);
        run(R, ui->head_right, G->hr_l, k->t + G->hr_dy, G->hr_r, k->b, k->t + G->head_base, MC_F_UI, bp, MC_AL_RIGHT, DIM, 0);
    }
    for (w = W_SEARCH; w < W_COUNT; w++)
    {
        k = &kRects[w];
        if (w == W_HEADING || w == W_LIST || w == W_LCD || w == W_DETAILS
            || w == W_SOURCE || w == W_SUB || !mc_ui_shown(ui, w)) continue;
        en = (ui->flags[w] & MC_WF_ENABLED) != 0;
        grey(en, &v);
        run(R, kLabels[w], k->l + 4, k->t, k->r - 4, k->b, k->t + G->btn_base, MC_F_BTN, bp,
            MC_AL_CENTER, v, v, v, 0);
    }
    /* list: column header, rows */
    run(R, "Title", G->c_title_l, G->hdr.t, G->c_title_r, G->hdr.b, G->hdr_base, MC_F_UI, bp, MC_AL_LEFT, DIM, 0);
    run(R, "Length", G->c_len_l, G->hdr.t, G->c_len_r, G->hdr.b, G->hdr_base, MC_F_UI, bp, MC_AL_RIGHT, DIM, 0);
    run(R, "On this Mac", G->c_mark_l, G->hdr.t, G->c_mark_r, G->hdr.b, G->hdr_base, MC_F_UI, bp, MC_AL_LEFT, DIM, 0);
    en = (ui->flags[W_LIST] & MC_WF_ENABLED) != 0;
    if (ui->nrows == 0)
        run(R, ui->list_hint, LIST_IN_L, LIST_IN_T, LIST_IN_R - SCROLL_W, LIST_IN_B,
            (LIST_IN_T + LIST_IN_B) / 2 + G->hint_dy, MC_F_UI, bp, MC_AL_CENTER, DIS, 0);
    for (i = ui->top; i < ui->nrows && i < ui->top + MC_LIST_ROWS; i++)
    {
        int hi = (i == ui->sel) && ui->active && en;
        int tv = hi ? 255 : (ui->active ? 30 : 90);
        int sv = hi ? 236 : (ui->active ? 85 : 130);
        const McRow *row = &ui->rows[i];
        const char *d = row->dur[0] ? row->dur
                      : (ui->screen != MC_SCR_FILES && ui->cols && row->size[0]) ? row->size
                      : "\320";                     /* MacRoman en dash */
        mc_ui_row_rect(ui, i, &r);
        if (!mc_rect_sect(&r, R->clip, &o)) continue;
        run(R, row->text, G->c_title_l, r.t, G->c_title_r, r.b, r.t + G->row_base, MC_F_UI, bp, MC_AL_LEFT, tv, tv, tv, 0);
        run(R, d, G->c_len_l, r.t, G->c_len_r, r.b, r.t + G->row_base, MC_F_UI, bp, MC_AL_RIGHT, sv, sv, sv, 0);
        if (mc_ui_row_dot(row))
            run(R, mc_ui_row_mark(row), G->c_mark_l, r.t, G->c_mark_r, r.b, r.t + G->row_base, MC_F_UI, bp,
                MC_AL_LEFT, tv, tv, tv, 0);
    }
    /* details panel */
#define TB(x) G->d[x].l, G->d[x].t, G->d[x].r, G->d[x].b, G->d[x].base
    if (ui->det_title[0] == 0)
    {
        run(R, "Nothing selected", TB(DT_NO0), MC_F_HEAD, G->dtitle_pt, MC_AL_CENTER, DIM, 0);
        run(R, "Posters and details for", TB(DT_NO1), MC_F_UI, bp, MC_AL_CENTER, DIS, 0);
        run(R, "the selected film appear here.", TB(DT_NO2), MC_F_UI, bp, MC_AL_CENTER, DIS, 0);
    }
    else
    {
        McRect p;
        mc_ui_poster_rect(&p);
        if (ui->poster == MC_PST_LOADING)
            run(R, "Loading poster\311", p.l, p.b - 26, p.r, p.b - 10, p.b - 14, MC_F_UI, bp,
                MC_AL_CENTER, 187, 187, 182, 0);
        run(R, ui->det_title, TB(DT_TITLE), MC_F_HEAD, G->dtitle_pt, MC_AL_LEFT, INK, 0);
        run(R, ui->det_meta1, TB(DT_M1), MC_F_UI, bp, MC_AL_LEFT, INK, 0);
        run(R, ui->det_meta2, TB(DT_M2), MC_F_UI, bp, MC_AL_LEFT, INK, 0);
        run(R, ui->det_desc[0], TB(DT_D0), MC_F_UI, bp, MC_AL_LEFT, DIM, 0);
        run(R, ui->det_desc[1], TB(DT_D1), MC_F_UI, bp, MC_AL_LEFT, DIM, 0);
        run(R, ui->det_mark, TB(DT_MARK), MC_F_UI, bp, MC_AL_LEFT, INK, 0);
    }
    /* LCD: Monaco (Compact 12, Large 14) for the status, the rate and the hint line */
    tl = ui->glyph != MC_GLYPH_NONE ? G->lcd_tl_g : G->lcd_tl;
    if (ui->glyph == MC_GLYPH_WARN || ui->glyph == MC_GLYPH_ERROR)
        run(R, "!", G->lcd_glyph.l, G->lcd_glyph.t, G->lcd_glyph.r, G->lcd_glyph.b, G->lcd_bang_base, MC_F_LCDB, mp, MC_AL_CENTER, 255, 255, 255, 0);
    run(R, mid_cut(ui->lcd_head, cutA), tl, G->lcd_row1.t, ui->lcd_right[0] ? G->lcd_rl : G->lcd_rr, G->lcd_row1.b, G->lcd_row1.base, MC_F_MONO, mp,
        MC_AL_LEFT, 36, 54, 26, 0);
    run(R, ui->lcd_right, G->lcd_rl, G->lcd_row1.t, G->lcd_r, G->lcd_row1.b, G->lcd_row1.base, MC_F_MONO, mp, MC_AL_RIGHT, 36, 54, 26, 0);
    {
        const char *h = mid_cut(ui->lcd_hint[0] ? ui->lcd_hint : ui->lcd_detail, cutB);
        if (ui->progress >= 0)
            run(R, h, G->lcd_tl, G->lcd_hint_p.t, G->lcd_hint_p.r, G->lcd_hint_p.b, G->lcd_hint_p.base, MC_F_MONO, mp, MC_AL_LEFT, 62, 94, 42, 0);
        else
            run(R, h, tl, G->lcd_hint.t, G->lcd_hint.r, G->lcd_hint.b, G->lcd_hint.base, MC_F_MONO, mp, MC_AL_LEFT, 62, 94, 42, 0);
        if (R->n > 0 && h[0] && strcmp(R->out[R->n - 1].text, h) == 0)
            R->out[R->n - 1].trunc = MC_TR_MIDDLE;
    }
    return R->n;
}

int mc_ui_runs(const McUi *ui, const McRect *clip, McRun *out, int max)
{
    Runs R;
    int  w, v, i, en;
    McRect r, o;
    R.out = out; R.n = 0; R.max = max; R.clip = clip;
    if (gV10) return runs10(ui, &R);

    /* title strip */
    run(&R, kLabels[W_TITLE], 44, 0, 436, MC_TITLE_H, 17, MC_F_TITLE, 16,
        MC_AL_CENTER, ui->active ? 34 : 120, ui->active ? 34 : 120,
        ui->active ? 36 : 122, 1);

    /* search field (host only; on the Mac TextEdit draws it) */
    mc_ui_wrect(ui, W_FIELD, &r);
    if (ui->field[0] && ui->draw_field_text)
        run(&R, ui->field, r.l + 11, 34, r.r - 10, 51, 46, MC_F_UI, 12, MC_AL_LEFT, 0, 0, 0, 0);
    else if (ui->field[0] == 0)
        run(&R, ui->placeholder[0] ? ui->placeholder : "Search the Internet Archive for films",
            r.l + 15, 34, r.r - 10, 51, 46, MC_F_UI, 12, MC_AL_LEFT, 158, 158, 162, 0);

    /* (0.7) the pop-ups' titles: Geneva, black (grey while busy) */
    if (mc_ui_shown(ui, W_SOURCE))
    {
        const McRect *k = &kRects[W_SOURCE];
        en = (ui->flags[W_SOURCE] & MC_WF_ENABLED) != 0;
        grey(en, &v);
        run(&R, ui->src_label, k->l + 9, k->t, k->r - 20, k->b, k->t + 15, MC_F_UI, 12,
            MC_AL_LEFT, v, v, v, 0);
    }
    if (mc_ui_shown(ui, W_SUB))
    {
        const McRect *k = &kRects[W_SUB];
        en = (ui->flags[W_SUB] & MC_WF_ENABLED) != 0;
        grey(en, &v);
        run(&R, ui->sub_label, k->l + 8, k->t, k->r - 20, k->b, k->t + 13, MC_F_SMALL, 10,
            MC_AL_LEFT, v, v, v, 0);
    }

    /* heading ((0.7) narrower beside the collection pop-up) */
    if (mc_ui_shown(ui, W_SUB))
    {
        run(&R, ui->heading, 15, 56, 186, 77, 72, MC_F_HEAD, 16, MC_AL_LEFT, 30, 30, 32, 1);
        run(&R, ui->head_right, 190, 58, 294, 77, 72, MC_F_SMALL, 10, MC_AL_RIGHT, 70, 70, 74, 1);
    }
    else
    {
        run(&R, ui->heading, 15, 56, 320, 77, 72, MC_F_HEAD, 16, MC_AL_LEFT, 30, 30, 32, 1);
        run(&R, ui->head_right, 300, 58, 465, 77, 72, MC_F_SMALL, 10, MC_AL_RIGHT, 70, 70, 74, 1);
    }

    /* buttons */
    for (w = W_SEARCH; w < W_COUNT; w++)
    {
        const McRect *k = &kRects[w];
        if (w == W_HEADING || w == W_LIST || w == W_LCD) continue;
        en = (ui->flags[w] & MC_WF_ENABLED) != 0;
        grey(en, &v);
        if (w == W_DLFIRST || w == W_INSECURE)
            run(&R, kLabels[w], k->l + 18, k->t, k->r, k->b, k->t + 11, MC_F_UI, 11,
                MC_AL_LEFT, v, v, v, en);
        else
            run(&R, kLabels[w], k->l + 4, k->t, k->r - 4, k->b, k->t + 16, MC_F_BTN, 12,
                MC_AL_CENTER, v, v, v, 0);
    }

    /* list */
    en = (ui->flags[W_LIST] & MC_WF_ENABLED) != 0;
    if (ui->nrows == 0)
        run(&R, ui->list_hint, LIST_IN_L, LIST_IN_T, LIST_IN_R - SCROLL_W, LIST_IN_B,
            (LIST_IN_T + LIST_IN_B) / 2 + 4, MC_F_HEAD, 14, MC_AL_CENTER, 168, 168, 172, 0);
    for (i = ui->top; i < ui->nrows && i < ui->top + MC_LIST_ROWS; i++)
    {
        int sel = (i == ui->sel);
        /* busy: the list stays readable, only its selection greys */
        int hi = sel && ui->active && en;
        int tv = hi ? 255 : (ui->active ? 0 : 90);
        int sv = hi ? 236 : (ui->active ? 96 : 130);
        mc_ui_row_rect(ui, i, &r);
        if (!mc_rect_sect(&r, clip, &o)) continue;
        if (ui->screen != MC_SCR_FILES && ui->cols)
        {   /* (0.7) title | channel | m:ss */
            run(&R, ui->rows[i].text, r.l + 7, r.t, 262, r.b, r.t + 12, MC_F_UI, 12,
                MC_AL_LEFT, tv, tv, tv, 0);
            run(&R, ui->rows[i].who, 268, r.t, 400, r.b, r.t + 12, MC_F_SMALL, 10,
                MC_AL_LEFT, sv, sv, sv, 0);
            run(&R, ui->rows[i].size, 402, r.t, r.r - 6, r.b, r.t + 12, MC_F_SMALL, 10,
                MC_AL_RIGHT, sv, sv, sv, 0);
            continue;
        }
        if (ui->screen != MC_SCR_FILES)
        {
            run(&R, ui->rows[i].text, r.l + 7, r.t, r.r - 6, r.b, r.t + 12, MC_F_UI, 12,
                MC_AL_LEFT, tv, tv, tv, 0);
            continue;
        }
        run(&R, ui->rows[i].text, r.l + 7, r.t, 262, r.b, r.t + 12, MC_F_UI, 12,
            MC_AL_LEFT, tv, tv, tv, 0);
        run(&R, ui->rows[i].fmt, 268, r.t, 318, r.b, r.t + 12, MC_F_SMALL, 10,
            MC_AL_LEFT, sv, sv, sv, 0);
        run(&R, ui->rows[i].size, 318, r.t, 372, r.b, r.t + 12, MC_F_SMALL, 10,
            MC_AL_RIGHT, sv, sv, sv, 0);
        run(&R, mc_ui_row_mark(&ui->rows[i]), 390, r.t, r.r - 2, r.b, r.t + 12, MC_F_SMALL, 10,
            MC_AL_LEFT, tv, tv, tv, 0);
    }

    /* LCD */
    {
        int tl = ui->glyph != MC_GLYPH_NONE ? LCD_TEXT_LG : LCD_TEXT_L;
        int rr = ui->lcd_right[0] ? 372 : 446;
        int hb = ui->progress >= 0 ? 261 : 263;
        if (ui->glyph == MC_GLYPH_WARN || ui->glyph == MC_GLYPH_ERROR)
            run(&R, "!", LCD_GLYPH_L, LCD_GLYPH_T, LCD_GLYPH_L + 16, LCD_GLYPH_T + 16,
                LCD_GLYPH_T + 12, MC_F_LCDB, 11, MC_AL_CENTER, 255, 255, 255, 0);
        run(&R, ui->lcd_head, tl, 247, rr, 266, hb, MC_F_LCD, 12, MC_AL_LEFT, 34, 42, 32, 0);
        run(&R, ui->lcd_right, 372, 247, 446, 266, hb, MC_F_LCDB, 12, MC_AL_RIGHT, 34, 42, 32, 0);
        run(&R, ui->lcd_detail, tl, 266, 446, 280, ui->progress >= 0 ? 275 : 279,
            MC_F_SMALL, 10, MC_AL_LEFT, 70, 82, 66, 0);
        if (R.n > 0 && ui->lcd_detail[0] && strcmp(R.out[R.n - 1].text, ui->lcd_detail) == 0)
            R.out[R.n - 1].trunc = MC_TR_MIDDLE;
    }
    return R.n;
}

/* =========== (F12) secondary windows: Preferences, Help, Credits, About (declared in mc_dlg.h; kept in this file so the Mac projects need no new source) =========== */

typedef struct { short w, h, pt, head, mono, title; short l, r, y0, pitch, ih, lw, bh, bw, fl_dy, ft_dy, fc_dy, fgap, hbelow; } PrefsT;
static const PrefsT kPrefs[2] =
{   /* Compact (as 1.0 F11, plus the window-size row), Large */
    { 420, 0, 12, 16, 12, 16, 24, 396, 16, 34, 18, 150, 20, 76, 0, 22, 20, 0, 114 },
    { 500, 0, 14, 18, 14, 20, 28, 472, 20, 40, 22, 190, 28, 92, 0, 26, 24, 0, 120 }
};
static void put(McDlgItem *i, int l, int t, int r, int b, int base) { i->l = (short)l; i->t = (short)t; i->r = (short)r; i->b = (short)b; i->base = (short)base; }

void mc_dlg_geom(int kind, int mode, int g3, McDlgGeom *g)
{
    int L = mode == MC_LAYOUT_LARGE;
    memset(g, 0, sizeof *g);
    g->body_pt = (short)(L ? 14 : 12); g->head_pt = (short)(L ? 18 : 16); g->mono_pt = (short)(L ? 14 : 12); g->title_pt = (short)(L ? 20 : 16);
    if (kind == MC_DLG_PREFS)
    {
        const PrefsT *p = &kPrefs[L];
        int i, y, yw, yf, n = g3 ? 5 : 4, bh = p->bh, base = L ? 16 : 14;
        for (i = 0; i < 5; i++)
            put(&g->it[PI_C0 + i], p->l, p->y0 + i * p->pitch, p->r, p->y0 + i * p->pitch + p->ih, p->y0 + i * p->pitch + base);
        yw = p->y0 + n * p->pitch;
        put(&g->it[PI_WLABEL], p->l, yw, p->l + p->lw, yw + p->ih, yw + base);
        put(&g->it[PI_WBTN], p->l + p->lw + 8, yw - 1, p->r, yw + p->ih + 1, yw + base);
        yf = yw + p->pitch;
        y = yf;
        put(&g->it[PI_FLABEL], p->l, y, p->r - p->bw - 8, y + p->ih, y + base);
        put(&g->it[PI_FOLDER], p->l, y + p->ft_dy, p->r - p->bw - 8, y + p->ft_dy + p->ih, y + p->ft_dy + base);
        put(&g->it[PI_CHOOSE], p->r - p->bw, y + p->fc_dy, p->r, y + p->fc_dy + bh, y + p->fc_dy + base);
        g->w = p->w; g->h = (short)(y + p->hbelow);
        put(&g->it[PI_OK], p->r - p->bw, g->h - (L ? 44 : 40), p->r, g->h - (L ? 16 : 20), g->h - (L ? 26 : 25));
        put(&g->it[PI_CANCEL], p->r - 2 * p->bw - 10, g->it[PI_OK].t, p->r - p->bw - 10, g->it[PI_OK].b, g->it[PI_OK].base);
        return;
    }
    if (kind == MC_DLG_HELP || kind == MC_DLG_CREDITS)
    {
        int w, h;
        if (L) { w = kind == MC_DLG_HELP ? 520 : 480; h = kind == MC_DLG_HELP ? 400 : 320; }
        else   { w = kind == MC_DLG_HELP ? 420 : 400; h = kind == MC_DLG_HELP ? 320 : 270; }
        g->w = (short)w; g->h = (short)h;
        if (L)
        {
            put(&g->it[TW_VIEW], 24, 20, w - 44, h - 64, 0);
            put(&g->it[TW_SCROLL], w - 40, 19, w - 24, h - 63, 0);
            put(&g->it[TW_OK], w - 116, h - 48, w - 24, h - 20, h - 29);
        }
        else
        {
            put(&g->it[TW_VIEW], 20, 16, w - 36, h - 52, 0);
            put(&g->it[TW_SCROLL], w - 36, 15, w - 20, h - 51, 0);
            put(&g->it[TW_OK], w - 96, h - 36, w - 20, h - 16, h - 22);
        }
        return;
    }
    /* About: Compact 400x270; Large 480x324 (x 1.2) */
    if (!L)
    {
        g->w = 400; g->h = 270; g->title_pt = 22;
        put(&g->it[AB_ART], 20, 34, 380, 130, 0);
        put(&g->it[AB_URL1], 120, 160, 280, 174, 170);
        put(&g->it[AB_URL2], 110, 176, 290, 190, 186);
        put(&g->it[AB_CREDITS], 206, 232, 290, 256, 249);
        put(&g->it[AB_OK], 300, 232, 380, 256, 249);
        put(&g->it[AB_TITLE], 150, 50, 390, 74, 68);
        put(&g->it[AB_VERSION], 150, 74, 390, 90, 86);
        put(&g->it[AB_BY], 10, 138, 390, 156, 152);
        put(&g->it[AB_LIBS], 10, 193, 390, 211, 207);
        put(&g->it[AB_AI], 10, 208, 390, 226, 222);
    }
    else
    {
        g->w = 480; g->h = 324; g->title_pt = 26;
        put(&g->it[AB_ART], 24, 41, 456, 156, 0);
        put(&g->it[AB_URL1], 144, 192, 336, 209, 204);
        put(&g->it[AB_URL2], 132, 211, 348, 228, 224);
        put(&g->it[AB_CREDITS], 247, 278, 348, 307, 298);
        put(&g->it[AB_OK], 360, 278, 456, 307, 298);
        put(&g->it[AB_TITLE], 180, 60, 468, 89, 82);
        put(&g->it[AB_VERSION], 180, 89, 468, 108, 103);
        put(&g->it[AB_BY], 12, 165, 468, 187, 182);
        put(&g->it[AB_LIBS], 12, 232, 468, 254, 248);
        put(&g->it[AB_AI], 12, 250, 468, 272, 266);
    }
}

void mc_dlg_about_render(const McDlgGeom *g, McCanvas *cv, int no_art)
{
    McRect m;
    mc_rect_set(&m, 0, 0, g->w, g->h);
    mc_skin_metal(cv, &m);
    mc_skin_frame(cv, mc_ui_layout_mode() == MC_LAYOUT_LARGE ? 30 : MC_TITLE10_H);
    if (mc_ui_layout_mode() == MC_LAYOUT_LARGE) mc_rect_set(&m, 10, 9, 22, 21); else mc_rect_set(&m, 9, 7, 21, 19);
    mc_skin_round_button(cv, &m, 0, MC_ST_NORMAL);
    if (no_art) { m.l = g->it[AB_ART].l; m.t = g->it[AB_ART].t; m.r = g->it[AB_ART].r; m.b = g->it[AB_ART].b; mc_skin_motif(cv, &m, 1); }
    m.l = g->it[AB_CREDITS].l; m.t = g->it[AB_CREDITS].t; m.r = g->it[AB_CREDITS].r; m.b = g->it[AB_CREDITS].b; mc_skin_button(cv, &m, MC_BTN_PLAIN, MC_ST_NORMAL);
    m.l = g->it[AB_OK].l; m.t = g->it[AB_OK].t; m.r = g->it[AB_OK].r; m.b = g->it[AB_OK].b; mc_skin_button(cv, &m, MC_BTN_PRIMARY, MC_ST_NORMAL);
}

static const char *const kCreditsP[] =
{
    "Classic Media Center 0.9.1 Beta by smithwicks-red.",
    "macTLS: TLS 1.2/1.3 for Mac OS 9, built on BearSSL (MIT licence).",
    "MC Garamond: EB Garamond, SIL Open Font License 1.1, renamed.",
    "H264 Classic / AVCDecLib: FFmpeg code under the LGPL 2.1 or later.",
    "h264bsd: Apache License 2.0.",
    "Built with AI assistance (Claude). Every build was tested on real Macs.", NULL
};
static const char *const kHelpP[] =
{
    "Searching. Pick a source with Command-1 to 5 (Internet Archive, PeerTube, YouTube, "
    "Archive Collections, NASA), type a few words and press Return.",
    "Playing. Select a film and press Return or click Play. The dot tells you what to "
    "expect on this Mac: green plays now, a green ring probably plays, amber may stutter, "
    "red is too heavy for this processor, grey will not play.",
    "Posters. The panel on the right shows the selected film's poster and details. "
    "Posters are fetched only when you pause on a row, never while a film plays. Turn "
    "them off in Preferences to save memory.",
    "Slow links. Download First (Options menu or Preferences) saves the whole film "
    "before playing. Stop, Escape or Command-period cancels.",
    "Keys. Tab moves between the field and the list; Command-[ goes back; Command-] "
    "shows more results; Command-L copies the link of the selection.", NULL
};
int mc_dlg_text(int kind, char *out, long max)
{
    const char *const *p = kind == MC_DLG_HELP ? kHelpP : kCreditsP;
    long n = 0;
    int  i;
    for (i = 0; p[i] != NULL; i++)
    {
        long k = (long)strlen(p[i]);
        if (n + k + 3 >= max) break;
        if (i > 0) { out[n++] = '\015'; out[n++] = '\015'; }
        memcpy(out + n, p[i], (size_t)k); n += k;
    }
    out[n] = 0;
    return (int)n;
}

/* ---- host mock-ups ---- */
static int runs_n;
static void drun(McRun *out, int max, const char *t, int l, int tt, int r, int b, int base, int role, int size, int align, int v)
{
    McRun *u;
    size_t k = strlen(t);
    if (runs_n >= max || k == 0) return;
    u = &out[runs_n++];
    if (k >= sizeof u->text) k = sizeof u->text - 1;
    memcpy(u->text, t, k); u->text[k] = 0;
    u->box.l = (short)l; u->box.t = (short)tt; u->box.r = (short)r; u->box.b = (short)b; u->base = (short)base;
    u->role = (unsigned char)role; u->size = (unsigned char)size; u->align = (unsigned char)align; u->trunc = MC_TR_END;
    u->rgb[0] = u->rgb[1] = u->rgb[2] = (unsigned char)v; u->emboss = 0;
}

int mc_dlg_runs(int kind, int mode, int g3, const char *win_choice, McRun *out, int max)
{
    McDlgGeom g;
    const McDlgItem *i;
    int bp, k;
    mc_dlg_geom(kind, mode, g3, &g);
    bp = g.body_pt; runs_n = 0;
    if (kind == MC_DLG_PREFS)
    {
        static const char *const lab[5] = { MC_PREFS_C0, MC_PREFS_C1, MC_PREFS_C2, MC_PREFS_C3, MC_PREFS_C4 };
        for (k = 0; k < (g3 ? 5 : 4); k++)
        { i = &g.it[PI_C0 + k]; drun(out, max, lab[k], i->l + 22, i->t, i->r, i->b, i->base, MC_F_UI, bp, MC_AL_LEFT, 0); }
        i = &g.it[PI_WLABEL]; drun(out, max, MC_PREFS_WLABEL, i->l, i->t, i->r, i->b, i->base, MC_F_UI, bp, MC_AL_LEFT, 0);
        i = &g.it[PI_WBTN]; drun(out, max, win_choice, i->l + 8, i->t, i->r - 20, i->b, i->base, MC_F_UI, bp, MC_AL_LEFT, 0);
        i = &g.it[PI_FLABEL]; drun(out, max, MC_PREFS_FLABEL, i->l, i->t, i->r, i->b, i->base, MC_F_UI, bp, MC_AL_LEFT, 0);
        i = &g.it[PI_FOLDER]; drun(out, max, "Media Center Downloads (beside the application)", i->l, i->t, i->r, i->b, i->base, MC_F_UI, bp, MC_AL_LEFT, 60);
        i = &g.it[PI_CHOOSE]; drun(out, max, "Choose\311", i->l + 4, i->t, i->r - 4, i->b, i->base, MC_F_BTN, bp, MC_AL_CENTER, 0);
        i = &g.it[PI_CANCEL]; drun(out, max, "Cancel", i->l + 4, i->t, i->r - 4, i->b, i->base, MC_F_BTN, bp, MC_AL_CENTER, 0);
        i = &g.it[PI_OK]; drun(out, max, "OK", i->l + 4, i->t, i->r - 4, i->b, i->base, MC_F_BTN, bp, MC_AL_CENTER, 0);
    }
    else if (kind == MC_DLG_HELP || kind == MC_DLG_CREDITS)
    {   /* the first lines, wrapped by character count (TextEdit wraps the real thing); line height = body * 1.3 */
        char t[1200];
        int cols = (g.it[TW_VIEW].r - g.it[TW_VIEW].l) * 100 / (bp * 46), y = g.it[TW_VIEW].t, lh = bp + bp / 4 + 2, n;
        int p = 0;
        char line[130];
        n = mc_dlg_text(kind, t, (long)sizeof t);
        while (p < n && y + lh <= g.it[TW_VIEW].b + 2)
        {
            int e = p, c = 0, brk = -1;
            if (t[p] == '\015') { p++; y += lh; continue; }
            while (e < n && t[e] != '\015' && c < cols) { if (t[e] == ' ') brk = e; e++; c++; }
            if (e < n && t[e] != '\015' && brk > p) e = brk;
            memcpy(line, t + p, (size_t)(e - p)); line[e - p] = 0;
            drun(out, max, line, g.it[TW_VIEW].l, y, g.it[TW_VIEW].r, y + lh, y + bp + 1, MC_F_UI, bp, MC_AL_LEFT, 0);
            p = e; while (p < n && t[p] == ' ') p++;
            y += lh;
        }
        i = &g.it[TW_OK]; drun(out, max, "OK", i->l + 4, i->t, i->r - 4, i->b, i->base, MC_F_BTN, bp, MC_AL_CENTER, 0);
    }
    else
    {
        i = &g.it[AB_TITLE]; drun(out, max, "Classic Media Center", i->l, i->t, i->r, i->b, i->base, MC_F_HEAD, g.title_pt, MC_AL_LEFT, 30);
        i = &g.it[AB_VERSION]; drun(out, max, MC_VARIANT_G3 ? "version 0.9.1 Beta \341 G3 build" : "version 0.9.1 Beta \341 G4 build", i->l, i->t, i->r, i->b, i->base, MC_F_MONO, g.mono_pt, MC_AL_LEFT, 30);
        i = &g.it[AB_BY]; drun(out, max, "by smithwicks-red", i->l, i->t, i->r, i->b, i->base, MC_F_UI, bp, MC_AL_CENTER, 30);
        i = &g.it[AB_URL1]; drun(out, max, "github.com/smithwicks-red", i->l, i->t, i->r, i->b, i->base, MC_F_UI, bp, MC_AL_CENTER, 30);
        i = &g.it[AB_URL2]; drun(out, max, "smithwicks.freeshell.net", i->l, i->t, i->r, i->b, i->base, MC_F_UI, bp, MC_AL_CENTER, 30);
        i = &g.it[AB_LIBS]; drun(out, max, MC_ABOUT_LIBS, i->l, i->t, i->r, i->b, i->base, MC_F_UI, bp, MC_AL_CENTER, 30);
        i = &g.it[AB_AI]; drun(out, max, MC_ABOUT_AI, i->l, i->t, i->r, i->b, i->base, MC_F_UI, bp, MC_AL_CENTER, 30);
        i = &g.it[AB_CREDITS]; drun(out, max, "Credits", i->l + 4, i->t, i->r - 4, i->b, i->base, MC_F_BTN, bp, MC_AL_CENTER, 0);
        i = &g.it[AB_OK]; drun(out, max, "OK", i->l + 4, i->t, i->r - 4, i->b, i->base, MC_F_BTN, bp, MC_AL_CENTER, 0);
    }
    return runs_n;
}

void mc_dlg_render(int kind, int mode, int g3, McCanvas *cv)
{
    McDlgGeom g;
    McRect r;
    int k;
    mc_dlg_geom(kind, mode, g3, &g);
    if (kind == MC_DLG_ABOUT) { mc_dlg_about_render(&g, cv, 1); return; }
    mc_rect_set(&r, 0, 0, g.w, g.h);
    mc_skin_fill(cv, &r, 0, 0xDD, 0xDD, 0xDD, 256);
    if (kind == MC_DLG_PREFS)
    {
        for (k = 0; k < (g3 ? 5 : 4); k++)
        {
            mc_rect_set(&r, g.it[PI_C0 + k].l, g.it[PI_C0 + k].t + 1, g.it[PI_C0 + k].l + 16, g.it[PI_C0 + k].t + 17);
            mc_skin_checkbox(cv, &r, k == 1 ? 0 : 1, MC_ST_NORMAL);
        }
        mc_rect_set(&r, g.it[PI_WBTN].l, g.it[PI_WBTN].t, g.it[PI_WBTN].r, g.it[PI_WBTN].b); mc_skin_popup(cv, &r, MC_ST_NORMAL);
        mc_rect_set(&r, g.it[PI_FOLDER].l, g.it[PI_FOLDER].t, g.it[PI_FOLDER].r, g.it[PI_FOLDER].b); mc_skin_frame_rect(cv, &r, 0x99, 0x99, 0x99);
        mc_rect_set(&r, g.it[PI_CHOOSE].l, g.it[PI_CHOOSE].t, g.it[PI_CHOOSE].r, g.it[PI_CHOOSE].b); mc_skin_button(cv, &r, MC_BTN_PLAIN, MC_ST_NORMAL);
        mc_rect_set(&r, g.it[PI_CANCEL].l, g.it[PI_CANCEL].t, g.it[PI_CANCEL].r, g.it[PI_CANCEL].b); mc_skin_button(cv, &r, MC_BTN_PLAIN, MC_ST_NORMAL);
        mc_rect_set(&r, g.it[PI_OK].l, g.it[PI_OK].t, g.it[PI_OK].r, g.it[PI_OK].b); mc_skin_button(cv, &r, MC_BTN_PRIMARY, MC_ST_NORMAL);
        return;
    }
    mc_rect_set(&r, g.it[TW_VIEW].l - 2, g.it[TW_VIEW].t - 2, g.it[TW_VIEW].r + 2, g.it[TW_VIEW].b + 2); mc_skin_fill(cv, &r, 0, 0xFF, 0xFF, 0xFF, 256);
    mc_skin_frame_rect(cv, &r, 0x99, 0x99, 0x99);
    mc_rect_set(&r, g.it[TW_SCROLL].l, g.it[TW_SCROLL].t, g.it[TW_SCROLL].r, g.it[TW_SCROLL].b); mc_skin_scroller(cv, &r, 40, 12, 0, 1);
    mc_rect_set(&r, g.it[TW_OK].l, g.it[TW_OK].t, g.it[TW_OK].r, g.it[TW_OK].b); mc_skin_button(cv, &r, MC_BTN_PRIMARY, MC_ST_NORMAL);
}
