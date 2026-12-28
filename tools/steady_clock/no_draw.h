#ifndef OPENBC_NO_DRAW_H
#define OPENBC_NO_DRAW_H

#include <windows.h>
#include <ddraw.h>

/* Does what OPENBC_NO_DRAW and OPENBC_FRAME_LOG ask; see no_draw.c.
 * Returns FALSE when that cannot be done. */
BOOL use_no_draw(void);

/* Between no_draw.c and the stand-in, no_draw_device.c */
void no_draw_picture(void);
HRESULT WINAPI stand_in_create(GUID *driver, void **out, REFIID iid, IUnknown *outer);
BOOL WINAPI stand_in_enumerate(LPDDENUMCALLBACKA each, void *context);

#endif
