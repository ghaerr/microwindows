#include "nxlib.h"

Window
XCreateSimpleWindow(Display * dpy, Window parent, int x, int y,
	unsigned int width, unsigned int height,
	unsigned int borderWidth, unsigned long border,
	unsigned long background)
{
	Window wid;

	if (parent == 0)
		parent = GR_ROOT_WINDOW_ID;

	wid = GrNewWindow(parent, x < 0? 0: x, y < 0? 0: y, width, height,
		borderWidth, _nxColorvalFromPixelval(dpy, background),
		_nxColorvalFromPixelval(dpy, border));

	/* negative positions are explicit in X11, see XCreateWindow*/
	if (wid && (x < 0 || y < 0))
		GrMoveWindow(wid, x, y);
	return wid;
}
