/*
    mc_layout.c -- Classic Media Center 0.6 UI model (U1b + U3: no
    collapse button). See mc_layout.h.
*/
#include <string.h>
#include "mc_layout.h"

/* ---------------- the widget table (l, t, r, b) at 480x360 ---------------- */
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
/* (1.0) 640x460 (D1 MC10_DESIGN_SPEC.md section 4) */
static const McRect kRects10[W_COUNT] =
{   /* (F11) title strip 26 px; everything below moved down 4 px, the LCD 4 px taller, bottom margin 20 */
    {   0,   0, 640,  26 },     /* W_TITLE    */
    {   9,   7,  21,  19 },     /* W_CLOSE    */
    {  25,   7,  37,  19 },     /* W_SHADE    */
    { 174,  41, 514,  63 },     /* W_FIELD    */
    { 524,  40, 624,  64 },     /* W_SEARCH   */
    {  16,  68, 404,  90 },     /* W_HEADING  */
    {  16,  92, 404, 334 },     /* W_LIST     */
    {  16, 346, 624, 406 },     /* W_LCD      */
    {   0,   0,   0,   0 },     /* W_DLFIRST  (1.0: Preferences) */
    {   0,   0,   0,   0 },     /* W_INSECURE (1.0: Preferences) */
    {  16, 416, 102, 440 },     /* W_BACK     */
    { 112, 416, 224, 440 },     /* W_MORE     */
    { 432, 416, 518, 440 },     /* W_STOP     */
    { 528, 416, 624, 440 },     /* W_PLAY     */
    {  16,  41, 164,  63 },     /* W_SOURCE   */
    { 254,  69, 404,  89 },     /* W_SUB      */
    { 416,  92, 624, 334 }      /* W_DETAILS  */
};
static const McRect *kRects = kRects06;
static int gV10 = 0;
/* (0.7) the field beside the source pop-up */
static const McRect kFieldSrc = { 146, 31, 382, 53 };

static const char *const kLabels[W_COUNT] =
{
    "Classic Media Center", "", "", "", "Search", "", "", "",
    "Download first", "Skip certificate checks (unsafe)",
    "Back", "More results", "Stop", "Play", "", ""
};

/* inside the list well: rows on the left, the scroller on the right
   ((1.0) under the column header 17,89,402,108) */
#define LIST_IN_L (gV10 ? 17 : 13)
#define LIST_IN_T (gV10 ? 113 : 78)
#define LIST_IN_R (gV10 ? 403 : 467)
#define LIST_IN_B (gV10 ? 333 : 238)
#define SCROLL_W  (gV10 ? 15 : 12)
#define ROW_H     (gV10 ? 22 : MC_ROW_H)

/* the LCD's insides */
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

void mc_ui_layout(int v10)
{
    gV10 = v10 != 0;
    kRects = gV10 ? kRects10 : kRects06;
}
int mc_ui_layout_v10(void) { return gV10; }
int mc_ui_win_w(void) { return gV10 ? MC_WIN10_W : MC_WIN_W; }
int mc_ui_win_h(void) { return gV10 ? MC_WIN10_H : MC_WIN_H; }
void mc_ui_poster_rect(McRect *r) { mc_rect_set(r, 436, 104, 604, 216); }
int mc_ui_title_h(void) { return gV10 ? MC_TITLE10_H : MC_TITLE_H; }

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
        mc_rect_set(&r, 17, 93, 402, 112);
        mc_skin_fill(cv, &r, 0, 0xE4, 0xE4, 0xE1, 256);
        mc_rect_set(&r, 17, 112, 402, 113);
        mc_skin_fill(cv, &r, 0, 0xB5, 0xB5, 0xB0, 256);
        for (i = ui->top; i < ui->nrows && i < ui->top + MC_LIST_ROWS; i++)
        {
            int d = mc_ui_row_dot(&ui->rows[i]);
            mc_ui_row_rect(ui, i, &r);
            if (i == ui->sel) mc_skin_selection(cv, &r, ui->active && en);
            else if ((i - ui->top) & 1) mc_skin_fill(cv, &r, 0, 0xF3, 0xF5, 0xF8, 256);
            if (d && i == ui->sel && ui->active && en) mc_skin_dot_halo(cv, 310, r.t + 11, d);
            else if (d) mc_skin_dot(cv, 310, r.t + 11, d);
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
    if (ui->det_dot) mc_skin_dot(cv, 440, 318, ui->det_dot);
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
                    if (gV10) mc_skin_caret(cv, b.l + 8, b.t + 5, b.b - 5);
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
                        mc_rect_set(&b, 24, 353, 40, 369);
                        mc_skin_glyph(cv, &b, ui->glyph);
                    }
                    mc_rect_set(&b, 32, 375, 608, 385);
                    mc_skin_progress10(cv, &b, ui->progress);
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
    char cutA[130], cutB[130];   /* (F11) every text run is >= 12 pt: UI roles are MC Garamond Text 12 (Mac: FOND 280), headings MC Garamond */
    int  w, v, i, en, tl;
    McRect r, o;
    const McRect *k;

    run(R, kLabels[W_TITLE], 44, 0, 596, MC_TITLE10_H, 19, MC_F_TITLE, 16,
        MC_AL_CENTER, ui->active ? 34 : 120, ui->active ? 34 : 120,
        ui->active ? 36 : 122, 1);
    mc_ui_wrect(ui, W_FIELD, &r);
    if (ui->field[0] && ui->draw_field_text)
        run(R, ui->field, r.l + 8, r.t + 2, r.r - 8, r.b - 2, 56, MC_F_UI, 12, MC_AL_LEFT, 0, 0, 0, 0);
    else if (ui->field[0] == 0)
        run(R, ui->placeholder[0] ? ui->placeholder : "Search Internet Archive",
            r.l + 12, r.t + 2, r.r - 8, r.b - 2, 56, MC_F_UI, 12, MC_AL_LEFT, 158, 158, 162, 0);
    if (mc_ui_shown(ui, W_SOURCE))
    {
        k = &kRects[W_SOURCE];
        en = (ui->flags[W_SOURCE] & MC_WF_ENABLED) != 0;
        grey(en, &v);
        run(R, ui->src_label, 26, k->t, k->r - 22, k->b, 56, MC_F_UI, 12, MC_AL_LEFT, v, v, v, 0);
    }
    if (mc_ui_shown(ui, W_SUB))
    {
        k = &kRects[W_SUB];
        en = (ui->flags[W_SUB] & MC_WF_ENABLED) != 0;
        grey(en, &v);
        run(R, ui->sub_label, k->l + 8, k->t, k->r - 20, k->b, k->t + 14, MC_F_UI, 12,
            MC_AL_LEFT, v, v, v, 0);
        run(R, ui->heading, 16, 68, 156, 90, 84, MC_F_HEAD, 16, MC_AL_LEFT, INK, 0);
        run(R, ui->head_right, 158, 70, 250, 90, 84, MC_F_UI, 12, MC_AL_RIGHT, DIM, 0);
    }
    else
    {
        run(R, ui->heading, 16, 68, 280, 90, 84, MC_F_HEAD, 16, MC_AL_LEFT, INK, 0);
        run(R, ui->head_right, 282, 70, 404, 90, 84, MC_F_UI, 12, MC_AL_RIGHT, DIM, 0);
    }
    for (w = W_SEARCH; w < W_COUNT; w++)
    {
        k = &kRects[w];
        if (w == W_HEADING || w == W_LIST || w == W_LCD || w == W_DETAILS
            || w == W_SOURCE || w == W_SUB || !mc_ui_shown(ui, w)) continue;
        en = (ui->flags[w] & MC_WF_ENABLED) != 0;
        grey(en, &v);
        run(R, kLabels[w], k->l + 4, k->t, k->r - 4, k->b, k->t + 16, MC_F_BTN, 12,
            MC_AL_CENTER, v, v, v, 0);
    }
    /* list: column header, rows. Columns: title 26..236, length right at 296, dot 310, mark 320..386 */
    run(R, "Title", 26, 93, 236, 112, 107, MC_F_UI, 12, MC_AL_LEFT, DIM, 0);
    run(R, "Length", 238, 93, 296, 112, 107, MC_F_UI, 12, MC_AL_RIGHT, DIM, 0);
    run(R, "On this Mac", 320, 93, 386, 112, 107, MC_F_UI, 12, MC_AL_LEFT, DIM, 0);
    en = (ui->flags[W_LIST] & MC_WF_ENABLED) != 0;
    if (ui->nrows == 0)
        run(R, ui->list_hint, LIST_IN_L, LIST_IN_T, LIST_IN_R - SCROLL_W, LIST_IN_B,
            (LIST_IN_T + LIST_IN_B) / 2 + 4, MC_F_UI, 12, MC_AL_CENTER, DIS, 0);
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
        run(R, row->text, 26, r.t, 236, r.b, r.t + 15, MC_F_UI, 12, MC_AL_LEFT, tv, tv, tv, 0);
        run(R, d, 238, r.t, 296, r.b, r.t + 15, MC_F_UI, 12, MC_AL_RIGHT, sv, sv, sv, 0);
        if (mc_ui_row_dot(row))
            run(R, mc_ui_row_mark(row), 320, r.t, 386, r.b, r.t + 15, MC_F_UI, 12,
                MC_AL_LEFT, tv, tv, tv, 0);
    }
    /* details panel */
    if (ui->det_title[0] == 0)
    {
        run(R, "Nothing selected", 420, 224, 620, 244, 240, MC_F_HEAD, 14, MC_AL_CENTER, DIM, 0);
        run(R, "Posters and details for", 420, 248, 620, 264, 261, MC_F_UI, 12, MC_AL_CENTER, DIS, 0);
        run(R, "the selected film appear here.", 420, 264, 620, 280, 277, MC_F_UI, 12, MC_AL_CENTER, DIS, 0);
    }
    else
    {
        McRect p;
        mc_ui_poster_rect(&p);
        if (ui->poster == MC_PST_LOADING)
            run(R, "Loading poster\311", p.l, p.b - 26, p.r, p.b - 10, p.b - 14, MC_F_UI, 12,
                MC_AL_CENTER, 187, 187, 182, 0);
        run(R, ui->det_title, 436, 222, 604, 242, 236, MC_F_HEAD, 14, MC_AL_LEFT, INK, 0);
        run(R, ui->det_meta1, 436, 243, 604, 258, 254, MC_F_UI, 12, MC_AL_LEFT, INK, 0);
        run(R, ui->det_meta2, 436, 258, 604, 273, 269, MC_F_UI, 12, MC_AL_LEFT, INK, 0);
        run(R, ui->det_desc[0], 436, 275, 604, 290, 287, MC_F_UI, 12, MC_AL_LEFT, DIM, 0);
        run(R, ui->det_desc[1], 436, 290, 604, 305, 302, MC_F_UI, 12, MC_AL_LEFT, DIM, 0);
        run(R, ui->det_mark, 450, 309, 614, 326, 322, MC_F_UI, 12, MC_AL_LEFT, INK, 0);
    }
    /* LCD: Monaco 12 for the status, the rate and the hint line (the LCD keeps Monaco) */
    tl = ui->glyph != MC_GLYPH_NONE ? 46 : 32;
    if (ui->glyph == MC_GLYPH_WARN || ui->glyph == MC_GLYPH_ERROR)
        run(R, "!", 24, 353, 40, 369, 365, MC_F_LCDB, 12, MC_AL_CENTER, 255, 255, 255, 0);
    run(R, mid_cut(ui->lcd_head, cutA), tl, 352, ui->lcd_right[0] ? 504 : 608, 370, 366, MC_F_MONO, 12,
        MC_AL_LEFT, 36, 54, 26, 0);
    run(R, ui->lcd_right, 504, 352, 608, 370, 366, MC_F_MONO, 12, MC_AL_RIGHT, 36, 54, 26, 0);
    {
        const char *h = mid_cut(ui->lcd_hint[0] ? ui->lcd_hint : ui->lcd_detail, cutB);
        if (ui->progress >= 0)
            run(R, h, 32, 387, 608, 402, 399, MC_F_MONO, 12, MC_AL_LEFT, 62, 94, 42, 0);
        else
            run(R, h, tl, 374, 608, 392, 388, MC_F_MONO, 12, MC_AL_LEFT, 62, 94, 42, 0);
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
