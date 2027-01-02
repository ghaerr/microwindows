/*
 * 16 color 4 planes EGA/VGA Planar Video Driver for ELKS
 * Portable C version
 *
 * Based on BOGL - Ben's Own Graphics Library.
 *   Written by Ben Pfaff <pfaffben@debian.org>.
 *	 BOGL is licensed under the terms of the GNU General Public License
 *
 * Copyright (c) 1999, 2000 Greg Haerr <greg@censoft.com>
 *
 * In this driver, psd->pitch is line byte length, not line pixel length
 */

/*#define NDEBUG*/
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "device.h"
#include "vgaplan4.h"
#include "fb.h"
#include "genmem.h"

#if MSDOS | ELKS | RTEMS
/* assumptions for speed: NOTE: psd->addr is ignored in these routines*/
#define SCREENBASE 		EGA_BASE
#define BYTESPERLINE		80
#else
/* run on top of framebuffer*/
#define SCREENBASE 		((char *)psd->addr)
#define BYTESPERLINE		(psd->pitch)
#endif

/* Values for the data rotate register to implement drawing modes. */
static unsigned char mode_table[MWROP_MAX + 1] = {
  0x00, 0x18, 0x10, 0x08,	/* COPY, XOR, AND, OR implemented*/
  0x00, 0x00, 0x00, 0x00,	/* no VGA HW for other modes*/
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
};

/* precalculated mask bits*/
static unsigned char mask[8] = {
	0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01
};

/* Init VGA controller, calc linelen and mmap size, return 0 on fail*/
int
vga_init(PSD psd)
{
	psd->pitch = BYTESPERLINE;
#if ELKS | MSDOS | RTEMS | _MINIX
	psd->addr = 0;			/* addr, size unused in driver */
	psd->size = 0;
#else
	/* fill in screendevice struct if not framebuffer driver*/
	psd->addr = SCREENBASE;		/* long ptr -> short on 16bit sys*/
	psd->size = 0x10000;
#endif
	/* framebuffer mmap size*/
	/* Set up some default values for the VGA Graphics Registers. */
	set_enable_sr (0x0f);
	set_op (0);
	set_mode (0);
	return 1;
}

/* draw a pixel at x,y of color c*/
static void
vga_drawpixel(PSD psd, MWCOORD x, MWCOORD y, MWPIXELVAL c)
{
	assert (x >= 0 && x < psd->xres);
	assert (y >= 0 && y < psd->yres);
	assert (c < psd->ncolors);
  
	DRAWON;
	set_op(mode_table[gr_mode]);
	set_color ((int)c);
	select_and_set_mask (mask[x&7]);
	RMW_FP ((FARADDR)SCREENBASE + (y<<6) + (y<<4) + (x>>3)); /* y*80 + x / 8 */
	DRAWOFF;
}

/* Return 4-bit pixel value at x,y*/
static MWPIXELVAL
vga_readpixel(PSD psd, MWCOORD x, MWCOORD y)
{
	FARADDR		src;
	int		plane;
	MWPIXELVAL	c = 0;
	
	assert (x >= 0 && x < psd->xres);
	assert (y >= 0 && y < psd->yres);
  
	DRAWON;
	src = (unsigned char FAR *)(SCREENBASE + (y<<6) + (y<<4) + (x>>3));
	for(plane=0; plane<4; ++plane) {
		set_read_plane(plane);
		if(GETBYTE_FP(src) & mask[x&7])
			c |= 1 << plane;
	}
	DRAWOFF;
	return c;
}

/* In VGA write mode 0, enabled Set/Reset and a full bit mask replace
 * every bit in all selected planes in COPY mode. No latch read is needed.
 * Keep byte writes for 8-bit EGA/VGA adapters and preserve ES. */
static void
vga_copybytes(FARADDR dst, unsigned count)
{
    unsigned offset = (unsigned)(unsigned long)dst;
    unsigned segment = (unsigned)((unsigned long)dst >> 16);
    __asm__ volatile (
        "push %%es\n\tmov %%dx, %%es\n\tcld\n\trep stosb\n\tpop %%es"
        : "+D"(offset), "+c"(count)
        : "a"(0), "d"(segment) : "cc", "memory");
}

/* The caller has selected the color, COPY op and a visible scanline.
 * Only partial first/last bytes require a latch read before writing. */
static void
vga_copyspan(FARADDR dst, MWCOORD x1, MWCOORD x2)
{
    unsigned count = (x2 >> 3) - (x1 >> 3) + 1;
    unsigned char left = 0xff >> (x1 & 7);
    unsigned char right = (unsigned char)(0xff << (7 - (x2 & 7)));

    if (count == 1) {
        select_and_set_mask(left & right);
        RMW_FP(dst);
        return;
    }
    if (left != 0xff) {
        select_and_set_mask(left);
        RMW_FP(dst);
        ++dst;
        --count;
    }
    if (right != 0xff)
        --count;
    if (count) {
        select_and_set_mask(0xff);
        vga_copybytes(dst, count);
        dst += count;
    }
    if (right != 0xff) {
        select_and_set_mask(right);
        RMW_FP(dst);
    }
}

/* Draw horizontal line from x1,y to x2,y including final point*/
static void
vga_drawhorzline(PSD psd, MWCOORD x1, MWCOORD x2, MWCOORD y, MWPIXELVAL c)
{
	FARADDR dst;
	MWCOORD i;

	assert (x1 >= 0 && x1 < psd->xres);
	assert (x2 >= 0 && x2 < psd->xres);
	assert (x2 >= x1);
	assert (y >= 0 && y < psd->yres);
	assert (c < psd->ncolors);

	DRAWON;
	set_color ((int)c);
	set_op(mode_table[gr_mode]);
	/*
	* The following fast drawhline code is buggy for XOR drawing,
	* for some reason.  So, we use the equivalent slower drawpixel
	* method when not drawing MWROP_COPY.
	*/
	dst = (unsigned char FAR *)(SCREENBASE + (y<<6) + (y<<4) + (x1>>3));
	if(gr_mode == MWROP_COPY) {
		if ((x1>>3) == (x2>>3)) {
			select_and_set_mask ((0xff >> (x1 & 7)) & (0xff << (7 - (x2 & 7))));
			RMW_FP (dst);
		} else {
			select_and_set_mask (0xff >> (x1 & 7));
			RMW_FP (dst++);

			set_mask (0xff);
			for (i = (x2 - (x1&~7)) >> 3; i > 1; i--)   /* while x1+1 < x2 */
				RMW_FP(dst++);

			set_mask (0xff << (7 - (x2 & 7)));
			RMW_FP (dst);
		}
	} else {
		/* slower method, draw pixel by pixel*/
		select_mask ();
		while(x1 <= x2) {
			set_mask (mask[x1&7]);
			RMW_FP (dst);
			if (!(++x1 & 7))
				dst++;
		}
	}
	DRAWOFF;
}

/* Draw a vertical line from x,y1 to x,y2 including final point*/
static void
vga_drawvertline(PSD psd, MWCOORD x, MWCOORD y1, MWCOORD y2, MWPIXELVAL c)
{
	FARADDR dst;

	assert (x >= 0 && x < psd->xres);
	assert (y1 >= 0 && y1 < psd->yres);
	assert (y2 >= 0 && y2 < psd->yres);
	assert (y2 >= y1);
	assert (c < psd->ncolors);

	DRAWON;
	set_op(mode_table[gr_mode]);
	set_color ((int)c);
	select_and_set_mask (mask[x&7]);
	dst = (unsigned char FAR *)(SCREENBASE + (y1<<6) + (y1<<4) + (x>>3));
	while (y1++ <= y2) {
		RMW_FP (dst);
		dst += BYTESPERLINE;
	}
	DRAWOFF;
}

/* GdFillRect passes wholly visible rectangles here. Partially clipped
 * rectangles still take the normal line/clip path. Non-COPY ROPs and
 * non-standard surfaces retain the generic rectangle implementation. */
static void
vga_fillrect(PSD psd, MWCOORD x1, MWCOORD y1, MWCOORD x2, MWCOORD y2, MWPIXELVAL c)
{
    FARADDR dst;
    if (gr_mode != MWROP_COPY || !(psd->flags & PSF_SCREEN) ||
        psd->portrait || psd->Update) {
        gen_fillrect(psd, x1, y1, x2, y2, c);
        return;
    }
    DRAWON;
    set_color((int)c);
    set_op(0);
    dst = (FARADDR)SCREENBASE + (unsigned)y1 * BYTESPERLINE + (x1 >> 3);
    while (y1++ <= y2) {
        vga_copyspan(dst, x1, x2);
        dst += BYTESPERLINE;
    }
    DRAWOFF;
}

/* Copy a clipped mono word-MSB mask, combining up to eight foreground
 * pixels into each VGA byte write.  The source may start inside a word. */
static void
vga_BlitCopyMaskMonoWordMSB(PSD psd, PMWBLITPARMS gc)
{
	const unsigned char *row;
	FARADDR addr;
	MWCOORD y;

	if (gc->width <= 0 || gc->height <= 0)
		return;

	row = (const unsigned char *)gc->data + (unsigned)gc->srcy * gc->src_pitch;
	addr = (FARADDR)SCREENBASE + (unsigned)gc->dsty * BYTESPERLINE + (gc->dstx >> 3);

	if (gc->usebg)
		psd->FillRect(psd, gc->dstx, gc->dsty,
			gc->dstx + gc->width - 1, gc->dsty + gc->height - 1,
			gc->bg_pixelval);

	DRAWON;
	set_op(0);
	set_color(gc->fg_pixelval);
	select_mask();
	for (y = 0; y < gc->height; ++y, row += gc->src_pitch, addr += BYTESPERLINE) {
		const MWIMAGEBITS *words = (const MWIMAGEBITS *)row;
		FARADDR dst = addr;
		unsigned sx = gc->srcx;
		unsigned left = gc->width;
		unsigned lane = gc->dstx & 7;

		while (left) {
			unsigned take = 8 - lane;
			unsigned shift = sx & 15;
			unsigned bits, maskbits;

			if (take > left)
				take = left;

			/* Align the next source bits at the high end of a word.
			 * Read the next word only if this group crosses the boundary. */
			bits = ((unsigned)words[sx >> 4] << shift) & 0xffffu;
			if (shift + take > 16)
				bits |= (unsigned)words[(sx >> 4) + 1] >> (16 - shift);

			/* Place the source bits in the destination byte, masking
			 * both clipped edges. Zero bits leave the byte untouched. */
			maskbits = (bits >> (8 + lane)) &
				(0xffu >> lane) & (0xffu << (8 - lane - take));
			if (maskbits) {
				set_mask(maskbits);
				RMW_FP(dst);
			}
			sx += take;
			left -= take;
			lane = 0;
			++dst;
		}
	}
	DRAWOFF;
}

static SUBDRIVER vgaplan4_none = {
	vga_drawpixel,
	vga_readpixel,
	vga_drawhorzline,
	vga_drawvertline,
    vga_fillrect,
	vga_blit,
	NULL,       /* FrameBlit*/
	NULL,       /* FrameStretchBlit*/
	0, //linear4_convblit_copy_mask_mono_byte_msb,
	NULL,       /* BlitCopyMaskMonoByteLSB*/
	vga_BlitCopyMaskMonoWordMSB,
	NULL,       /* BlitBlendMaskAlphaByte*/
	NULL,       /* BlitCopyRGBA8888*/
	NULL,       /* BlitSrcOverRGBA8888*/
	NULL        /* BlitCopyRGB888*/

};

PSUBDRIVER vgaplan4[4] = {
	&vgaplan4_none,
#if MW_FEATURE_PORTRAIT
	&fbportrait_left, &fbportrait_right, &fbportrait_down
#endif
};

#if USE_VGA_XOR_CURSOR
/*
 * Special code for fast hardware VGA XOR cursor drawing only
 */
#define SCREENWIDTH     640

/* draw 8 bits horizontally using XOR and one or two memory writes w/clipping */
static void drawbits(int x, int y, unsigned char bits)
{
    FARADDR dst;
    set_op(0x18);
    set_color(15);
	dst = (unsigned char FAR *)(SCREENBASE + (y<<6) + (y<<4) + (x>>3)); /* y*80 + x/8 */
    if (x < SCREENWIDTH) {
        select_and_set_mask(bits >> (x & 7));
        RMW_FP(dst);
    }
    if (x < SCREENWIDTH-8) {
        select_and_set_mask(bits << (8 - (x & 7)));
        RMW_FP(dst+1);
    }
    set_op(0);
}

/* fast cursor draw for EGA/VGA hardware */
void vga_drawcursor(int x, int y, int height, unsigned short *mask)
{
    for (int i=0; i<height; i++) {
        unsigned int bits = *mask++;
        if (bits >> 8)
            drawbits(x, y, bits >> 8);
        if (bits & 0xff)
            drawbits(x+8, y, bits);
        y++;
    }
}
#endif
