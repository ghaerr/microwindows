/* Standalone stock Nano-X monochrome word-mask and text witness. */
#include <nano-X.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#define WW 624
#define HH 330
#define BW 37
#define BH 19
static GR_BITMAP mask[BH*3];
static char words[]="VGA mono word-mask text 012345 ABC xyz";
static GR_WINDOW_ID w;
static GR_GC_ID gc;
static GR_SCREEN_INFO si;

static unsigned long msec(void)
{
    struct timeval tv;
    gettimeofday(&tv,0);
    return (unsigned long)tv.tv_sec*1000UL+(unsigned long)tv.tv_usec/1000UL;
}
static void syncdraw(void){GrGetScreenInfo(&si);}
static void colors(GR_COLOR fg,GR_COLOR bg,int usebg)
{
    GrSetGCForeground(gc,fg);GrSetGCBackground(gc,bg);GrSetGCUseBackground(gc,usebg);
}
static void backdrop(void)
{
    int y;
    GrSetGCMode(gc,GR_MODE_COPY);
    GrSetGCForeground(gc,GR_RGB(0,0,170));GrFillRect(w,gc,0,0,WW,HH);
    for(y=0;y<HH;y+=24){
        GrSetGCForeground(gc,GR_RGB(0,170,0));GrFillRect(w,gc,0,y,WW,8);
    }
}
static void marker(unsigned phase,unsigned long elapsed)
{
    GR_EVENT ev;
    syncdraw();
    printf("WORD_PHASE %u elapsed_ms=%lu\n",phase,elapsed);fflush(stdout);
    do {GrGetNextEvent(&ev);} while(ev.type!=GR_EVENT_TYPE_KEY_DOWN);
}
static void final_masks(void)
{
    int i,j;
    backdrop();
    for(j=0;j<2;j++){
        colors(GR_RGB(255,255,85),GR_RGB(170,0,0),j==0);
        for(i=0;i<17;i++){
            GrBitmap(w,gc,16+i*31+(i&7),20+j*46,BW,BH,mask);
            GrBitmap(w,gc,16+i*31+(i&7),40+j*46,17,BH,mask);
        }
        /* Left/top/right/bottom clipping, clipped source pitches/words. */
        GrBitmap(w,gc,-17,140+j*30,BW,BH,mask);
        GrBitmap(w,gc,-7,165+j*30,BW,BH,mask);
        GrBitmap(w,gc,WW-14,140+j*30,BW,BH,mask);
        GrBitmap(w,gc,180+j*60,-9,BW,BH,mask);
        GrBitmap(w,gc,180+j*60,HH-9,BW,BH,mask);
    }
    /* Cursor over a mask, then move it clear; ordinary drawing after mask
     * proves that subsequent primitive register setup and pixels survive. */
    GrMoveCursor(212,246);
    colors(GR_RGB(255,255,255),GR_RGB(170,0,170),1);
    GrBitmap(w,gc,195,225,BW,BH,mask);
    GrMoveCursor(635,340);
    GrSetGCForeground(gc,GR_RGB(85,255,255));GrLine(w,gc,5,278,610,315);
    GrFillRect(w,gc,50,290,50,17);GrPoint(w,gc,19,310);
}
int main(void)
{
    GR_EVENT ev;
    unsigned i,j;
    GR_FONT_ID font[2];
    unsigned long start,elapsed;
    for(i=0;i<BH;i++){
        mask[i*3]=(GR_BITMAP)(i&1?0xaaa5u:0x2969u);
        mask[i*3+1]=(GR_BITMAP)(i%3?0xf1c3u:0x0180u);
        mask[i*3+2]=(GR_BITMAP)(i%4?0xa800u:0x1000u);
    }
    if(GrOpen()<0)return 1;
    GrGetScreenInfo(&si);
    printf("WORD_SCREEN %d %d colors %lu\n",si.cols,si.rows,(unsigned long)si.ncolors);fflush(stdout);
    if(si.cols!=640||si.rows<350||si.ncolors!=16)return 2;
    w=GrNewWindowEx(GR_WM_PROPS_NODECORATE|GR_WM_PROPS_NOAUTOMOVE,"WORDQA",GR_ROOT_WINDOW_ID,8,8,WW,HH,GR_RGB(0,0,170));
    gc=GrNewGC();
    if(!w||!gc)return 3;
    GrSelectEvents(w,GR_EVENT_MASK_EXPOSURE|GR_EVENT_MASK_KEY_DOWN);
    GrMapWindow(w);
    do{GrGetNextEvent(&ev);}while(ev.type!=GR_EVENT_TYPE_EXPOSURE);
    GrSetFocus(w);GrMoveCursor(635,340);
    backdrop();syncdraw();start=msec();
    for(i=0;i<256;i++){
        colors(GR_RGB(255,255,85),GR_RGB(170,0,0),i&1);
        GrBitmap(w,gc,5+(i&7),30+(i%12)*22,BW,BH,mask);
        GrBitmap(w,gc,90+(i&7),30+(i%12)*22,BW,BH,mask);
    }
    syncdraw();elapsed=msec()-start;
    final_masks();marker(0,elapsed);
    font[0]=GrCreateFont(GR_FONT_SYSTEM_VAR,0,NULL);
    font[1]=GrCreateFont(GR_FONT_SYSTEM_FIXED,0,NULL);
    if(!font[0]||!font[1])return 4;
    for(j=0;j<2;j++){
        /* Both visible opaque and transparent core-font strings. */
        backdrop();colors(GR_RGB(255,255,255),GR_RGB(0,0,170),j==0);
        syncdraw();start=msec();
        for(i=0;i<512;i++){
            if(!(i&15))GrSetGCFont(gc,font[(i>>4)&1]);
            GrText(w,gc,5+(i&7),10+(i%16)*18,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);
        }
        syncdraw();elapsed=msec()-start;
        backdrop();colors(GR_RGB(255,255,255),GR_RGB(170,0,0),j==0);
        for(i=0;i<10;i++){
            GrSetGCFont(gc,font[i&1]);
            GrText(w,gc,3+i,5+i*26,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);
        }
        marker(1+j,elapsed);
    }
    /* Clipped strings, both background states and font widths. */
    backdrop();syncdraw();start=msec();
    for(i=0;i<256;i++){
        GrSetGCFont(gc,font[i&1]);
        colors(GR_RGB(255,255,255),GR_RGB(170,0,0),(i>>1)&1);
        GrText(w,gc,-7-(i&7),5+(i%12)*24,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);
        GrText(w,gc,WW-45-(i&7),5+(i%12)*24,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);
    }
    syncdraw();elapsed=msec()-start;
    backdrop();
    for(j=0;j<2;j++){
        GrSetGCFont(gc,font[j]);
        for(i=0;i<2;i++){
            colors(GR_RGB(255,255,255),GR_RGB(170,0,0),i);
            GrText(w,gc,-7,30+j*100+i*20,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);
            GrText(w,gc,WW-45,30+j*100+i*20,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);
            GrText(w,gc,100+i*200,i?HH-5:-7,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);
        }
    }
    GrMoveCursor(30,37);GrText(w,gc,-7,30,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);GrMoveCursor(635,340);
    marker(3,elapsed);
    backdrop();
    /* Native XOR fallback, both background states and clipped edges. */
    GrSetGCMode(gc,GR_MODE_XOR);
    for(j=0;j<2;j++){
        colors(GR_RGB(255,85,255),GR_RGB(0,170,170),j);
        for(i=0;i<8;i++){
            GrBitmap(w,gc,12+i*65+(i&7),30+j*60,BW,BH,mask);
            GrBitmap(w,gc,12+i*65+(i&7),70+j*60,BW,BH,mask);
            GrBitmap(w,gc,12+i*65+(i&7),70+j*60,BW,BH,mask);
        }
        GrBitmap(w,gc,-9,200+j*25,BW,BH,mask);
    }
    /* XOR text, clipped and visible; checks generic route. */
    for(j=0;j<2;j++){
        GrSetGCFont(gc,font[j]);
        colors(GR_RGB(255,255,255),GR_RGB(0,170,170),j);
        GrText(w,gc,90,180+j*19,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);
        GrText(w,gc,-7,230+j*19,words,sizeof(words)-1,GR_TFASCII|GR_TFTOP);
    }
    GrSetGCMode(gc,GR_MODE_COPY);
    colors(GR_RGB(255,255,85),GR_RGB(0,0,0),1);
    GrBitmap(w,gc,13,260,BW,BH,mask);
    GrSetGCForeground(gc,GR_RGB(85,255,255));GrLine(w,gc,4,300,615,320);
    GrMoveCursor(32,271);GrBitmap(w,gc,13,260,BW,BH,mask);
    GrMoveCursor(635,340);
    marker(4,0);
    GrDestroyFont(font[0]);GrDestroyFont(font[1]);
    GrDestroyGC(gc);GrDestroyWindow(w);GrClose();
    return 0;
}
