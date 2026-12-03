/* Standalone real-mode ELKS regression; run only at the PC-98 text shell,
 * without an active graphics application. This writes to all four graphics
 * planes. Build with the PC-98 Makefile.elks driver flags, -Idrivers, and
 * link drivers/vgaplan4_mem_pc98.o with -Wl,--gc-sections. */
#include <stdio.h>
#include "device.h"
#include "vgaplan4.h"
static unsigned short segs[] = {0xa800, 0xb000, 0xb800, 0xe000};
static SCREENDEVICE dev;
static unsigned char ink(unsigned p, unsigned y, unsigned x)
{
    unsigned t = y * 31u + x * 137u + p * 797u;
    return (unsigned char)((t >> 3) ^ t ^ (y << 3));
}
static int check(int x, int sy, int dy, int w, int h)
{
    unsigned p, b, y;
    for (p=0; p<4; ++p) {
        FARADDR v=MK_FP(segs[p],0);
        for (y=0; y<400; ++y)
            for (b=0; b<80; ++b) *v++ = ink(p,y,b);
    }
    vga_blit(&dev,x,dy,w,h,&dev,x,sy,MWROP_COPY);
    for (p=0; p<4; ++p) {
        FARADDR v=MK_FP(segs[p],0);
        for (y=0; y<400; ++y) {
            for (b=0; b<80; ++b) {
                unsigned left=b*8, right=left+8, m=0xff, exp=ink(p,y,b);
                if ((int)y>=dy && (int)y<dy+h && (int)right>x && (int)left<x+w) {
                    if ((int)left<x) m >>= (x-left);
                    if ((int)right>x+w) m &= 0xff << (right-(x+w));
                    exp = (exp & ~m) | (ink(p,(int)y-dy+sy,b) & m);
                }
                if (*v++ != (unsigned char)exp) {
                    printf("FAIL p%u y%u byte%u\n",p,y,b); return 1;
                }
            }
        }
    }
    return 0;
}
int main(void)
{
    int i; static const int cases[][5] = {
        {0,17,18,624,381},{0,18,17,624,381},{1,3,4,6,390},
        {3,4,3,630,390},{8,388,0,632,12},{8,0,388,632,12},
        {635,3,19,5,378},{7,209,209,626,184}
    };
    outb(0x01,0x6a); /* the fourth plane is accessible in 16-color mode */
    dev.xres=640; dev.yres=400; dev.flags=PSF_SCREEN;
    for (i=0;i<8;++i) {
        if (check(cases[i][0],cases[i][1],cases[i][2],cases[i][3],cases[i][4])) return 1;
        printf("OK %d\n",i+1);
    }
    puts("PC98 VIDEO COPY PASS: 8/8"); return 0;
}
