#include <stdint.h>
#include "src/drivers/mou_ser.c"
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
    mouse_fd=fd[0]; parse=ParseMS; max_bytes=1;
    left=MS_LEFT_BUTTON; right=MS_RIGHT_BUTTON; middle=MS_MIDDLE_BUTTON; wheel_mode=1;
#define SEND(bytes) assert(write(fd[1],bytes,sizeof(bytes)-1)==sizeof(bytes)-1)
    SEND("\x40"); nodata();
    SEND("\x00\x00"); event(0,0,0); nodata();
    SEND("\x0f"); event(0,0,MWBUTTON_SCROLLUP); event(0,0,0); nodata();
    SEND("\x61\x02\x04\x12");
    event(66,4,MWBUTTON_L);
    event(0,0,MWBUTTON_L|MWBUTTON_M|MWBUTTON_SCROLLDN);
    event(0,0,MWBUTTON_L|MWBUTTON_M|MWBUTTON_SCROLLDN);
    event(0,0,MWBUTTON_L|MWBUTTON_M);
    SEND("\x40\x00\x00\x40\x01\x04\x00");
    event(0,0,MWBUTTON_M); event(1,4,MWBUTTON_M); event(0,0,0); nodata();
    SEND("\x61\x05\x40\x01\x02\x01");
    event(1,2,0); event(0,0,MWBUTTON_SCROLLDN); event(0,0,0); nodata();
    wheel_mode=0; middle=0; max_bytes=3;
    SEND("\x60\x02\x00\x40\x01\x00"); event(2,0,MWBUTTON_L); event(1,0,0); nodata();
    puts("Serial wheel stream: split packets, movement, held buttons, multiple detents, resync and legacy mode passed");
    return 0;
}
