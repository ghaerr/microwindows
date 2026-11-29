/*
 * 16 color 4 planes CGA Planar Video Driver for Microwindows
 *
 * Based on BOGL - Ben's Own Graphics Library.
 *   Written by Ben Pfaff <pfaffben@debian.org>.
 *	 BOGL is licensed under the terms of the GNU General Public License
 *
 * Copyright (c) 1999 Greg Haerr <greg@censoft.com>
 *
 * In this driver, psd->pitch is line byte length, not line pixel length
 *
 * Modified for CGA
 * T. Yamada 2024
 */

/*#define NDEBUG*/
#include <assert.h>
#include <stddef.h>
#include "device.h"
#include "vgaplan4.h"
#include "fb.h"
#include "genmem.h"

/* assumptions for speed: NOTE: psd is ignored in these routines*/
#define SCREENBASE0 	MK_FP(0xb800, 0)
#define SCREENBASE1 	MK_FP(0xba00, 0)
#define BYTESPERLINE	80

static FARADDR screenbase_table[2] = {
	SCREENBASE0, SCREENBASE1
};

/* precalculated mask bits*/
static unsigned char mask[8] = {
	0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01
};

/* Init CGA controller, calc pitch */
int
cga_init(PSD psd)
{
	psd->pitch = BYTESPERLINE;
	psd->addr = 0;		/* addr, size unused in driver */
	psd->size = 0;
	return 1;
}

/* draw a pixel at x,y of color c*/
void
cga_drawpixel(PSD psd, MWCOORD x,  MWCOORD y, MWPIXELVAL c)
{
	FARADDR dst;
	assert (x >= 0 && x < psd->xres);
	assert (y >= 0 && y < psd->yres);
	assert (c < psd->ncolors);

	DRAWON;
	/*if (y < psd->yres) {*/
		dst = screenbase_table[y&1] + x / 8 + y / 2 * BYTESPERLINE;
		if(gr_mode == MWROP_XOR) {
			if ((unsigned int)c) PUTBYTE_FP(dst,(GETBYTE_FP(dst) ^ mask[x&7]));
		} else {
			if ((unsigned int)c) ORBYTE_FP (dst,mask[x&7]);
			else				ANDBYTE_FP (dst,~mask[x&7]);
		}
	/*}*/
	DRAWOFF;
}

/* Return pixel value at x,y*/
MWPIXELVAL
cga_readpixel(PSD psd, MWCOORD x, MWCOORD y)
{
	FARADDR		src;
	MWPIXELVAL	c = 0;

	assert (x >= 0 && x < psd->xres);
	assert (y >= 0 && y < psd->yres);

	DRAWON;
	src = screenbase_table[y&1] + x / 8 + y / 2 * BYTESPERLINE;
	if(GETBYTE_FP(src) & mask[x&7])
		c = 1;
	DRAWOFF;
	return c;
}

/* Draw horizontal line from x1,y to x2,y not including final point*/
void
cga_drawhorzline(PSD psd,  MWCOORD x1,  MWCOORD x2,  MWCOORD y,
	MWPIXELVAL c)
{
	FARADDR dst, last;
	MWCOORD x1_ini = x1;

	assert (x1 >= 0 && x1 < psd->xres);
	assert (x2 >= 0 && x2 < psd->xres);
	assert (x2 >= x1);
	assert (y >= 0 && y < psd->yres);
	assert (c < psd->ncolors);

	DRAWON;
	/*if (y < psd->yres) {*/
		/* OR/AND mode is not supported for CGA for now */
		if(gr_mode == MWROP_COPY) {
			x1 = x1_ini;
			dst = screenbase_table[y&1] + x1 / 8 + y / 2 * BYTESPERLINE;
			if (x1 / 8 == x2 / 8) {
				while (x1 <= x2) {
					if ((unsigned int)c) ORBYTE_FP (dst,mask[x1&7]);
					else				ANDBYTE_FP (dst,~mask[x1&7]);
					x1++;
				}
			} else {

				while (x1 % 8) {
					if ((unsigned int)c) ORBYTE_FP (dst,mask[x1&7]);
					else				ANDBYTE_FP (dst,~mask[x1&7]);
					x1++;
				}
				if (x1_ini % 8)
					dst++;

				last = screenbase_table[y&1] + x2 / 8 + y / 2 * BYTESPERLINE;
				while (dst < last) {
					if ((unsigned int)c) PUTBYTE_FP (dst++, 255);
					else				 PUTBYTE_FP (dst++, 0);
				}

				x1 = ((x2 >> 3) << 3);
				while (x1 <= x2) {
					if ((unsigned int)c) ORBYTE_FP (dst,mask[x1&7]);
					else				ANDBYTE_FP (dst,~mask[x1&7]);
					x1++;
				}
			}
		} else if(gr_mode == MWROP_XOR) {
			x1 = x1_ini;
			dst = screenbase_table[y&1] + x1 / 8 + y / 2 * BYTESPERLINE;
			if (x1 / 8 == x2 / 8) {
				while(x1 <= x2) {
					if ((unsigned int)c) PUTBYTE_FP(dst,(GETBYTE_FP(dst) ^ mask[x1&7]));
					x1++;
				}
			} else {
				while (x1 % 8) {
					if ((unsigned int)c) PUTBYTE_FP(dst,(GETBYTE_FP(dst) ^ mask[x1&7]));
					x1++;
				}
				if (x1_ini % 8)
				    dst++;

				last = screenbase_table[y&1] + x2 / 8 + y / 2 * BYTESPERLINE;
				while (dst < last) {
					if ((unsigned int)c) PUTBYTE_FP(dst,~GETBYTE_FP(dst));
					dst++;
				}

				x1 = ((x2 >> 3) << 3);
				while (x1 <= x2) {
					if ((unsigned int)c) PUTBYTE_FP(dst,(GETBYTE_FP(dst) ^ mask[x1&7]));
					x1++;
				}
			}
		} else {
			/* slower method, draw pixel by pixel*/
			while(x1 <= x2) {
				if ((unsigned int)c) ORBYTE_FP (screenbase_table[y&1] + x1 / 8 + y / 2 * BYTESPERLINE,mask[x1&7]);
				else			 	ANDBYTE_FP (screenbase_table[y&1] + x1 / 8 + y / 2 * BYTESPERLINE,~mask[x1&7]);
				x1++;
			}
		}
	/*}*/
	DRAWOFF;
}

/* Draw a vertical line from x,y1 to x,y2 not including final point*/
void
cga_drawvertline(PSD psd, MWCOORD x,  MWCOORD y1,  MWCOORD y2, MWPIXELVAL c)
{
	FARADDR dst;
	MWCOORD y = y1;

	assert (x >= 0 && x < psd->xres);
	assert (y1 >= 0 && y1 < psd->yres);
	assert (y2 >= 0 && y2 < psd->yres);
	assert (y2 >= y1);
	assert (c < psd->ncolors);

	DRAWON;
	if(gr_mode == MWROP_XOR) {
		while (y <= y2 /*&& y < psd->yres*/) {
			dst = screenbase_table[y&1] + x / 8 + y / 2 * BYTESPERLINE;
			if ((unsigned int)c) PUTBYTE_FP(dst,(GETBYTE_FP(dst) ^ mask[x&7]));
			y++;
		}
	} else {
		while (y <= y2 /*&& y < psd->yres*/) {
			dst = screenbase_table[y&1] + x / 8 + y / 2 * BYTESPERLINE;
			if ((unsigned int)c) ORBYTE_FP (dst,mask[x&7]);
			else			 	ANDBYTE_FP (dst,~mask[x&7]);
			y++;
		}
	}
	DRAWOFF;
}

/* BIOS mode 6: even and odd scanlines occupy separate 8 KiB banks.
 * A whole-byte vertical copy never overlaps within a scanline. */
static unsigned cga_offset(int x, int y)
{
    return (y & 1 ? 0x2000 : 0) + (y >> 1) * BYTESPERLINE + (x >> 3);
}

static void cga_copyrow(unsigned dst, unsigned src, unsigned bytes)
{
#ifdef __ia16__
    __asm__ volatile (
        "push %%ds\n\tpush %%es\n\tmov %%ax, %%ds\n\tmov %%ax, %%es\n\tcld\n\t"
        "shr $1, %%cx\n\trep movsw\n\tjnc 1f\n\tmovsb\n1:\t"
        "pop %%es\n\tpop %%ds"
        : "+S"(src), "+D"(dst), "+c"(bytes)
        : "a"(0xb800) : "cc", "memory");
#else
    FARADDR d = SCREENBASE0 + dst, s = SCREENBASE0 + src;
    while (bytes--) *d++ = *s++;
#endif
}

DEFINE_applyOpR

/* Never use the planar VGA blitter on a mode-6 destination. The engine
 * has already clipped both rectangles and hidden any intersecting cursor. */
static void cga_blit(PSD dst, MWCOORD dx, MWCOORD dy, MWCOORD w, MWCOORD h,
                     PSD src, MWCOORD sx, MWCOORD sy, int op)
{
    int y, x, ystep, xstep, j, i, oldmode;
    if (w <= 0 || h <= 0 || op == MWROP_NOOP)
        return;
    ystep = (dst == src && dy > sy) ? -1 : 1;
    y = ystep < 0 ? h - 1 : 0;
    if (op == MWROP_COPY && dst == src && dx == sx && !((dx | w) & 7)) {
        if (dy == sy) return;
        DRAWON;
        for (j = 0; j < h; ++j, y += ystep)
            cga_copyrow(cga_offset(dx, dy+y), cga_offset(sx, sy+y), w >> 3);
        DRAWOFF;
        return;
    }
    /* Unaligned copies, horizontal overlap and non-COPY raster ops.
     * Read the source through its own device (including pixmaps). */
    xstep = (dst == src && dy == sy && dx > sx) ? -1 : 1;
    oldmode = gr_mode;
    gr_mode = MWROP_COPY;
    for (j = 0; j < h; ++j, y += ystep) {
        x = xstep < 0 ? w - 1 : 0;
        for (i = 0; i < w; ++i, x += xstep) {
            MWPIXELVAL c = src->ReadPixel(src, sx+x, sy+y);
            if (op == MWROP_SRCTRANSCOPY && (int32_t)c == src->transcolor) continue;
            c = !!c;  /* emulated color indices map to black/nonblack */
            if (op != MWROP_COPY && op != MWROP_SRCTRANSCOPY)
                c = applyOpR(op, c, cga_readpixel(dst, dx+x, dy+y)) & 1;
            cga_drawpixel(dst, dx+x, dy+y, c);
        }
    }
    gr_mode = oldmode;
}

static SUBDRIVER cgaplan4_none = {
    cga_drawpixel,
    cga_readpixel,
    cga_drawhorzline,
    cga_drawvertline,
    gen_fillrect,
    cga_blit,
    NULL,       /* FrameBlit*/
    NULL,       /* FrameStretchBlit*/
    0, //linear4_convblit_copy_mask_mono_byte_msb,
    NULL,       /* BlitCopyMaskMonoByteLSB*/
    NULL,       /* BlitCopyMaskMonoWordMSB*/
    NULL,       /* BlitBlendMaskAlphaByte*/
    NULL,       /* BlitCopyRGBA8888*/
    NULL,       /* BlitSrcOverRGBA8888*/
    NULL        /* BlitCopyRGB888*/

};

PSUBDRIVER cgaplan4[4] = {
    &cgaplan4_none,
#if MW_FEATURE_PORTRAIT
    &fbportrait_left, &fbportrait_right, &fbportrait_down
#endif
};
