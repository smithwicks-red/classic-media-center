/*
    mc_test08_ui.c -- (0.8) the LCD hint "Thousands of colours while
    playing" (mcu_set_hint) on the controller. With no hint set the LCD
    text is byte-for-byte 0.7b's (test06 proves the old scenes too).
    C89. mc_test08_ui: N passed, M failed.
*/
#include <stdio.h>
#include <string.h>
#include "mc_ui.h"
#include "mc_depth.h"

static int gPass = 0, gFail = 0;
#define CHECK(c) do { if (c) gPass++; else { gFail++; \
    printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

int main(void)
{
    static McCtl C;
    McUiCb cb;
    char before[200];
    memset(&cb, 0, sizeof cb);
    mcu_init(&C, &cb);
    CHECK(C.hint[0] == 0);
    mcu_status(&C, "Streaming via secure proxy: 212 KB/s, 12.3 MB sent, 1 connection.");
    strcpy(before, C.ui.lcd_detail);
    CHECK(strcmp(before, "12.3 MB sent, 1 connection.") == 0);
    mcu_set_hint(&C, MCD_HINT_TEXT);                         /* streaming: not at once ... */
    CHECK(strcmp(C.ui.lcd_detail, before) == 0);
    mcu_status(&C, "Streaming via secure proxy: 212 KB/s, 12.3 MB sent, 1 connection.");
    CHECK(strcmp(C.ui.lcd_detail, "12.3 MB sent, 1 connection. \xE1 Thousands of colours while playing") == 0);
    CHECK(strcmp(C.ui.lcd_head, "Streaming to QuickTime Player.") == 0 && strcmp(C.ui.lcd_right, "212 KB/s") == 0);
    mcu_set_hint(&C, "");                                    /* cleared: 0.7b text again */
    mcu_status(&C, "Streaming via secure proxy: 212 KB/s, 12.3 MB sent, 1 connection.");
    CHECK(strcmp(C.ui.lcd_detail, before) == 0);
    mcu_status(&C, "Type a word or two.");                   /* plain mode: shown at once */
    mcu_set_hint(&C, MCD_HINT_TEXT);
    CHECK(strcmp(C.ui.lcd_detail, MCD_HINT_TEXT) == 0);
    mcu_set_hint(&C, "");
    printf("mc_test08_ui: %d passed, %d failed\n", gPass, gFail);
    return gFail ? 1 : 0;
}
