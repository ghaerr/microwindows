#include <stdio.h>
#include <string.h>
#include "nxlib.h"

static XIOErrorHandler _ioerrorfunc = 0;
static XErrorHandler _errorfunc = 0;

void
_nxIOErrorHandler(GR_EVENT * event)
{
	/* Fixme:  Determine and send the display value here */
	DPRINTF("XIOErrorHandler called\n");
	if (_ioerrorfunc)
		_ioerrorfunc(0);

	/* Fixme:  Do some default stuff here? */
}

XIOErrorHandler
XSetIOErrorHandler(XIOErrorHandler handle)
{
	XIOErrorHandler prev = _ioerrorfunc;

	GrSetErrorHandler(_nxIOErrorHandler);
	_ioerrorfunc = handle;
	return prev;
}

/* the display for error events (NX11 has one connection)*/
Display *_nxErrorDisplay;

/* X error code for a Nano-X one*/
static int
x_error_code(int code)
{
	switch (code) {
	case GR_ERROR_BAD_WINDOW_ID:
		return BadWindow;
	case GR_ERROR_BAD_GC_ID:
		return BadGC;
	case GR_ERROR_MALLOC_FAILED:
		return BadAlloc;
	case GR_ERROR_BAD_CURSOR_SIZE:
	case GR_ERROR_BAD_WINDOW_SIZE:
	case GR_ERROR_BAD_DRAWING_MODE:
	case GR_ERROR_BAD_LINE_ATTRIBUTE:
	case GR_ERROR_BAD_FILL_MODE:
	case GR_ERROR_BAD_REGION_ID:
		return BadValue;
	case GR_ERROR_INPUT_ONLY_WINDOW:
	case GR_ERROR_ILLEGAL_ON_ROOT_WINDOW:
	case GR_ERROR_UNMAPPED_FOCUS_WINDOW:
		return BadMatch;
	}
	return BadImplementation;
}

/* report a Nano-X error to the X error handler, as an XErrorEvent*/
void
_nxErrorHandler(GR_EVENT * event)
{
	XErrorEvent e;

	DPRINTF("XErrorHandler called: %s error %d, id %lu\n",
		event->error.name, event->error.code, (unsigned long)event->error.id);
	if (!_errorfunc)
		return;
	memset(&e, 0, sizeof(e));
	e.type = 0;		/* X_Error*/
	e.display = _nxErrorDisplay;
	e.resourceid = event->error.id;
	e.error_code = x_error_code(event->error.code);
	_errorfunc(_nxErrorDisplay, &e);
}

static const char *const error_names[] = {
	"Success", "BadRequest", "BadValue", "BadWindow", "BadPixmap",
	"BadAtom", "BadCursor", "BadFont", "BadMatch", "BadDrawable",
	"BadAccess", "BadAlloc", "BadColor", "BadGC", "BadIDChoice",
	"BadName", "BadLength", "BadImplementation"
};

int
XGetErrorText(Display *display, int code, char *buffer, int length)
{
	if (length <= 0)
		return 0;
	if (code >= 0 && code < (int)(sizeof(error_names) / sizeof(error_names[0])))
		snprintf(buffer, length, "%s", error_names[code]);
	else
		snprintf(buffer, length, "%d", code);
	return 0;
}

/* there is no error database: return the default*/
int
XGetErrorDatabaseText(Display *display, _Xconst char *name,
	_Xconst char *message, _Xconst char *default_string, char *buffer,
	int length)
{
	if (length > 0)
		snprintf(buffer, length, "%s", default_string? default_string: "");
	return 0;
}

XErrorHandler
XSetErrorHandler(XErrorHandler handle)
{
	XErrorHandler prev = _errorfunc;

	GrSetErrorHandler(_nxErrorHandler);
	_errorfunc = handle;
	return prev;
}