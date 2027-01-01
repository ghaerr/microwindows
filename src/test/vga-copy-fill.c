/* Standalone Nano-X fixture for the existing stock GrFillRect/GrLine APIs.
 * Run against the normal VGA server. Enter advances each visible state.
 * Compile for ELKS with the usual Nano-X client library and include files. */
#include <stdio.h>
#include <sys/time.h>
#include "nano-X.h"

static unsigned long ms(void)
{
    struct timeval t;
    gettimeofday(&t, 0);
    return (unsigned long)t.tv_sec * 1000UL + t.tv_usec / 1000UL;
}
static void color(GR_GC_ID gc, unsigned n)
{
    GrSetGCForegroundPixelVal(gc, n & 15);
}
static void rect(GR_WINDOW_ID w, GR_GC_ID gc, int x, int y, int width, int height, unsigned c)
{
    color(gc, c);
    GrFillRect(w, gc, x, y, width, height);
}
static void stage(GR_WINDOW_ID w, GR_GC_ID gc, int h, unsigned phase)
{
    int i, j;
    switch (phase) {
    case 0:
        /* Large fully visible rectangles: each edge byte is filled. */
        for (j = 0; j < 6; ++j)
            for (i = 0; i < 16; ++i)
                rect(w, gc, 8, i * (h / 16), 608, h / 16, (i + j) & 15);
        break;
    case 1:
        /* Short and long spans, all byte phases, edge preservation. */
        rect(w, gc, 0, 0, 624, h, 7);
        for (j = 0; j < 6; ++j)
            for (i = 0; i < 32; ++i) {
                int y = (i * 10) % (h - 12);
                int x = (i & 7) + 5;
                rect(w, gc, x, y, 1 + i % 17, 8, (i + j) & 15);
                rect(w, gc, 52 + x, y, 560 - 2 * x, 8, (i + j + 3) & 15);
                color(gc, i ^ j);
                GrLine(w, gc, 35 + (i & 7), y + 9, 615 - (i & 7), y + 9);
            }
        break;
    case 2:
        /* Valid rectangles clipped at window/child boundaries. */
        GrSetGCMode(gc, GR_MODE_COPY | GR_MODE_EXCLUDECHILDREN);
        for (j = 0; j < 6; ++j)
            for (i = 0; i < 16; ++i)
                rect(w, gc, -9 + (i & 7), (i * 17) % h - 6,
                     650, 21, (i + 2 * j) & 15);
        GrSetGCMode(gc, GR_MODE_COPY);
        break;
    case 3:
        /* The pre-existing non-COPY path must remain exact. */
        GrSetGCMode(gc, GR_MODE_XOR | GR_MODE_EXCLUDECHILDREN);
        for (j = 0; j < 3; ++j)
            for (i = 0; i < 12; ++i)
                rect(w, gc, 3 + 43 * i, 7 + 9 * i, 79, 54, (i + j + 1) & 15);
        GrSetGCMode(gc, GR_MODE_COPY);
        break;
    }
}
int main(void)
{
    GR_SCREEN_INFO si;
    GR_WINDOW_ID w, child = 0;
    GR_GC_ID gc;
    GR_GC_INFO info;
    GR_PALETTE pal;
    GR_EVENT ev;
    unsigned phase, i, checksum = 0;
    int h;
    unsigned long start, elapsed;

    if (GrOpen() < 0) return 1;
    GrGetScreenInfo(&si);
    if (si.cols != 640 || si.rows < 350 || si.ncolors != 16) {
        GrClose(); return 2;
    }
    h = si.rows - 24;
    GrGetSystemPalette(&pal);
    if (pal.count != 16) { GrClose(); return 3; }
    for (i = 0; i < 16; ++i)
        checksum = checksum * 31U + pal.palette[i].r + pal.palette[i].g * 3U +
            pal.palette[i].b * 5U;
    w = GrNewWindowEx(GR_WM_PROPS_NODECORATE | GR_WM_PROPS_NOAUTOMOVE, "",
                      GR_ROOT_WINDOW_ID, 8, 8, 624, h, GR_RGB(255,255,255));
    gc = GrNewGC();
    GrSelectEvents(w, GR_EVENT_MASK_KEY_DOWN | GR_EVENT_MASK_EXPOSURE);
    GrMapWindow(w);
    GrSetFocus(w);
    do {
        GrGetNextEventTimeout(&ev, 15000);
        if (ev.type == GR_EVENT_TYPE_TIMEOUT) { GrClose(); return 5; }
    } while (ev.type != GR_EVENT_TYPE_EXPOSURE);
    GrGetGCInfo(gc, &info);
    printf("VGA %u x %u palette=%d check=%04x\n", si.cols, si.rows, pal.count, checksum);
    fflush(stdout);
    for (phase = 0; phase < 4; ++phase) {
        if (phase == 2) {
            child = GrNewWindow(w, 181, 83, 141, 117, 0,
                                GR_RGB(0, 255, 255), GR_RGB(0,0,0));
            GrMapWindow(child);
            GrSetFocus(w);
            GrGetGCInfo(gc, &info);
        }
        start = ms();
        stage(w, gc, h, phase);
        GrGetGCInfo(gc, &info);   /* synchronous fence for the drawing requests */
        elapsed = ms() - start;
        printf("VGA_PHASE %u elapsed_ms=%lu\n", phase, elapsed);
        fflush(stdout);
        do {
            GrGetNextEventTimeout(&ev, 15000);
            if (ev.type == GR_EVENT_TYPE_TIMEOUT) {
                GrDestroyWindow(w);
                GrDestroyGC(gc);
                GrClose();
                return 4;
            }
        } while (ev.type != GR_EVENT_TYPE_KEY_DOWN);
    }
    if (child) GrDestroyWindow(child);
    GrDestroyWindow(w);
    GrDestroyGC(gc);
    GrClose();
    puts("VGA_FILL_DONE");
    return 0;
}
