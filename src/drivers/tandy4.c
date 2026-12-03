/* Tandy 320x200x16 mode 09h. Four 8K banks, high nibble first.
 * Memory surfaces use the same packed pixels without scanline interleaving.
 * Screen writes use the physical segment certified by the cooperating kernel
 * (9800h on original Tandy, 1800h on expanded PCjr).
 * Deliberately does not program page registers or claim conventional RAM.
 */
#include "device.h"
#include "vgaplan4.h"
#include "fb.h"
#include "genmem.h"
DEFINE_applyOpR

extern unsigned int tandy_screen_segment;

/* byte offset of each screen row in the interleaved mode 09h layout: bank (y & 3) at 8 KB steps,
 * 160 bytes per row within a bank. A lookup replaces a multiply and two shifts per pixel. */
static unsigned int rowoff[200];
static int rowoff_ready;

static void rowoff_init(void)
{
    int y;
    for (y = 0; y < 200; y++)
        rowoff[y] = ((unsigned)(y & 3) << 13) + (unsigned)(y >> 2) * 160;
    rowoff_ready = 1;
}

static FARADDR pixeladdr(PSD p, MWCOORD x, MWCOORD y)
{
    if (p->flags & PSF_SCREEN) {
        if (!rowoff_ready)
            rowoff_init();
        return MK_FP(tandy_screen_segment, rowoff[y] + (x >> 1));
    }
    return (FARADDR)(p->addr + (unsigned)y * p->pitch + (x >> 1));
}
static MWPIXELVAL readpixel(PSD p, MWCOORD x, MWCOORD y)
{
    return (*pixeladdr(p,x,y) >> ((1-(x&1))*4)) & 15;
}
static void putpixel(PSD p, MWCOORD x, MWCOORD y, MWPIXELVAL c, int op)
{
    FARADDR a = pixeladdr(p,x,y);
    unsigned shift = (1-(x&1))*4;
    unsigned char old = *a;
    unsigned value = op == MWROP_COPY ? c : applyOpR(op,c,(old>>shift)&15);
    *a = (old & ~(15<<shift)) | ((value & 15)<<shift);
}
static void drawpixel(PSD p, MWCOORD x, MWCOORD y, MWPIXELVAL c)
{
    putpixel(p,x,y,c,gr_mode);
}
/* a horizontal line: odd ends pixel by pixel, the middle byte by byte in every raster mode */
static void hline(PSD p, MWCOORD x, MWCOORD end, MWCOORD y, MWPIXELVAL c)
{
    FARADDR a;
    unsigned char cc = (c & 15) * 17;
    if ((x&1) && x<=end) putpixel(p,x++,y,c,gr_mode);
    if (x >= end) {
        if (x == end) putpixel(p,x,y,c,gr_mode);
        return;
    }
    a = pixeladdr(p,x,y);
    if (gr_mode == MWROP_COPY) {
        while (x<end) { *a++ = cc; x+=2; }
    } else {
        while (x<end) {
            unsigned char old = *a;
            *a++ = (unsigned char)((applyOpR(gr_mode, c, old >> 4) << 4) | (applyOpR(gr_mode, c, old & 15) & 15));
            x+=2;
        }
    }
    if (x<=end) putpixel(p,x,y,c,gr_mode);
}
static void vline(PSD p, MWCOORD x, MWCOORD y, MWCOORD end, MWPIXELVAL c)
{
    unsigned shift = (1-(x&1))*4;
    if (p->flags & PSF_SCREEN) {
        if (!rowoff_ready)
            rowoff_init();
        while (y<=end) {
            FARADDR a = MK_FP(tandy_screen_segment, rowoff[y] + (x >> 1));
            unsigned char old = *a;
            unsigned value = gr_mode == MWROP_COPY ? c : applyOpR(gr_mode,c,(old>>shift)&15);
            *a = (old & ~(15<<shift)) | ((value & 15)<<shift);
            y++;
        }
    } else
        while (y<=end) putpixel(p,x,y++,c,gr_mode);
}
/* Both endpoints are in the same physical video segment. A complete
 * scanline never overlaps another, even across the four banks. */
static void copy_screen_row(unsigned dst, unsigned src, unsigned bytes)
{
#ifdef __ia16__
    __asm__ volatile (
        "push %%ds\n\t"
        "push %%es\n\t"
        "mov %%ax, %%ds\n\t"
        "mov %%ax, %%es\n\t"
        "cld\n\t"
        "shr $1, %%cx\n\t"
        "rep movsw\n\t"
        "jnc 1f\n\t"
        "movsb\n\t"
        "1:\n\t"
        "pop %%es\n\t"
        "pop %%ds"
        : "+S"(src), "+D"(dst), "+c"(bytes)
        : "a"(tandy_screen_segment) : "cc", "memory");
#else
    FARADDR d = MK_FP(tandy_screen_segment, dst), s = MK_FP(tandy_screen_segment, src);
    while (bytes--) *d++ = *s++;
#endif
}

static void blit(PSD d, MWCOORD dx, MWCOORD dy, MWCOORD w, MWCOORD h,
                 PSD s, MWCOORD sx, MWCOORD sy, int op)
{
    MWCOORD i,j,x,y;
    MWPIXELVAL c;
    int transparent = op == MWROP_SRCTRANSCOPY;
    int backward = d==s && (dy>sy || (dy==sy && dx>sx));
    if (op>MWROP_SIMPLE_MAX) op=MWROP_COPY;
    if (op == MWROP_COPY && d == s && (d->flags & PSF_SCREEN) &&
        dx == sx && !((dx | w) & 1)) {
        if (dy == sy) return;
        if (!rowoff_ready) rowoff_init();
        for (j = 0; j < h; ++j) {
            y = dy > sy ? h - 1 - j : j;
            copy_screen_row(rowoff[dy+y] + (dx >> 1),
                            rowoff[sy+y] + (sx >> 1), w >> 1);
        }
        return;
    }
    if (op == MWROP_COPY && !(dx & 1) && !(sx & 1) && !(w & 1) && !backward) {
        for (j=0;j<h;++j) {                     /* even-aligned copy: whole bytes */
            FARADDR da = pixeladdr(d,dx,dy+j), sa = pixeladdr(s,sx,sy+j);
            for (i=0;i<w;i+=2) *da++ = *sa++;
        }
        return;
    }
    for (j=0;j<h;++j) {
        y=backward ? h-1-j : j;
        for (i=0;i<w;++i) {
            x=backward ? w-1-i : i;
            c = readpixel(s,sx+x,sy+y);
            if (!transparent || c != s->transcolor)
                putpixel(d,dx+x,dy+y,c,op);
        }
    }
}
/* Text: a 1-bit glyph (16-bit words, most significant bit first, src_pitch bytes per row) to the
 * screen or a memory surface, 1 bits in the foreground colour, 0 bits left alone or in the
 * background colour with usebg. The engine clips the destination before calling (srcx may start
 * inside a word). Two pixels go out per byte; before, every glyph pixel went through DrawPixel,
 * and the per-glyph fallback also re-showed the software cursor between glyphs. */
static void maskblit(PSD p, PMWBLITPARMS gc)
{
    MWCOORD y, w = gc->width, h = gc->height;
    unsigned char fg = gc->fg_pixelval & 15, bg = gc->bg_pixelval & 15, pair = fg * 17;
    const MWIMAGEBITS *row = (const MWIMAGEBITS *)((const unsigned char *)gc->data + gc->src_pitch * (unsigned)gc->srcy) + (gc->srcx >> 4);
    unsigned skip = gc->srcx & 15;
    for (y = 0; y < h; y++, row = (const MWIMAGEBITS *)((const unsigned char *)row + gc->src_pitch)) {
        const MWIMAGEBITS *s = row;
        FARADDR a = pixeladdr(p, gc->dstx, gc->dsty + y);
        unsigned bits = ((unsigned)*s++ << skip) & 0xFFFFu;
        int left = 16 - (int)skip, n = w;
        if (gc->dstx & 1) {                             /* a lone first pixel in a low nibble */
            if (bits & 0x8000) *a = (*a & 0xF0) | fg;
            else if (gc->usebg) *a = (*a & 0xF0) | bg;
            a++; n--;
            bits = (bits << 1) & 0xFFFFu;
            if (--left == 0) { bits = *s++; left = 16; }
        }
        while (n >= 2) {                                /* whole bytes: two pixels at a time */
            unsigned b0, b1;
            b0 = bits & 0x8000; bits = (bits << 1) & 0xFFFFu;
            if (--left == 0) { bits = *s++; left = 16; }
            b1 = bits & 0x8000; bits = (bits << 1) & 0xFFFFu;
            if (--left == 0) { bits = *s++; left = 16; }
            if (gc->usebg) *a = (unsigned char)(((b0 ? fg : bg) << 4) | (b1 ? fg : bg));
            else if (b0 && b1) *a = pair;
            else if (b0) *a = (*a & 0x0F) | (fg << 4);
            else if (b1) *a = (*a & 0xF0) | fg;
            a++; n -= 2;
        }
        if (n) {                                        /* a last pixel in a high nibble */
            if (bits & 0x8000) *a = (*a & 0x0F) | (fg << 4);
            else if (gc->usebg) *a = (*a & 0x0F) | (bg << 4);
        }
    }
}
static SUBDRIVER packed4 = {
    drawpixel, readpixel, hline, vline, gen_fillrect, blit,
    0, 0, 0, 0, maskblit               /* BlitCopyMaskMonoWordMSB: core font glyphs */
};
PSUBDRIVER tandyplan4[4] = { &packed4 };
PSUBDRIVER memplan4[4] = { &packed4 };
int tandy_init(PSD p)
{
    p->pitch=160;
    p->addr=0;
    p->size=0;
    return 1;
}
