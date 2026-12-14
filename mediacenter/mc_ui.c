/* Copyright (c) 2026 Smithwicks (https://github.com/smithwicks-red)
   Part of Classic Media Center: https://github.com/smithwicks-red/classic-media-center
   SPDX-License-Identifier: MIT -- see the LICENSE file in the repository.
   Keep this notice in all copies or substantial portions of this file. */
/*
    mc_ui.c -- Classic Media Center 0.6: the portable controller of the
    skinned window. See mc_ui.h. C89, no Toolbox calls, no floating
    point; strings are MacRoman (0xD2/0xD3 curly quotes, 0xE1 middle dot).
*/
#include <stdio.h>
#include <string.h>
#include "mc_ui.h"
#include "mc_provider.h"                       /* (0.7c) */

static void cpy(char *d, const char *s, size_t n)
{
    size_t k = strlen(s);
    if (k >= n) k = n - 1;
    memcpy(d, s, k);
    d[k] = 0;
}

static int prefix(const char *s, const char *p)
{
    return strncmp(s, p, strlen(p)) == 0;
}

/* ---------------- LCD ---------------- */
static void lcd_set(McCtl *c, const char *head, const char *detail,
                    const char *right, int progress, int glyph)
{
    McUi *ui = &c->ui;
    if (head != NULL) cpy(ui->lcd_head, head, sizeof ui->lcd_head);
    if (detail != NULL) cpy(ui->lcd_detail, detail, sizeof ui->lcd_detail);
    if (right != NULL) cpy(ui->lcd_right, right, sizeof ui->lcd_right);
    ui->progress = progress;
    ui->glyph = glyph;
    mc_ui_dirty(ui, W_LCD);
}

static void save_lcd(McCtl *c)
{
    cpy(c->sv_head, c->ui.lcd_head, sizeof c->sv_head);
    cpy(c->sv_detail, c->ui.lcd_detail, sizeof c->sv_detail);
    cpy(c->sv_right, c->ui.lcd_right, sizeof c->sv_right);
    c->sv_progress = c->ui.progress;
    c->sv_glyph = c->ui.glyph;
    c->sv_mode = c->lcd_mode;
}

static void restore_lcd(McCtl *c)
{
    lcd_set(c, c->sv_head, c->sv_detail, c->sv_right, c->sv_progress,
            c->sv_glyph);
    c->lcd_mode = c->sv_mode;
}

/* While the quit warning shows, status updates go to the saved copy
   (swap in, update, swap out), so the warning stays and nothing is lost. */
static int swap_in(McCtl *c)
{
    char h[160], d[200], r[32];
    int  p, g, m;
    if (!c->ui.quit_pending) return 0;
    cpy(h, c->ui.lcd_head, sizeof h); cpy(d, c->ui.lcd_detail, sizeof d);
    cpy(r, c->ui.lcd_right, sizeof r);
    p = c->ui.progress; g = c->ui.glyph; m = c->lcd_mode;
    restore_lcd(c);
    cpy(c->sv_head, h, sizeof c->sv_head); cpy(c->sv_detail, d, sizeof c->sv_detail);
    cpy(c->sv_right, r, sizeof c->sv_right);
    c->sv_progress = p; c->sv_glyph = g; c->sv_mode = m;
    return 1;
}

static void swap_out(McCtl *c, int swapped)
{
    if (swapped) (void)swap_in(c);   /* the same swap puts the warning back */
}

static void end_warning(McCtl *c)
{
    if (!c->ui.quit_pending) return;
    c->ui.quit_pending = 0;
    restore_lcd(c);
}

/* ---------------- focus / TextEdit ---------------- */
static void sync(McCtl *c)
{
    McUi *ui = &c->ui;
    int   want;
    mc_ui_sync(ui);
    want = ui->active && ui->focus == MC_FOC_FIELD
           && (ui->flags[W_FIELD] & MC_WF_ENABLED) != 0;
    if (want != c->te_on)
    {
        c->te_on = want;
        if (c->cb.te_focus != NULL) c->cb.te_focus(c->cb.ref, want);
    }
}

static void set_focus(McCtl *c, int f)
{
    McUi *ui = &c->ui;
    if (ui->focus == f) return;
    ui->focus = f;
    mc_ui_dirty(ui, W_FIELD);
    mc_ui_dirty(ui, W_LIST);
    mc_ui_dirty(ui, W_SEARCH);
    mc_ui_dirty(ui, W_PLAY);
}

void mcu_init(McCtl *c, const McUiCb *cb)
{
    memset(c, 0, sizeof *c);
    if (cb != NULL) c->cb = *cb;
    mc_ui_init(&c->ui);
    c->ui.draw_field_text = 0;   /* TextEdit draws the field's text */
    c->te_on = 0;
    c->page = 1;
    c->src = -1;                 /* (0.7) no sources: the 0.6 layout */
    c->sub = -1;
    cpy(c->ui.list_hint, "Films from the Internet Archive", sizeof c->ui.list_hint);
    sync(c);
}

/* ---------------- actions ---------------- */
static void flash(McCtl *c, int act)
{
    int w = mc_ui_act_button(act);
    if (w != W_NONE && c->cb.flash != NULL) c->cb.flash(c->cb.ref, w);
}

static int do_act(McCtl *c, int act)
{
    McUiCb *b = &c->cb;
    switch (act)
    {
    case MC_ACT_SEARCH:
        flash(c, act);
        if (b->search != NULL) b->search(b->ref, 0);
        break;
    case MC_ACT_PLAY:
        flash(c, act);
        if (b->play != NULL) b->play(b->ref);
        break;
    case MC_ACT_BACK:
        flash(c, act);
        if (b->back != NULL) b->back(b->ref);
        break;
    case MC_ACT_STOP:
        flash(c, act);
        if (b->stop != NULL) b->stop(b->ref);
        break;
    case MC_ACT_CANCEL:
        lcd_set(c, "Download cancelled.", "", "", -1, MC_GLYPH_NONE);
        c->lcd_mode = MCU_LCD_PLAIN;
        if (b->cancel != NULL) b->cancel(b->ref);
        break;
    case MC_ACT_CUT: case MC_ACT_COPY: case MC_ACT_PASTE: case MC_ACT_SELALL:
        if (c->ui.busy) return MC_ACT_NONE;
        set_focus(c, MC_FOC_FIELD);
        sync(c);
        if (b->te_edit != NULL) b->te_edit(b->ref, act);
        break;
    default:
        break;
    }
    sync(c);
    return act;
}

int mcu_quit(McCtl *c)
{
    int r = MCU_QUIT_NOW;
    end_warning(c);                 /* a second Quit: the LCD as it was */
    save_lcd(c);
    if (c->cb.quit != NULL) r = c->cb.quit(c->cb.ref);
    if (r == MCU_QUIT_NOW) return 1;
    if (r == MCU_QUIT_CLOSING)
    {
        lcd_set(c, "Closing the film in QuickTime Player, then quitting.",
                "Media Center quits as soon as QuickTime lets go of it.", "",
                -1, MC_GLYPH_BUSY);
        c->lcd_mode = MCU_LCD_PLAIN;
        sync(c);
        return 0;
    }
    /* WARNED: the LCD warning, no alert (mcs's own status line text is
       replaced; the LCD from before the Quit comes back afterwards) */
    c->ui.quit_pending = 1;
    c->warn_t = c->now;
    lcd_set(c, "Still streaming. Quit again to stop and quit.",
            "QuickTime Player is playing a film through Media Center. Quit again within 10 s, or press Stop first.",
            "", -1, MC_GLYPH_WARN);
    sync(c);
    return 0;
}

int mcu_key(McCtl *c, int ch, int mods)
{
    int act, cmd = (mods & MC_MOD_CMD) != 0;
    if (cmd && (ch == 'q' || ch == 'Q'))
        return mcu_quit(c) ? MC_ACT_QUIT : MC_ACT_NONE;
    end_warning(c);
    if (cmd && ch >= '1' && ch <= '9' && c->nsrc > 0)
    {   /* (0.7) Cmd-1..Cmd-9: the Source menu's keys */
        int i = ch - '1';
        if (i < c->nsrc && !c->ui.busy && !c->ui.serving) (void)mcu_pick_source(c, i);
        sync(c);
        return MC_ACT_MOVED;
    }
    act = mc_ui_key(&c->ui, ch, mods);
    sync(c);
    if (act == MC_ACT_TYPE)
    {
        if (c->ui.busy || !c->te_on) return MC_ACT_NONE;
        if (c->cb.te_key != NULL) c->cb.te_key(c->cb.ref, ch, mods);
        return act;
    }
    if (act == MC_ACT_QUIT) return MC_ACT_NONE;   /* never via mc_ui_key */
    return do_act(c, act);
}

int mcu_edit(McCtl *c, int act)
{
    end_warning(c);
    if (act != MC_ACT_CUT && act != MC_ACT_COPY && act != MC_ACT_PASTE
        && act != MC_ACT_SELALL) return MC_ACT_NONE;
    return do_act(c, act);
}

int mcu_click(McCtl *c, int x, int y, int mods, int dbl, int *w, int *part)
{
    McUi *ui = &c->ui;
    int   row, hit;
    (void)mods;
    hit = mc_ui_hit(ui, x, y, part, &row);
    *w = hit;
    if (hit != W_CLOSE) end_warning(c);
    if (hit == W_NONE || hit == W_TITLE) return MCU_CLICK_DRAG;
    if (!(ui->flags[hit] & MC_WF_ENABLED) || !ui->active)
    {
        sync(c);
        return MCU_CLICK_NONE;
    }
    switch (hit)
    {
    case W_FIELD:
        set_focus(c, MC_FOC_FIELD);
        sync(c);
        return MCU_CLICK_FIELD;
    case W_SOURCE: case W_SUB:              /* (0.7) */
        if (ui->busy || ui->serving)        /* (F5) no source change while streaming */
        { sync(c); return MCU_CLICK_NONE; }
        ui->pressed = hit;
        sync(c);
        return MCU_CLICK_POPUP;
    case W_LIST:
        if (*part == MC_PART_THUMB) return MCU_CLICK_THUMB;
        if (*part != MC_PART_ROW) return MCU_CLICK_SCROLL;
        if (ui->nrows > 0) set_focus(c, MC_FOC_LIST);
        if (row >= 0)
        {
            int again = (row == ui->sel);
            mc_ui_select(ui, row);
            sync(c);
            if (dbl && again && (ui->flags[W_PLAY] & MC_WF_ENABLED))
                (void)do_act(c, MC_ACT_PLAY);
        }
        sync(c);
        return MCU_CLICK_ROW;
    default:
        ui->pressed = hit;
        sync(c);
        return MCU_CLICK_TRACK;
    }
}

void mcu_track(McCtl *c, int w, int inside)
{
    int want = inside ? w : W_NONE;
    if (c->ui.pressed != want)
    {
        c->ui.pressed = want;
        sync(c);
    }
}

int mcu_release(McCtl *c, int w, int inside)
{
    McUi *ui = &c->ui;
    ui->pressed = W_NONE;
    sync(c);
    if (!inside || !(ui->flags[w] & MC_WF_ENABLED)) return MC_ACT_NONE;
    switch (w)
    {
    case W_CLOSE:   return mcu_quit(c) ? MC_ACT_QUIT : MC_ACT_NONE;
    case W_SEARCH:
        set_focus(c, MC_FOC_FIELD);
        sync(c);
        if (c->cb.search != NULL) c->cb.search(c->cb.ref, 0);
        sync(c);
        return MC_ACT_SEARCH;
    case W_MORE:
        if (c->cb.search != NULL) c->cb.search(c->cb.ref, 1);
        sync(c);
        return MC_ACT_SEARCH;
    case W_BACK:  if (c->cb.back != NULL) c->cb.back(c->cb.ref); sync(c); return MC_ACT_BACK;
    case W_STOP:  if (c->cb.stop != NULL) c->cb.stop(c->cb.ref); sync(c); return MC_ACT_STOP;
    case W_PLAY:  if (c->cb.play != NULL) c->cb.play(c->cb.ref); sync(c); return MC_ACT_PLAY;
    case W_DLFIRST:
        ui->dl_first = !ui->dl_first;
        sync(c);
        if (c->cb.options != NULL) c->cb.options(c->cb.ref);
        return MC_ACT_MOVED;
    case W_INSECURE:
        ui->insecure = !ui->insecure;
        sync(c);
        if (c->cb.options != NULL) c->cb.options(c->cb.ref);
        return MC_ACT_MOVED;
    default:
        return MC_ACT_NONE;
    }
}

int mcu_scroll(McCtl *c, int part, int x, int y)
{
    McUi *ui = &c->ui;
    int   p, row, top = ui->top, step = MC_LIST_ROWS - 1;
    if (mc_ui_hit(ui, x, y, &p, &row) != W_LIST || p != part) return 0;
    switch (part)
    {
    case MC_PART_UP:     mc_ui_scroll(ui, top - 1); break;
    case MC_PART_DOWN:   mc_ui_scroll(ui, top + 1); break;
    case MC_PART_PAGEUP: mc_ui_scroll(ui, top - step); break;
    case MC_PART_PAGEDN: mc_ui_scroll(ui, top + step); break;
    default: return 0;
    }
    sync(c);
    return ui->top != top;
}

void mcu_thumb_begin(McCtl *c, int y)
{
    c->thumb_y0 = y;
    c->thumb_top0 = c->ui.top;
}

void mcu_thumb_move(McCtl *c, int y)
{
    McUi  *ui = &c->ui;
    McRect s, th;
    long   range, maxTop = mc_ui_max_top(ui), d, t;
    mc_ui_scroller_rect(&s);
    mc_skin_thumb(&s, ui->nrows, MC_LIST_ROWS, c->thumb_top0, &th);
    range = (long)(s.b - 2 * MC_SCROLL_ARROW - s.t) - (long)(th.b - th.t);
    if (range <= 0 || maxTop <= 0) return;
    d = (long)(y - c->thumb_y0) * maxTop;
    t = c->thumb_top0 + (d >= 0 ? (d + range / 2) / range : -((-d + range / 2) / range));
    mc_ui_scroll(ui, (int)t);
    sync(c);
}

void mcu_activate(McCtl *c, int on)
{
    on = on != 0;
    if (c->ui.active == on) return;
    c->ui.active = on;
    mc_ui_dirty_all(&c->ui);
    sync(c);
}

void mcu_idle(McCtl *c, unsigned long ticks)
{
    c->now = ticks;
    if (c->ui.quit_pending && ticks - c->warn_t > MCU_WARN_TICKS)
    {
        end_warning(c);
        sync(c);
    }
}

/* ---------------- app state ---------------- */
void mcu_set_busy(McCtl *c, int on)
{
    int sw;
    on = on != 0;
    if (c->ui.busy == on) return;
    c->ui.busy = on;
    if (!on)
    {
        sw = swap_in(c);
        if (c->lcd_mode == MCU_LCD_DOWNLOAD
            || (c->lcd_mode == MCU_LCD_BUFFER && !c->ui.serving))
        {
            c->ui.progress = -1;
            c->ui.lcd_right[0] = 0;
            if (c->ui.glyph == MC_GLYPH_BUSY) c->ui.glyph = MC_GLYPH_NONE;
            c->lcd_mode = MCU_LCD_PLAIN;
            mc_ui_dirty(&c->ui, W_LCD);
        }
        swap_out(c, sw);
    }
    sync(c);
}

void mcu_set_serving(McCtl *c, int on)
{
    int sw;
    on = on != 0;
    if (c->ui.serving == on) return;
    c->ui.serving = on;
    if (!on)
    {
        sw = swap_in(c);
        if (c->lcd_mode == MCU_LCD_STREAM || c->lcd_mode == MCU_LCD_BUFFER)
        {
            c->ui.progress = -1;
            c->ui.lcd_right[0] = 0;
            c->ui.glyph = MC_GLYPH_NONE;
            c->lcd_mode = MCU_LCD_PLAIN;
            mc_ui_dirty(&c->ui, W_LCD);
        }
        swap_out(c, sw);
        /* nothing streams any more: a pending quit warning is moot */
        end_warning(c);
    }
    sync(c);
}

void mcu_set_confirm(McCtl *c, int on)
{
    int sw = swap_in(c);
    c->ui.confirm = on != 0;
    if (on)
    {
        c->ui.glyph = MC_GLYPH_WARN;
        mc_ui_dirty(&c->ui, W_LCD);
    }
    swap_out(c, sw);
    sync(c);
}

void mcu_set_options(McCtl *c, int dl_first, int insecure)
{
    c->ui.dl_first = dl_first != 0;
    c->ui.insecure = insecure != 0;
    sync(c);
}

void mcu_set_field(McCtl *c, const char *text, long len)
{
    McUi *ui = &c->ui;
    int   was = ui->field[0] != 0;
    if (len < 0) len = 0;
    if (len > (long)sizeof ui->field - 1) len = (long)sizeof ui->field - 1;
    memcpy(ui->field, text, (size_t)len);
    ui->field[len] = 0;
    /* only the grey hint depends on it (TextEdit draws the text) */
    if (was != (ui->field[0] != 0)) mc_ui_dirty(ui, W_FIELD);
}

/* "https://host[:port]/..." after key in line -> host */
static void sniff_host(McCtl *c, const char *line)
{
    const char *p = strstr(line, "upstream https://");
    size_t n = 0;
    if (p != NULL) p += 17;
    else if ((p = strstr(line, "-> https://")) != NULL) p += 11;
    else return;
    while (p[n] && p[n] != '/' && p[n] != ':' && p[n] != ' ' && n < sizeof c->upstream - 1)
        n++;
    if (n == 0) return;
    memcpy(c->upstream, p, n);
    c->upstream[n] = 0;
}

static unsigned long num(const char **pp)
{
    unsigned long v = 0;
    const char *p = *pp;
    while (*p >= '0' && *p <= '9') v = v * 10UL + (unsigned long)(*p++ - '0');
    *pp = p;
    return v;
}

static void host_tail(McCtl *c, char *out, size_t cap, const char *lead)
{
    if (c->upstream[0])
        sprintf(out, "%.80s%s%.60s (https)", lead, lead[0] ? " \xE1 " : "", c->upstream);
    else
        cpy(out, lead, cap);
}

void mcu_status(McCtl *c, const char *line)
{
    char  d[200], r[32];
    int   sw = swap_in(c);
    const char *p;

    if (prefix(line, "Buffering "))
    {
        unsigned long pct;
        char h[64];
        p = line + 10;
        pct = num(&p);
        if (pct > 100) pct = 100;
        if (c->src_tag[0])                                   /* (0.7) */
            sprintf(h, "%.40s \xE1 buffering %lu%%", c->src_tag, pct);
        else
            sprintf(h, "Streaming via secure proxy \xE1 buffering %lu%%", pct);
        host_tail(c, d, sizeof d, "QuickTime Player opens it at 100%");
        lcd_set(c, h, d, "", (int)(pct * 10UL), MC_GLYPH_BUSY);
        c->lcd_mode = MCU_LCD_BUFFER;
    }
    else if (prefix(line, "Streaming via secure proxy: "))
    {
        p = line + 28;
        r[0] = 0;
        if (*p >= '0' && *p <= '9')
        {
            unsigned long kbs = num(&p);
            sprintf(r, "%lu KB/s", kbs);
            if (prefix(p, " KB/s, ")) p += 7;
        }
        else if (prefix(p, "idle, ")) { cpy(r, "idle", sizeof r); p += 6; }
        else if (prefix(p, "buffered, ")) { cpy(r, "buffered", sizeof r); p += 10; }   /* (0.6.1) */
        {
            char rest[120];
            cpy(rest, p, sizeof rest);
            if (c->upstream[0])
                sprintf(d, "%.60s (https) \xE1 %.110s", c->upstream, rest);
            else
                cpy(d, rest, sizeof d);
        }
        if (c->hint[0] && strlen(d) + strlen(c->hint) + 4 < sizeof d)   /* (0.8) */
        {
            strcat(d, " \xE1 ");
            strcat(d, c->hint);
        }
        lcd_set(c, c->src_tag[0] ? c->src_tag : "Streaming to QuickTime Player.",
                d, r, -1, MC_GLYPH_BUSY);                   /* (0.7) */
        c->lcd_mode = MCU_LCD_STREAM;
    }
    else if (prefix(line, "Downloading: ") && c->lcd_mode == MCU_LCD_DOWNLOAD)
    {
        /* the progress callback (called right after) owns the LCD */
    }
    else
    {
        lcd_set(c, line, "", "", -1,
                c->ui.confirm ? MC_GLYPH_WARN : MC_GLYPH_NONE);
        c->lcd_mode = MCU_LCD_PLAIN;
    }
    swap_out(c, sw);
}

/* (0.6.1) lines that belong in the log file only: the LCD's detail line
   shows user-facing status. (0.6 showed "FONTTEST ..." there.) */
static int is_log_only(const char *line)
{
    static const char *const kLogOnly[] = {
        "proxy:", "FONTTEST", "DUMP ", "MARK ", "STREAMING ", "STOP:", "HOOK:",
        "QUIT:", "SEARCH ", "GET ", "POST ", "Window:", "CPU type", "Event loop",
        "Film average", "  HTTP", "  box ", "  Apple event", "  30",
        "NET:", "FILE ", "FILES ", "HOOK query", "CONFIRM needed", "Trying ",
        "G3 ", NULL
    };
    int i;
    for (i = 0; kLogOnly[i] != NULL; i++)
        if (prefix(line, kLogOnly[i])) return 1;
    return 0;
}

void mcu_set_hint(McCtl *c, const char *text)
{
    int sw;
    cpy(c->hint, text, sizeof c->hint);
    if (c->hint[0] && c->lcd_mode == MCU_LCD_PLAIN)
    {
        sw = swap_in(c);
        cpy(c->ui.lcd_detail, c->hint, sizeof c->ui.lcd_detail);
        mc_ui_dirty(&c->ui, W_LCD);
        swap_out(c, sw);
    }
}

void mcu_detail(McCtl *c, const char *line)
{
    int sw;
    sniff_host(c, line);
    if (line[0] == 0 || is_log_only(line)) return;
    if (c->lcd_mode != MCU_LCD_PLAIN) return;   /* owned by the gauge */
    sw = swap_in(c);
    cpy(c->ui.lcd_detail, line, sizeof c->ui.lcd_detail);
    mc_ui_dirty(&c->ui, W_LCD);
    swap_out(c, sw);
}

static void mb1(char *out, unsigned long bytes)
{
    unsigned long kb = bytes / 1024UL;
    sprintf(out, "%lu.%lu", kb / 1024UL, ((kb % 1024UL) * 10UL) / 1024UL);
}

void mcu_progress(McCtl *c, unsigned long done, unsigned long total,
                  unsigned long ticks)
{
    char h[64], d[200], r[32], a[24], b[24], left[48];
    unsigned long dk = done / 1024UL, tk = total / 1024UL, kbs = 0, pm = 0;
    int sw = swap_in(c);

    if (tk > 0) pm = (dk > 4000000UL) ? dk / (tk / 1000UL ? tk / 1000UL : 1UL)
                                      : dk * 1000UL / tk;
    if (pm > 1000UL) pm = 1000UL;
    if (ticks > 0) kbs = dk / ticks * 60UL + (dk % ticks) * 60UL / ticks;
    sprintf(h, "Downloading %lu%%", pm / 10UL);
    r[0] = 0;
    if (kbs > 0) sprintf(r, "%lu KB/s", kbs);
    mb1(a, done);
    mb1(b, total);
    left[0] = 0;
    if (kbs > 0 && tk > dk)
    {
        unsigned long secs = (tk - dk) / kbs;
        if (secs < 60UL) cpy(left, " \xE1 under a minute left", sizeof left);
        else sprintf(left, " \xE1 about %lu min left", (secs + 59UL) / 60UL);
    }
    if (total > 0) sprintf(d, "%s of %s MB%s", a, b, left);
    else sprintf(d, "%s MB", a);
    lcd_set(c, h, d, r, total > 0 ? (int)pm : -1, MC_GLYPH_NONE);
    c->lcd_mode = MCU_LCD_DOWNLOAD;
    swap_out(c, sw);
}

/* ---------------- the list ---------------- */
static void clear_rows(McUi *ui)
{
    memset(ui->rows, 0, sizeof ui->rows);
    ui->nrows = 0;
    ui->top = 0;
    ui->sel = -1;
    mc_ui_dirty(ui, W_LIST);
    mc_ui_dirty(ui, W_HEADING);
}

void mcu_show_empty(McCtl *c, const char *hint)
{
    McUi *ui = &c->ui;
    clear_rows(ui);
    ui->screen = MC_SCR_SEARCH;
    ui->more_avail = 0;
    ui->heading[0] = 0;
    ui->head_right[0] = 0;
    cpy(ui->list_hint, hint != NULL ? hint : "", sizeof ui->list_hint);
    if (ui->focus == MC_FOC_LIST) set_focus(c, MC_FOC_FIELD);
    sync(c);
}

void mcu_show_results(McCtl *c, const McSearch *s, const char *terms,
                      int page, int sel)
{
    McUi *ui = &c->ui;
    int   i, n = s->count, first;
    if (n > MC_UI_MAXROWS) n = MC_UI_MAXROWS;
    clear_rows(ui);
    ui->screen = MC_SCR_RESULTS;
    ui->cols = 0;
    for (i = 0; i < n; i++)
    {
        cpy(ui->rows[i].text, s->hits[i].title[0] ? s->hits[i].title
                                                 : s->hits[i].identifier,
            sizeof ui->rows[i].text);
        /* (0.7) channel / account / center and length; archive.org
           rows stay as 0.6 (one column) */
        if (s->prov != MCP_ID_ARCHIVE && s->prov != MCP_ID_COLLECTIONS)
        {
            cpy(ui->rows[i].who, s->hits[i].author, sizeof ui->rows[i].who);
            if (s->prov == MCP_ID_NASA) mc_dur_or_dash(s->hits[i].dur_s, ui->rows[i].size);   /* (F10 R10#16) "-" until the metadata says */
            else mcu_fmt_len(s->hits[i].dur_s, ui->rows[i].size);
            if (ui->rows[i].who[0] || ui->rows[i].size[0]) ui->cols = 1;
        }
    }
    ui->nrows = n;
    ui->more_avail = (s->count == MC_MAXHITS);
    if (s->prov == MCP_ID_YOUTUBE && s->more > 0 && s->count > 0)
        ui->more_avail = 1;      /* (0.7c) YouTube pages hold ~20 hits */
    c->page = page;
    if (terms[0] == 0 && c->nsub > 1 && c->sub >= 0)
        sprintf(ui->heading, "%.90s", c->sub_name[c->sub]);   /* (0.7) browse */
    else
        sprintf(ui->heading, "Results for \xD2%.70s\xD3", terms);
    first = (page - 1) * MC_MAXHITS + 1;
    if (s->numFound >= 0)
        sprintf(ui->head_right, "%ld items \xE1 %d-%d", s->numFound, first, first + n - 1);
    else
        sprintf(ui->head_right, "%d-%d", first, first + n - 1);
    if (sel >= 0) mc_ui_select(ui, sel);
    sync(c);
}

int mcu_file_dot(const McFile *f)
{
    if (f->state == MC_STATE_PLAYS) return MC_DOT_OK;
    if (f->state == MC_STATE_NEWER) return MC_DOT_NO;
    return f->hint == MC_HINT_PLAYS ? MC_DOT_OK_GUESS : MC_DOT_NO_GUESS;
}

static void file_row(McRow *r, const McFile *f)
{
    char mb[24];
    mc_file_label(f, r->text, (long)sizeof r->text);
    cpy(r->fmt, f->format, sizeof r->fmt);
    mc_file_mb(f, mb);
    sprintf(r->size, "%.10s MB", mb);
    cpy(r->mark, mc_file_mark(f), sizeof r->mark);
    r->dot = (unsigned char)mcu_file_dot(f);
    r->note = (unsigned char)(f->note == MC_FILE_NOTE_HEAVY ? MC_NOTE_HEAVY
                              : f->note == MC_FILE_NOTE_STUTTER ? MC_NOTE_STUTTER
                              : MC_NOTE_NONE);
}

void mcu_show_files(McCtl *c, const McMeta *m, const char *title, int sel)
{
    McUi *ui = &c->ui;
    int   i, n = m->nfiles;
    if (n > MC_UI_MAXROWS) n = MC_UI_MAXROWS;
    clear_rows(ui);
    ui->screen = MC_SCR_FILES;
    for (i = 0; i < n; i++) file_row(&ui->rows[i], &m->files[i]);
    ui->nrows = n;
    ui->more_avail = 0;
    cpy(ui->heading, title, sizeof ui->heading);
    sprintf(ui->head_right, "%d video file%s%s", m->nfiles, m->nfiles == 1 ? "" : "s",
            m->droppedFiles ? " (first 64)" : "");
    if (sel >= 0) mc_ui_select(ui, sel);
    sync(c);
}

void mcu_update_file(McCtl *c, const McMeta *m, int i)
{
    McRect r;
    if (i < 0 || i >= c->ui.nrows || i >= m->nfiles || c->ui.screen != MC_SCR_FILES)
        return;
    file_row(&c->ui.rows[i], &m->files[i]);
    mc_ui_row_rect(&c->ui, i, &r);
    mc_rect_union(&c->ui.dirty, &r);
    sync(c);
}

int mcu_selected(const McCtl *c)
{
    if (c->ui.sel < 0 || c->ui.sel >= c->ui.nrows) return -1;
    return c->ui.sel;
}

/* ==================================================================
   (0.7) sources: the pop-ups, the Source menu, Cmd-1..Cmd-9
   ================================================================== */
void mcu_fmt_len(long s, char *out)
{
    out[0] = 0;
    if (s <= 0) return;
    if (s >= 360000L) s = 359999L;
    if (s >= 3600L) sprintf(out, "%ld:%02ld:%02ld", s / 3600L, (s / 60L) % 60L, s % 60L);
    else sprintf(out, "%ld:%02ld", s / 60L, s % 60L);
}

static int keyis(const char *key, const char *k) { return key != NULL && strcmp(key, k) == 0; }

void mcu_source_placeholder(const char *key, const char *name,
                            const char *sub, char *out, long outMax)
{
    char t[160];
    if (keyis(key, "archive")) cpy(t, "Search the Internet Archive for films", sizeof t);
    else if (keyis(key, "youtube")) cpy(t, "Search YouTube", sizeof t);
    else if (keyis(key, "peertube")) cpy(t, "Search PeerTube videos", sizeof t);
    else if (keyis(key, "nasa")) cpy(t, "Search NASA videos", sizeof t);
    else if (keyis(key, "collections") && sub != NULL && sub[0])
        sprintf(t, "Browse %.100s", sub);
    else sprintf(t, "Search %.100s", name != NULL ? name : "");
    cpy(out, t, (size_t)outMax);
}

void mcu_source_lcd(const char *key, const char *name, const char *sub,
                    char *head, long headMax, char *detail, long detailMax)
{
    char h[160];
    const char *d = "Type a word or two and press Return.";
    if (keyis(key, "archive")) cpy(h, "Internet Archive \xE1 films \xE1 via secure proxy", sizeof h);
    else if (keyis(key, "youtube")) cpy(h, "YouTube \xE1 360p \xE1 via local proxy", sizeof h);
    else if (keyis(key, "peertube")) cpy(h, "PeerTube \xE1 SepiaSearch \xE1 via local proxy", sizeof h);
    else if (keyis(key, "nasa")) cpy(h, "NASA Image and Video Library \xE1 via local proxy", sizeof h);
    else if (keyis(key, "collections"))
    {
        sprintf(h, "Archive Collections \xE1 %.60s", sub != NULL && sub[0] ? sub : "pick a collection");
        d = "Press Return to browse, or type words to search the collection.";
    }
    else sprintf(h, "%.60s", name != NULL ? name : "");
    cpy(head, h, (size_t)headMax);
    cpy(detail, d, (size_t)detailMax);
}

/* the streaming headline per source ("" = 0.6's for archive.org) */
static void source_tag(McCtl *c)
{
    const char *k = c->src >= 0 ? c->src_key[c->src] : "";
    c->src_tag[0] = 0;
    if (keyis(k, "youtube")) cpy(c->src_tag, "YouTube \xE1 360p \xE1 via local proxy", sizeof c->src_tag);
    else if (keyis(k, "peertube")) cpy(c->src_tag, "PeerTube \xE1 via local proxy", sizeof c->src_tag);
    else if (keyis(k, "nasa")) cpy(c->src_tag, "NASA \xE1 via local proxy", sizeof c->src_tag);
    else if (keyis(k, "collections")) cpy(c->src_tag, "Archive Collections \xE1 via secure proxy", sizeof c->src_tag);
}

/* the empty list's hint for the current source */
static void source_hint(McCtl *c, char *out, size_t n)
{
    const char *k = c->src >= 0 ? c->src_key[c->src] : "";
    char t[120];
    if (keyis(k, "archive") || c->src < 0) cpy(t, "Films from the Internet Archive", sizeof t);
    else if (c->nsub > 1 && c->sub >= 0) sprintf(t, "%.90s", c->sub_name[c->sub]);
    else sprintf(t, "Videos from %.40s", c->src_name[c->src]);
    cpy(out, t, n);
}

/* labels, placeholder, LCD of the current source */
static void source_show(McCtl *c, int lcd)
{
    McUi *ui = &c->ui;
    const char *key = c->src >= 0 ? c->src_key[c->src] : "";
    const char *sub = (c->nsub > 1 && c->sub >= 0) ? c->sub_name[c->sub] : "";
    char h[160], d[200];
    if (c->src < 0) return;
    cpy(ui->src_label, c->src_name[c->src], sizeof ui->src_label);
    cpy(ui->sub_label, sub, sizeof ui->sub_label);
    mcu_source_placeholder(key, c->src_name[c->src], sub, ui->placeholder, (long)sizeof ui->placeholder);
    source_tag(c);
    if (lcd)
    {
        mcu_source_lcd(key, c->src_name[c->src], sub, h, (long)sizeof h, d, (long)sizeof d);
        lcd_set(c, h, d, "", -1, MC_GLYPH_NONE);
        c->lcd_mode = MCU_LCD_PLAIN;
    }
    mc_ui_dirty(ui, W_FIELD);
    mc_ui_dirty(ui, W_SOURCE);
    mc_ui_dirty(ui, W_HEADING);
    sync(c);
}

void mcu_clear_sources(McCtl *c)
{
    c->nsrc = 0; c->src = -1; c->nsub = 0; c->sub = -1;
    c->ui.src_label[0] = 0; c->ui.sub_label[0] = 0; c->ui.placeholder[0] = 0;
    c->src_tag[0] = 0;
    mc_ui_dirty_all(&c->ui);
    sync(c);
}

int mcu_add_source(McCtl *c, const char *key, const char *name)
{
    if (c->nsrc >= MCU_SRC_MAX || key == NULL || name == NULL) return -1;
    cpy(c->src_key[c->nsrc], key, sizeof c->src_key[0]);
    cpy(c->src_name[c->nsrc], name, sizeof c->src_name[0]);
    return c->nsrc++;
}

int mcu_source_index(const McCtl *c, const char *key)
{
    int i;
    for (i = 0; i < c->nsrc; i++)
        if (key != NULL && strcmp(c->src_key[i], key) == 0) return i;
    return -1;
}

void mcu_set_source(McCtl *c, int i)
{
    if (i < 0 || i >= c->nsrc) return;
    c->src = i;
    if (c->ui.nrows == 0) source_hint(c, c->ui.list_hint, sizeof c->ui.list_hint);
    source_show(c, 1);
}

void mcu_set_subs(McCtl *c, int n, const char *const *names, int cur)
{
    int i;
    if (n < 0) n = 0;
    if (n > MCU_SUB_MAX) n = MCU_SUB_MAX;
    for (i = 0; i < n; i++) cpy(c->sub_name[i], names[i], sizeof c->sub_name[0]);
    c->nsub = n;
    c->sub = (cur >= 0 && cur < n) ? cur : (n > 0 ? 0 : -1);
    if (c->ui.nrows == 0) source_hint(c, c->ui.list_hint, sizeof c->ui.list_hint);
    source_show(c, 1);
}

int mcu_pick_source(McCtl *c, int i)
{
    if (c->ui.busy || c->ui.serving || i < 0 || i >= c->nsrc || i == c->src) return 0;
    c->src = i;
    c->nsub = 0; c->sub = -1;              /* the app's mcu_set_subs refills */
    if (c->cb.source != NULL) c->cb.source(c->cb.ref, i, -1);
    {
        char h[96];
        source_hint(c, h, sizeof h);
        mcu_show_empty(c, h);
    }
    source_show(c, 1);
    return 1;
}

int mcu_pick_sub(McCtl *c, int i)
{
    if (c->ui.busy || c->ui.serving || i < 0 || i >= c->nsub || i == c->sub) return 0;
    c->sub = i;
    if (c->cb.source != NULL) c->cb.source(c->cb.ref, -1, i);
    {
        char h[96];
        source_hint(c, h, sizeof h);
        mcu_show_empty(c, h);
    }
    source_show(c, 1);
    return 1;
}

int mcu_popup_count(const McCtl *c, int w)
{
    return w == W_SOURCE ? c->nsrc : w == W_SUB ? (c->nsub > 1 ? c->nsub : 0) : 0;
}

const char *mcu_popup_name(const McCtl *c, int w, int i)
{
    if (i < 0 || i >= mcu_popup_count(c, w)) return "";
    return w == W_SOURCE ? c->src_name[i] : c->sub_name[i];
}

int mcu_popup_current(const McCtl *c, int w)
{
    return w == W_SOURCE ? c->src : w == W_SUB ? c->sub : -1;
}

int mcu_popup_done(McCtl *c, int w, int item)
{
    int r = 0;
    c->ui.pressed = W_NONE;
    if (w == W_SOURCE) r = mcu_pick_source(c, item);
    else if (w == W_SUB) r = mcu_pick_sub(c, item);
    sync(c);
    return r;
}
