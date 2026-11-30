#include <stdint.h>
#include <sys/ioctl.h>
#include "../src/drivers/mou_ser.c"
#undef NDEBUG
#include <assert.h>
int GdError(const char *fmt, ...) { (void)fmt; return 0; }

static void event(int x, int y, int mask)
{
    MWCOORD dx,dy,dz;
    int b;
    assert(MOU_Read(&dx,&dy,&dz,&b) == MOUSE_RELPOS);
    assert(dx==x && dy==y && dz==0 && b==mask);
}
static void nodata(void)
{
    MWCOORD x,y,z;
    int b;
    assert(MOU_Read(&x,&y,&z,&b) == MOUSE_NODATA);
}
int main(void)
{
    int fd[2];
    assert(pipe(fd)==0);
    assert(fcntl(fd[0],F_SETFL,O_NONBLOCK)==0);
    mouse_fd=fd[0]; parse=ParseMS; max_bytes=MS_MAX_BYTES;
    left=MS_LEFT_BUTTON; right=MS_RIGHT_BUTTON; middle=MS_MIDDLE_BUTTON;
#define SEND(bytes) assert(write(fd[1],bytes,sizeof(bytes)-1)==sizeof(bytes)-1)
    SEND("\x40"); nodata();
    SEND("\x00\x00"); event(0,0,0); nodata();
    assert(max_bytes == MS_MAX_BYTES);
    SEND("\x0f"); event(0,0,MWBUTTON_SCROLLUP); assert(max_bytes == 1); event(0,0,0); nodata();
    SEND("\x61\x02\x04\x12");
    event(66,4,MWBUTTON_L);
    event(0,0,MWBUTTON_L|MWBUTTON_M|MWBUTTON_SCROLLDN);
    event(0,0,MWBUTTON_L|MWBUTTON_M|MWBUTTON_SCROLLDN);
    event(0,0,MWBUTTON_L|MWBUTTON_M);
    SEND("\x40\x00\x00\x40\x01\x04\x00");
    event(0,0,MWBUTTON_M); event(1,4,MWBUTTON_M); event(0,0,0); nodata();
    SEND("\x61\x05\x40\x01\x02\x01");
    event(1,2,0); event(0,0,MWBUTTON_SCROLLDN); event(0,0,0); nodata();
    max_bytes=MS_MAX_BYTES;
    SEND("\x60\x02\x00\x40\x01\x00"); event(2,0,MWBUTTON_L);
    int queued;
    assert(ioctl(fd[0], FIONREAD, &queued) == 0 && queued == 3);
    event(1,0,0); nodata();
    SEND("\x40\x01\x02"); event(1,2,0); nodata();
    SEND("\x60\x02\x03"); event(2,3,MWBUTTON_L); nodata();
    SEND("\x40\x00\x00"); event(0,0,0); nodata();
    SEND("\x20"); nodata(); assert(max_bytes == MS_MAX_BYTES);
    SEND("\x40\x00\x00\x0f");
    event(0,0,0); event(0,0,MWBUTTON_SCROLLUP); event(0,0,0); nodata();
    SEND("\x40\x00\x00\x01");
    event(0,0,0); event(0,0,MWBUTTON_SCROLLDN); event(0,0,0); nodata();
    SEND("\x61\x05\x40\x01\x02\x00");
    event(1,2,0); event(0,0,0); nodata();
    /* Every legal 3-byte Microsoft packet must still produce only its
     * original movement and two buttons, even in passive wheel mode.
     * Vary both delivery boundaries and delays between ordinary packets. */
    max_bytes=MS_MAX_BYTES;
    for (int mask = 0; mask < 4; ++mask)
        for (int x = -128; x < 128; ++x)
            for (int y = -128; y < 128; ++y) {
                uint8_t xx = (uint8_t)x, yy = (uint8_t)y;
                uint8_t packet[3] = {
                    0x40 | (mask << 4) | ((xx >> 6) & 3) | ((yy >> 4) & 12),
                    xx & 63, yy & 63
                };
                int expected = (mask & 2 ? MWBUTTON_L : 0) |
                               (mask & 1 ? MWBUTTON_R : 0);
                int split = (xx + yy) % 3;
                if (split) {
                    assert(write(fd[1], packet, split) == split);
                    nodata();
                }
                assert(write(fd[1], packet + split, 3 - split) == 3 - split);
                event(x, y, expected);
                if ((xx ^ yy) & 1)
                    nodata();
            }
    nodata();
    assert(max_bytes == MS_MAX_BYTES);
    puts("Serial wheel stream: split packets, movement, held buttons, multiple detents, resync and legacy mode passed");
    return 0;
}
