#!/usr/bin/env python3
"""Check the production VGA COPY span and rectangle logic against RAM."""
from pathlib import Path
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[1] / "drivers/vgaplan4_vga.c").read_text()

def function(name):
    start = source.index("static void\n" + name + "(")
    end = source.index("\n}\n", start) + 3
    return source[start:end]

mock = r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef unsigned char *FARADDR;
typedef int MWCOORD, MWPIXELVAL;
typedef struct { int flags, portrait; void *Update; } DEV, *PSD;
#define PSF_SCREEN 1
#define MWROP_COPY 0
#define BYTESPERLINE 80
static unsigned char plane[80 * 480 + 2];
static unsigned char expected[sizeof(plane)];
#define SCREENBASE (plane + 1)
static int gr_mode, ink, draws, fallback;
static unsigned char bitmask;
#define DRAWON ++draws
#define DRAWOFF --draws
#define set_color(c) (ink = !!(c))
#define set_op(op) assert(!(op))
#define select_and_set_mask(m) (bitmask = (unsigned char)(m))
#define RMW_FP(p) (*(p) = (*(p) & ~bitmask) | (ink ? bitmask : 0))
static void vga_copybytes(FARADDR dst, unsigned n) {
    assert(bitmask == 255);
    memset(dst, ink ? 255 : 0, n);
}
static void gen_fillrect(PSD p, MWCOORD x1, MWCOORD y1,
                        MWCOORD x2, MWCOORD y2, MWPIXELVAL c) {
    (void)p; (void)x1; (void)y1; (void)x2; (void)y2; (void)c;
    ++fallback;
}
static void seed(unsigned n) {
    unsigned i;
    for (i=0;i<n;i++) plane[i]=expected[i]=(unsigned char)(i*37+(i>>3)*19);
}
static void pixel(int x,int y,int value) {
    unsigned p=1+y*80+(x>>3), mask=128U>>(x&7);
    expected[p]=(expected[p]&~mask)|(value?mask:0);
}
'''
test = r'''
int main(void) {
    unsigned long spans=0, rects=0;
    int x1,x2,c,k,y1,y2,x,y;
    DEV dev={PSF_SCREEN,0,0};
    for(c=0;c<=1;c++)
        for(x1=0;x1<640;x1++)
            for(x2=x1;x2<640;x2++) {
                seed(82); ink=c;
                for(x=x1;x<=x2;x++) pixel(x,0,c);
                vga_copyspan(SCREENBASE+(x1>>3),x1,x2);
                assert(!memcmp(plane,expected,82));
                ++spans;
            }
    for(c=0;c<=1;c++)for(k=0;k<48;k++) {
        x1=(k*31)%640; x2=x1+(k*53)%(640-x1);
        y1=(k*17)%480; y2=y1+(k*29)%(480-y1);
        seed(sizeof(plane));
        for(y=y1;y<=y2;y++)for(x=x1;x<=x2;x++)pixel(x,y,c);
        vga_fillrect(&dev,x1,y1,x2,y2,c);
        assert(!memcmp(plane,expected,sizeof(plane)) && !draws && !fallback);
        ++rects;
    }
    seed(sizeof(plane));
    gr_mode=1;
    vga_fillrect(&dev,0,0,639,479,1);
    gr_mode=MWROP_COPY; dev.portrait=1;
    vga_fillrect(&dev,0,0,639,479,1);
    dev.portrait=0; dev.flags=0;
    vga_fillrect(&dev,0,0,639,479,1);
    dev.flags=PSF_SCREEN; dev.Update=&dev;
    vga_fillrect(&dev,0,0,639,479,1);
    assert(fallback==4 && !draws && !memcmp(plane,expected,sizeof(plane)));
    printf("%lu exact spans, %lu exact rectangles, four generic fallback cases\n",spans,rects);
    return 0;
}
'''
with tempfile.TemporaryDirectory() as td:
    f = Path(td) / "test.c"
    f.write_text(mock + function("vga_copyspan") + function("vga_fillrect") + test)
    exe = f.with_suffix("")
    subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                    "-O2", str(f), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
