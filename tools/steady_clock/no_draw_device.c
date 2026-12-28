/* The DirectDraw and Direct3D 7 that draw nothing. Surfaces and vertex buffers
 * are ordinary memory, taken only when the game asks to write into them; every
 * other call succeeds and does nothing. See no_draw.c. */
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#include <stdlib.h>
#include <string.h>

#include "no_draw.h"

#define SCREEN_WIDTH 1920
#define SCREEN_HEIGHT 1080
#define MEMORY_BYTES (256u * 1024 * 1024)      /* what the card claims to have */
#define MAX_ATTACHED 4

typedef struct surface {
    IDirectDrawSurface7 i;
    LONG refs;
    DDSURFACEDESC2 desc;
    void *memory;
    struct surface *attached[MAX_ATTACHED];
    IDirectDrawClipper *clipper;
    HDC dc;
    HBITMAP bitmap;
    DWORD priority, lod;
} surface;

typedef struct {
    IDirect3DVertexBuffer7 i;
    LONG refs;
    D3DVERTEXBUFFERDESC desc;
    void *memory;
    DWORD size;
} buffer;

typedef struct {
    IDirect3DDevice7 i;
    LONG refs;
    IDirectDrawSurface7 *target;
    D3DVIEWPORT7 viewport;
    D3DMATERIAL7 material;
    D3DMATRIX transforms[8];
    DWORD states[256];
    DWORD stages[8][32];
} device;

typedef struct {
    IDirectDrawClipper i;
    LONG refs;
    HWND window;
} clipper;

static IDirectDraw7 g_draw;
static IDirect3D7 g_direct3d;
static const IDirectDrawSurface7Vtbl surface_methods;
static const IDirect3DVertexBuffer7Vtbl buffer_methods;
static const IDirect3DDevice7Vtbl device_methods;
static const IDirectDrawClipperVtbl clipper_methods;

/* ---------- pixel formats ---------- */

static DDPIXELFORMAT colours(DWORD bits, DWORD red, DWORD green, DWORD blue, DWORD alpha)
{
    DDPIXELFORMAT f;
    memset(&f, 0, sizeof(f));
    f.dwSize = sizeof(f);
    f.dwFlags = DDPF_RGB | (alpha ? DDPF_ALPHAPIXELS : 0);
    f.dwRGBBitCount = bits;
    f.dwRBitMask = red;
    f.dwGBitMask = green;
    f.dwBBitMask = blue;
    f.dwRGBAlphaBitMask = alpha;
    return f;
}

static DDPIXELFORMAT screen_format(DWORD bits)
{
    return bits == 16 ? colours(16, 0xF800, 0x07E0, 0x001F, 0)
                      : colours(32, 0xFF0000, 0x00FF00, 0x0000FF, 0);
}

static DDPIXELFORMAT packed(DWORD fourcc)
{
    DDPIXELFORMAT f;
    memset(&f, 0, sizeof(f));
    f.dwSize = sizeof(f);
    f.dwFlags = DDPF_FOURCC;
    f.dwFourCC = fourcc;
    return f;
}

static DDPIXELFORMAT depth(DWORD bits, DWORD stencil)
{
    DDPIXELFORMAT f;
    memset(&f, 0, sizeof(f));
    f.dwSize = sizeof(f);
    f.dwFlags = DDPF_ZBUFFER | (stencil ? DDPF_STENCILBUFFER : 0);
    f.dwZBufferBitDepth = bits;
    f.dwStencilBitDepth = stencil;
    f.dwZBitMask = bits - stencil >= 32 ? 0xFFFFFFFFu : (1u << (bits - stencil)) - 1;
    f.dwStencilBitMask = stencil ? ((1u << stencil) - 1) << (bits - stencil) : 0;
    return f;
}

/* ---------- surfaces ---------- */

static surface *as_surface(IDirectDrawSurface7 *s)
{
    return (surface *)s;
}

static size_t surface_bytes(const DDSURFACEDESC2 *d)
{
    if (d->ddpfPixelFormat.dwFlags & DDPF_FOURCC) {
        size_t block = d->ddpfPixelFormat.dwFourCC == MAKEFOURCC('D', 'X', 'T', '1') ? 8 : 16;
        return (size_t)((d->dwWidth + 3) / 4) * ((d->dwHeight + 3) / 4) * block;
    }
    return (size_t)d->lPitch * d->dwHeight;
}

/* Fill in what the game left to us */
static void measure(DDSURFACEDESC2 *d)
{
    d->dwSize = sizeof(*d);
    d->dwFlags |= DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    if (d->ddpfPixelFormat.dwFlags & DDPF_FOURCC) {
        d->dwFlags |= DDSD_LINEARSIZE;
        d->dwLinearSize = (DWORD)surface_bytes(d);
        return;
    }
    DWORD bits = d->ddpfPixelFormat.dwRGBBitCount;     /* the depth, for a z-buffer */
    d->dwFlags |= DDSD_PITCH;
    d->lPitch = (LONG)(((d->dwWidth * bits + 31) / 32) * 4);
}

static surface *new_surface(const DDSURFACEDESC2 *d)
{
    surface *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->i.lpVtbl = (IDirectDrawSurface7Vtbl *)&surface_methods;
    s->refs = 1;
    s->desc = *d;
    measure(&s->desc);
    return s;
}

static BOOL attach(surface *s, surface *to_it)
{
    for (int i = 0; i < MAX_ATTACHED; i++) {
        if (s->attached[i]) continue;
        s->attached[i] = to_it;
        return TRUE;
    }
    return FALSE;
}

static HRESULT WINAPI surface_query(IDirectDrawSurface7 *s, REFIID iid, void **out)
{
    if (!IsEqualGUID(iid, &IID_IDirectDrawSurface7) && !IsEqualGUID(iid, &IID_IUnknown)) {
        *out = NULL;
        return E_NOINTERFACE;
    }
    as_surface(s)->refs++;
    *out = s;
    return S_OK;
}

static ULONG WINAPI surface_add_ref(IDirectDrawSurface7 *s)
{
    return (ULONG)InterlockedIncrement(&as_surface(s)->refs);
}

static ULONG WINAPI surface_release(IDirectDrawSurface7 *s)
{
    surface *me = as_surface(s);
    LONG left = InterlockedDecrement(&me->refs);
    if (left > 0) return (ULONG)left;
    for (int i = 0; i < MAX_ATTACHED; i++)
        if (me->attached[i]) surface_release(&me->attached[i]->i);
    if (me->clipper) IDirectDrawClipper_Release(me->clipper);
    if (me->dc) DeleteDC(me->dc);
    if (me->bitmap) DeleteObject(me->bitmap);
    free(me->memory);
    free(me);
    return 0;
}

static HRESULT WINAPI surface_add_attached(IDirectDrawSurface7 *s, IDirectDrawSurface7 *other)
{
    if (!attach(as_surface(s), as_surface(other))) return DDERR_CANNOTATTACHSURFACE;
    surface_add_ref(other);
    return DD_OK;
}

static HRESULT WINAPI surface_delete_attached(IDirectDrawSurface7 *s, DWORD flags,
                                              IDirectDrawSurface7 *other)
{
    (void)flags;
    surface *me = as_surface(s);
    for (int i = 0; i < MAX_ATTACHED; i++) {
        if (!me->attached[i] || (other && &me->attached[i]->i != other)) continue;
        surface *gone = me->attached[i];
        me->attached[i] = NULL;
        surface_release(&gone->i);
    }
    return DD_OK;
}

static HRESULT WINAPI surface_attached(IDirectDrawSurface7 *s, DDSCAPS2 *caps,
                                       IDirectDrawSurface7 **out)
{
    surface *me = as_surface(s);
    for (int i = 0; i < MAX_ATTACHED; i++) {
        surface *a = me->attached[i];
        if (!a || (a->desc.ddsCaps.dwCaps & caps->dwCaps) != caps->dwCaps) continue;
        surface_add_ref(&a->i);
        *out = &a->i;
        return DD_OK;
    }
    *out = NULL;
    return DDERR_NOTFOUND;
}

static HRESULT WINAPI surface_attached_each(IDirectDrawSurface7 *s, void *context,
                                            LPDDENUMSURFACESCALLBACK7 each)
{
    surface *me = as_surface(s);
    for (int i = 0; i < MAX_ATTACHED; i++) {
        surface *a = me->attached[i];
        if (!a) continue;
        DDSURFACEDESC2 d = a->desc;
        surface_add_ref(&a->i);
        if (each(&a->i, &d, context) == DDENUMRET_CANCEL) break;
    }
    return DD_OK;
}

static HRESULT WINAPI surface_blt(IDirectDrawSurface7 *s, RECT *to, IDirectDrawSurface7 *from,
                                  RECT *part, DWORD flags, DDBLTFX *fx)
{
    (void)to;
    (void)from;
    (void)part;
    (void)flags;
    (void)fx;
    if (as_surface(s)->desc.ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE) no_draw_picture();
    return DD_OK;
}

static HRESULT WINAPI surface_blt_batch(IDirectDrawSurface7 *s, DDBLTBATCH *batch, DWORD count,
                                        DWORD flags)
{
    (void)s;
    (void)batch;
    (void)count;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI surface_blt_fast(IDirectDrawSurface7 *s, DWORD x, DWORD y,
                                       IDirectDrawSurface7 *from, RECT *part, DWORD how)
{
    (void)s;
    (void)x;
    (void)y;
    (void)from;
    (void)part;
    (void)how;
    return DD_OK;
}

static HRESULT WINAPI surface_flip(IDirectDrawSurface7 *s, IDirectDrawSurface7 *to, DWORD flags)
{
    (void)s;
    (void)to;
    (void)flags;
    no_draw_picture();
    return DD_OK;
}

static HRESULT WINAPI surface_blt_status(IDirectDrawSurface7 *s, DWORD flags)
{
    (void)s;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI surface_caps(IDirectDrawSurface7 *s, DDSCAPS2 *caps)
{
    *caps = as_surface(s)->desc.ddsCaps;
    return DD_OK;
}

static HRESULT WINAPI surface_clipper(IDirectDrawSurface7 *s, IDirectDrawClipper **out)
{
    surface *me = as_surface(s);
    *out = me->clipper;
    if (!me->clipper) return DDERR_NOCLIPPERATTACHED;
    IDirectDrawClipper_AddRef(me->clipper);
    return DD_OK;
}

static HRESULT WINAPI surface_set_clipper(IDirectDrawSurface7 *s, IDirectDrawClipper *c)
{
    surface *me = as_surface(s);
    if (c) IDirectDrawClipper_AddRef(c);
    if (me->clipper) IDirectDrawClipper_Release(me->clipper);
    me->clipper = c;
    return DD_OK;
}

static HRESULT WINAPI surface_colour_key(IDirectDrawSurface7 *s, DWORD which, DDCOLORKEY *key)
{
    (void)s;
    (void)which;
    memset(key, 0, sizeof(*key));
    return DD_OK;
}

static HRESULT WINAPI surface_set_colour_key(IDirectDrawSurface7 *s, DWORD which,
                                             DDCOLORKEY *key)
{
    (void)s;
    (void)which;
    (void)key;
    return DD_OK;
}

static HRESULT WINAPI surface_get_dc(IDirectDrawSurface7 *s, HDC *out)
{
    surface *me = as_surface(s);
    if (!me->dc) {
        me->dc = CreateCompatibleDC(NULL);
        me->bitmap = CreateBitmap((int)me->desc.dwWidth, (int)me->desc.dwHeight, 1, 32, NULL);
        if (me->dc && me->bitmap) SelectObject(me->dc, me->bitmap);
    }
    *out = me->dc;
    return me->dc ? DD_OK : DDERR_OUTOFMEMORY;
}

static HRESULT WINAPI surface_release_dc(IDirectDrawSurface7 *s, HDC dc)
{
    (void)s;
    (void)dc;
    return DD_OK;
}

static HRESULT WINAPI surface_status(IDirectDrawSurface7 *s, DWORD flags)
{
    (void)s;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI surface_overlay_position(IDirectDrawSurface7 *s, LONG *x, LONG *y)
{
    (void)s;
    *x = *y = 0;
    return DD_OK;
}

static HRESULT WINAPI surface_palette(IDirectDrawSurface7 *s, IDirectDrawPalette **out)
{
    (void)s;
    *out = NULL;
    return DDERR_NOPALETTEATTACHED;
}

static HRESULT WINAPI surface_set_palette(IDirectDrawSurface7 *s, IDirectDrawPalette *p)
{
    (void)s;
    (void)p;
    return DD_OK;
}

static HRESULT WINAPI surface_pixel_format(IDirectDrawSurface7 *s, DDPIXELFORMAT *out)
{
    *out = as_surface(s)->desc.ddpfPixelFormat;
    return DD_OK;
}

static HRESULT WINAPI surface_describe(IDirectDrawSurface7 *s, DDSURFACEDESC2 *out)
{
    *out = as_surface(s)->desc;
    return DD_OK;
}

static HRESULT WINAPI surface_initialize(IDirectDrawSurface7 *s, IDirectDraw *dd,
                                         DDSURFACEDESC2 *desc)
{
    (void)s;
    (void)dd;
    (void)desc;
    return DDERR_ALREADYINITIALIZED;
}

static HRESULT WINAPI surface_lock(IDirectDrawSurface7 *s, RECT *part, DDSURFACEDESC2 *out,
                                   DWORD flags, HANDLE event)
{
    (void)flags;
    (void)event;
    surface *me = as_surface(s);
    if (!me->memory) me->memory = calloc(1, surface_bytes(&me->desc) + 16);
    if (!me->memory) return DDERR_OUTOFMEMORY;
    *out = me->desc;
    out->dwFlags |= DDSD_LPSURFACE;
    out->lpSurface = me->memory;
    if (part && !(me->desc.ddpfPixelFormat.dwFlags & DDPF_FOURCC))
        out->lpSurface = (BYTE *)me->memory + (size_t)part->top * (size_t)me->desc.lPitch +
                         (size_t)part->left * (me->desc.ddpfPixelFormat.dwRGBBitCount / 8);
    return DD_OK;
}

static HRESULT WINAPI surface_unlock(IDirectDrawSurface7 *s, RECT *part)
{
    (void)s;
    (void)part;
    return DD_OK;
}

static HRESULT WINAPI surface_plain(IDirectDrawSurface7 *s)
{
    (void)s;
    return DD_OK;       /* IsLost, Restore, ChangeUniquenessValue */
}

static HRESULT WINAPI surface_set_overlay_position(IDirectDrawSurface7 *s, LONG x, LONG y)
{
    (void)s;
    (void)x;
    (void)y;
    return DD_OK;
}

static HRESULT WINAPI surface_overlay(IDirectDrawSurface7 *s, RECT *part,
                                      IDirectDrawSurface7 *over, RECT *to, DWORD flags,
                                      DDOVERLAYFX *fx)
{
    (void)s;
    (void)part;
    (void)over;
    (void)to;
    (void)flags;
    (void)fx;
    return DD_OK;
}

static HRESULT WINAPI surface_overlay_redraw(IDirectDrawSurface7 *s, DWORD flags)
{
    (void)s;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI surface_overlay_order(IDirectDrawSurface7 *s, DWORD flags,
                                            IDirectDrawSurface7 *other)
{
    (void)s;
    (void)flags;
    (void)other;
    return DD_OK;
}

static HRESULT WINAPI surface_interface(IDirectDrawSurface7 *s, void **out)
{
    (void)s;
    *out = &g_draw;
    IDirectDraw7_AddRef(&g_draw);
    return DD_OK;
}

static HRESULT WINAPI surface_page_lock(IDirectDrawSurface7 *s, DWORD flags)
{
    (void)s;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI surface_set_desc(IDirectDrawSurface7 *s, DDSURFACEDESC2 *desc, DWORD flags)
{
    (void)s;
    (void)desc;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI surface_set_private(IDirectDrawSurface7 *s, REFGUID tag, void *data,
                                          DWORD size, DWORD flags)
{
    (void)s;
    (void)tag;
    (void)data;
    (void)size;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI surface_get_private(IDirectDrawSurface7 *s, REFGUID tag, void *data,
                                          DWORD *size)
{
    (void)s;
    (void)tag;
    (void)data;
    (void)size;
    return DDERR_NOTFOUND;
}

static HRESULT WINAPI surface_free_private(IDirectDrawSurface7 *s, REFGUID tag)
{
    (void)s;
    (void)tag;
    return DD_OK;
}

static HRESULT WINAPI surface_uniqueness(IDirectDrawSurface7 *s, DWORD *out)
{
    (void)s;
    *out = 1;
    return DD_OK;
}

static HRESULT WINAPI surface_set_priority(IDirectDrawSurface7 *s, DWORD value)
{
    as_surface(s)->priority = value;
    return DD_OK;
}

static HRESULT WINAPI surface_priority(IDirectDrawSurface7 *s, DWORD *out)
{
    *out = as_surface(s)->priority;
    return DD_OK;
}

static HRESULT WINAPI surface_set_lod(IDirectDrawSurface7 *s, DWORD value)
{
    as_surface(s)->lod = value;
    return DD_OK;
}

static HRESULT WINAPI surface_lod(IDirectDrawSurface7 *s, DWORD *out)
{
    *out = as_surface(s)->lod;
    return DD_OK;
}

static HRESULT WINAPI surface_dirty(IDirectDrawSurface7 *s, RECT *part)
{
    (void)s;
    (void)part;
    return DD_OK;
}

static HRESULT WINAPI surface_z_orders(IDirectDrawSurface7 *s, DWORD flags, void *context,
                                       LPDDENUMSURFACESCALLBACK7 each)
{
    (void)s;
    (void)flags;
    (void)context;
    (void)each;
    return DD_OK;
}

static const IDirectDrawSurface7Vtbl surface_methods = {
    .QueryInterface = surface_query,
    .AddRef = surface_add_ref,
    .Release = surface_release,
    .AddAttachedSurface = surface_add_attached,
    .AddOverlayDirtyRect = surface_dirty,
    .Blt = surface_blt,
    .BltBatch = surface_blt_batch,
    .BltFast = surface_blt_fast,
    .DeleteAttachedSurface = surface_delete_attached,
    .EnumAttachedSurfaces = surface_attached_each,
    .EnumOverlayZOrders = surface_z_orders,
    .Flip = surface_flip,
    .GetAttachedSurface = surface_attached,
    .GetBltStatus = surface_blt_status,
    .GetCaps = surface_caps,
    .GetClipper = surface_clipper,
    .GetColorKey = surface_colour_key,
    .GetDC = surface_get_dc,
    .GetFlipStatus = surface_status,
    .GetOverlayPosition = surface_overlay_position,
    .GetPalette = surface_palette,
    .GetPixelFormat = surface_pixel_format,
    .GetSurfaceDesc = surface_describe,
    .Initialize = surface_initialize,
    .IsLost = surface_plain,
    .Lock = surface_lock,
    .ReleaseDC = surface_release_dc,
    .Restore = surface_plain,
    .SetClipper = surface_set_clipper,
    .SetColorKey = surface_set_colour_key,
    .SetOverlayPosition = surface_set_overlay_position,
    .SetPalette = surface_set_palette,
    .Unlock = surface_unlock,
    .UpdateOverlay = surface_overlay,
    .UpdateOverlayDisplay = surface_overlay_redraw,
    .UpdateOverlayZOrder = surface_overlay_order,
    .GetDDInterface = surface_interface,
    .PageLock = surface_page_lock,
    .PageUnlock = surface_page_lock,
    .SetSurfaceDesc = surface_set_desc,
    .SetPrivateData = surface_set_private,
    .GetPrivateData = surface_get_private,
    .FreePrivateData = surface_free_private,
    .GetUniquenessValue = surface_uniqueness,
    .ChangeUniquenessValue = surface_plain,
    .SetPriority = surface_set_priority,
    .GetPriority = surface_priority,
    .SetLOD = surface_set_lod,
    .GetLOD = surface_lod,
};

/* A surface with its smaller copies, and its back buffers */
static HRESULT create_surface(const DDSURFACEDESC2 *asked, surface **out)
{
    DDSURFACEDESC2 d = *asked;
    if (d.ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE) {
        d.dwWidth = SCREEN_WIDTH;
        d.dwHeight = SCREEN_HEIGHT;
    }
    if (!(d.dwFlags & DDSD_PIXELFORMAT)) d.ddpfPixelFormat = screen_format(32);
    if (!d.dwWidth || !d.dwHeight) return DDERR_INVALIDPARAMS;

    DWORD levels = 1;
    if (d.ddsCaps.dwCaps & DDSCAPS_MIPMAP) {
        if (d.dwFlags & DDSD_MIPMAPCOUNT)
            levels = d.dwMipMapCount;
        else
            for (DWORD side = d.dwWidth > d.dwHeight ? d.dwWidth : d.dwHeight; side > 1; side /= 2)
                levels++;
        d.dwFlags |= DDSD_MIPMAPCOUNT;
        d.dwMipMapCount = levels;
    }

    surface *first = new_surface(&d);
    if (!first) return DDERR_OUTOFMEMORY;
    surface *last = first;
    for (DWORD level = 1; level < levels; level++) {
        DDSURFACEDESC2 half = last->desc;
        half.dwWidth = half.dwWidth > 1 ? half.dwWidth / 2 : 1;
        half.dwHeight = half.dwHeight > 1 ? half.dwHeight / 2 : 1;
        half.dwMipMapCount = levels - level;
        half.ddsCaps.dwCaps2 |= DDSCAPS2_MIPMAPSUBLEVEL;
        surface *next = new_surface(&half);
        if (!next || !attach(last, next)) {
            if (next) surface_release(&next->i);
            surface_release(&first->i);         /* and those attached to it */
            return DDERR_OUTOFMEMORY;
        }
        last = next;
    }
    if (d.dwFlags & DDSD_BACKBUFFERCOUNT) {
        DDSURFACEDESC2 back = first->desc;
        back.dwFlags &= ~DDSD_BACKBUFFERCOUNT;
        back.ddsCaps.dwCaps &= ~(DDSCAPS_PRIMARYSURFACE | DDSCAPS_FRONTBUFFER);
        back.ddsCaps.dwCaps |= DDSCAPS_BACKBUFFER;
        surface *b = new_surface(&back);
        if (!b || !attach(first, b)) {
            if (b) surface_release(&b->i);
            surface_release(&first->i);
            return DDERR_OUTOFMEMORY;
        }
    }
    *out = first;
    return DD_OK;
}

/* ---------- the clipper ---------- */

static HRESULT WINAPI clipper_query(IDirectDrawClipper *c, REFIID iid, void **out)
{
    (void)c;
    (void)iid;
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI clipper_add_ref(IDirectDrawClipper *c)
{
    return (ULONG)InterlockedIncrement(&((clipper *)c)->refs);
}

static ULONG WINAPI clipper_release(IDirectDrawClipper *c)
{
    LONG left = InterlockedDecrement(&((clipper *)c)->refs);
    if (left <= 0) free(c);
    return (ULONG)(left > 0 ? left : 0);
}

static HRESULT WINAPI clipper_list(IDirectDrawClipper *c, RECT *part, RGNDATA *out, DWORD *size)
{
    (void)c;
    (void)part;
    (void)out;
    (void)size;
    return DDERR_NOCLIPLIST;
}

static HRESULT WINAPI clipper_window(IDirectDrawClipper *c, HWND *out)
{
    *out = ((clipper *)c)->window;
    return DD_OK;
}

static HRESULT WINAPI clipper_initialize(IDirectDrawClipper *c, IDirectDraw *dd, DWORD flags)
{
    (void)c;
    (void)dd;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI clipper_changed(IDirectDrawClipper *c, WINBOOL *out)
{
    (void)c;
    *out = FALSE;
    return DD_OK;
}

static HRESULT WINAPI clipper_set_list(IDirectDrawClipper *c, RGNDATA *list, DWORD flags)
{
    (void)c;
    (void)list;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI clipper_set_window(IDirectDrawClipper *c, DWORD flags, HWND window)
{
    (void)flags;
    ((clipper *)c)->window = window;
    return DD_OK;
}

static const IDirectDrawClipperVtbl clipper_methods = {
    .QueryInterface = clipper_query,
    .AddRef = clipper_add_ref,
    .Release = clipper_release,
    .GetClipList = clipper_list,
    .GetHWnd = clipper_window,
    .Initialize = clipper_initialize,
    .IsClipListChanged = clipper_changed,
    .SetClipList = clipper_set_list,
    .SetHWnd = clipper_set_window,
};

/* ---------- vertex buffers ---------- */

/* How many bytes one vertex of a format takes */
static DWORD vertex_bytes(DWORD fvf)
{
    static const DWORD position[8] = { 0, 12, 16, 16, 20, 24, 28, 32 };
    DWORD size = position[(fvf >> 1) & 7];
    if (fvf & D3DFVF_RESERVED1) size += 4;
    if (fvf & D3DFVF_NORMAL) size += 12;
    if (fvf & D3DFVF_DIFFUSE) size += 4;
    if (fvf & D3DFVF_SPECULAR) size += 4;
    DWORD sets = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
    for (DWORD i = 0; i < sets; i++) {
        static const DWORD floats[4] = { 2, 3, 4, 1 };
        size += 4 * floats[(fvf >> (16 + 2 * i)) & 3];
    }
    return size;
}

static HRESULT WINAPI buffer_query(IDirect3DVertexBuffer7 *b, REFIID iid, void **out)
{
    (void)b;
    (void)iid;
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI buffer_add_ref(IDirect3DVertexBuffer7 *b)
{
    return (ULONG)InterlockedIncrement(&((buffer *)b)->refs);
}

static ULONG WINAPI buffer_release(IDirect3DVertexBuffer7 *b)
{
    buffer *me = (buffer *)b;
    LONG left = InterlockedDecrement(&me->refs);
    if (left > 0) return (ULONG)left;
    free(me->memory);
    free(me);
    return 0;
}

static HRESULT WINAPI buffer_lock(IDirect3DVertexBuffer7 *b, DWORD flags, void **data,
                                  DWORD *size)
{
    (void)flags;
    buffer *me = (buffer *)b;
    if (!me->memory) me->memory = calloc(1, me->size + 16);
    if (!me->memory) return E_OUTOFMEMORY;
    *data = me->memory;
    if (size) *size = me->size;
    return D3D_OK;
}

static HRESULT WINAPI buffer_plain(IDirect3DVertexBuffer7 *b)
{
    (void)b;
    return D3D_OK;
}

static HRESULT WINAPI buffer_process(IDirect3DVertexBuffer7 *b, DWORD op, DWORD to, DWORD count,
                                     IDirect3DVertexBuffer7 *from, DWORD at,
                                     IDirect3DDevice7 *d, DWORD flags)
{
    (void)b;
    (void)op;
    (void)to;
    (void)count;
    (void)from;
    (void)at;
    (void)d;
    (void)flags;
    return D3D_OK;
}

static HRESULT WINAPI buffer_describe(IDirect3DVertexBuffer7 *b, D3DVERTEXBUFFERDESC *out)
{
    *out = ((buffer *)b)->desc;
    return D3D_OK;
}

static HRESULT WINAPI buffer_optimize(IDirect3DVertexBuffer7 *b, IDirect3DDevice7 *d,
                                      DWORD flags)
{
    (void)b;
    (void)d;
    (void)flags;
    return D3D_OK;
}

static HRESULT WINAPI buffer_process_strided(IDirect3DVertexBuffer7 *b, DWORD op, DWORD to,
                                             DWORD count, D3DDRAWPRIMITIVESTRIDEDDATA *from,
                                             DWORD fvf, IDirect3DDevice7 *d, DWORD flags)
{
    (void)b;
    (void)op;
    (void)to;
    (void)count;
    (void)from;
    (void)fvf;
    (void)d;
    (void)flags;
    return D3D_OK;
}

static const IDirect3DVertexBuffer7Vtbl buffer_methods = {
    .QueryInterface = buffer_query,
    .AddRef = buffer_add_ref,
    .Release = buffer_release,
    .Lock = buffer_lock,
    .Unlock = buffer_plain,
    .ProcessVertices = buffer_process,
    .GetVertexBufferDesc = buffer_describe,
    .Optimize = buffer_optimize,
    .ProcessVerticesStrided = buffer_process_strided,
};

/* ---------- the device ---------- */

static void describe_device(D3DDEVICEDESC7 *d)
{
    memset(d, 0, sizeof(*d));
    d->dwDevCaps = D3DDEVCAPS_HWTRANSFORMANDLIGHT | D3DDEVCAPS_HWRASTERIZATION |
                   D3DDEVCAPS_FLOATTLVERTEX | D3DDEVCAPS_EXECUTESYSTEMMEMORY |
                   D3DDEVCAPS_TLVERTEXSYSTEMMEMORY | D3DDEVCAPS_TEXTUREVIDEOMEMORY |
                   D3DDEVCAPS_DRAWPRIMITIVES2EX;
    D3DPRIMCAPS *c = &d->dpcTriCaps;
    c->dwSize = sizeof(*c);
    c->dwMiscCaps = c->dwRasterCaps = c->dwZCmpCaps = c->dwSrcBlendCaps = 0xFFFFFFFF;
    c->dwDestBlendCaps = c->dwAlphaCmpCaps = c->dwShadeCaps = 0xFFFFFFFF;
    c->dwTextureFilterCaps = c->dwTextureBlendCaps = c->dwTextureAddressCaps = 0xFFFFFFFF;
    c->dwTextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA |
                       D3DPTEXTURECAPS_TRANSPARENCY | D3DPTEXTURECAPS_COLORKEYBLEND;
    d->dpcLineCaps = *c;
    d->dwDeviceRenderBitDepth = DDBD_16 | DDBD_32;
    d->dwDeviceZBufferBitDepth = DDBD_16 | DDBD_24 | DDBD_32;
    d->dwMinTextureWidth = d->dwMinTextureHeight = 1;
    d->dwMaxTextureWidth = d->dwMaxTextureHeight = 4096;
    d->dwMaxTextureRepeat = 8192;
    d->dwMaxTextureAspectRatio = 4096;
    d->dwMaxAnisotropy = 16;
    d->dvGuardBandLeft = d->dvGuardBandTop = -8192.0f;
    d->dvGuardBandRight = d->dvGuardBandBottom = 8192.0f;
    d->dwStencilCaps = 0xFF;
    d->dwFVFCaps = 8;
    d->dwTextureOpCaps = 0xFFFFFFFF;
    d->wMaxTextureBlendStages = 8;
    d->wMaxSimultaneousTextures = 4;
    d->dwMaxActiveLights = 8;
    d->dvMaxVertexW = 1e10f;
    d->deviceGUID = IID_IDirect3DTnLHalDevice;
    d->wMaxUserClipPlanes = 6;
    d->wMaxVertexBlendMatrices = 4;
    d->dwVertexProcessingCaps = 0xFFFFFFFF;
}

static device *as_device(IDirect3DDevice7 *d)
{
    return (device *)d;
}

static HRESULT WINAPI device_query(IDirect3DDevice7 *d, REFIID iid, void **out)
{
    (void)d;
    (void)iid;
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI device_add_ref(IDirect3DDevice7 *d)
{
    return (ULONG)InterlockedIncrement(&as_device(d)->refs);
}

static ULONG WINAPI device_release(IDirect3DDevice7 *d)
{
    device *me = as_device(d);
    LONG left = InterlockedDecrement(&me->refs);
    if (left > 0) return (ULONG)left;
    if (me->target) IDirectDrawSurface7_Release(me->target);
    free(me);
    return 0;
}

static HRESULT WINAPI device_caps(IDirect3DDevice7 *d, D3DDEVICEDESC7 *out)
{
    (void)d;
    describe_device(out);
    return D3D_OK;
}

static HRESULT WINAPI device_texture_formats(IDirect3DDevice7 *d,
                                             LPD3DENUMPIXELFORMATSCALLBACK each, void *context)
{
    (void)d;
    DDPIXELFORMAT formats[] = {
        colours(16, 0x7C00, 0x03E0, 0x001F, 0x8000), colours(16, 0x0F00, 0x00F0, 0x000F, 0xF000),
        colours(16, 0xF800, 0x07E0, 0x001F, 0),      colours(16, 0x7C00, 0x03E0, 0x001F, 0),
        colours(32, 0xFF0000, 0xFF00, 0xFF, 0),      colours(32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000),
        packed(MAKEFOURCC('D', 'X', 'T', '1')),      packed(MAKEFOURCC('D', 'X', 'T', '3')),
        packed(MAKEFOURCC('D', 'X', 'T', '5')),
    };
    for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++)
        if (each(&formats[i], context) != D3DENUMRET_OK) break;
    return D3D_OK;
}

static HRESULT WINAPI device_plain(IDirect3DDevice7 *d)
{
    (void)d;
    return D3D_OK;      /* BeginScene, EndScene, BeginStateBlock */
}

static HRESULT WINAPI device_direct3d(IDirect3DDevice7 *d, IDirect3D7 **out)
{
    (void)d;
    *out = &g_direct3d;
    IDirect3D7_AddRef(&g_direct3d);
    return D3D_OK;
}

static HRESULT WINAPI device_set_target(IDirect3DDevice7 *d, IDirectDrawSurface7 *s, DWORD flags)
{
    (void)flags;
    device *me = as_device(d);
    if (s) IDirectDrawSurface7_AddRef(s);
    if (me->target) IDirectDrawSurface7_Release(me->target);
    me->target = s;
    return D3D_OK;
}

static HRESULT WINAPI device_target(IDirect3DDevice7 *d, IDirectDrawSurface7 **out)
{
    device *me = as_device(d);
    *out = me->target;
    if (me->target) IDirectDrawSurface7_AddRef(me->target);
    return me->target ? D3D_OK : DDERR_NOTFOUND;
}

static HRESULT WINAPI device_clear(IDirect3DDevice7 *d, DWORD count, D3DRECT *rects, DWORD flags,
                                   D3DCOLOR colour, D3DVALUE z, DWORD stencil)
{
    (void)d;
    (void)count;
    (void)rects;
    (void)flags;
    (void)colour;
    (void)z;
    (void)stencil;
    return D3D_OK;
}

static HRESULT WINAPI device_set_transform(IDirect3DDevice7 *d, D3DTRANSFORMSTATETYPE which,
                                           D3DMATRIX *m)
{
    if ((unsigned)which < 8) as_device(d)->transforms[which] = *m;
    return D3D_OK;
}

static HRESULT WINAPI device_transform(IDirect3DDevice7 *d, D3DTRANSFORMSTATETYPE which,
                                       D3DMATRIX *m)
{
    memset(m, 0, sizeof(*m));
    if ((unsigned)which < 8) *m = as_device(d)->transforms[which];
    return D3D_OK;
}

static HRESULT WINAPI device_multiply_transform(IDirect3DDevice7 *d, D3DTRANSFORMSTATETYPE which,
                                                D3DMATRIX *m)
{
    (void)d;
    (void)which;
    (void)m;
    return D3D_OK;
}

static HRESULT WINAPI device_set_viewport(IDirect3DDevice7 *d, D3DVIEWPORT7 *v)
{
    as_device(d)->viewport = *v;
    return D3D_OK;
}

static HRESULT WINAPI device_viewport(IDirect3DDevice7 *d, D3DVIEWPORT7 *v)
{
    *v = as_device(d)->viewport;
    return D3D_OK;
}

static HRESULT WINAPI device_set_material(IDirect3DDevice7 *d, D3DMATERIAL7 *m)
{
    as_device(d)->material = *m;
    return D3D_OK;
}

static HRESULT WINAPI device_material(IDirect3DDevice7 *d, D3DMATERIAL7 *m)
{
    *m = as_device(d)->material;
    return D3D_OK;
}

static HRESULT WINAPI device_set_light(IDirect3DDevice7 *d, DWORD i, D3DLIGHT7 *light)
{
    (void)d;
    (void)i;
    (void)light;
    return D3D_OK;
}

static HRESULT WINAPI device_light(IDirect3DDevice7 *d, DWORD i, D3DLIGHT7 *light)
{
    (void)d;
    (void)i;
    memset(light, 0, sizeof(*light));
    return D3D_OK;
}

static HRESULT WINAPI device_set_state(IDirect3DDevice7 *d, D3DRENDERSTATETYPE which, DWORD value)
{
    if ((unsigned)which < 256) as_device(d)->states[which] = value;
    return D3D_OK;
}

static HRESULT WINAPI device_state(IDirect3DDevice7 *d, D3DRENDERSTATETYPE which, DWORD *out)
{
    *out = (unsigned)which < 256 ? as_device(d)->states[which] : 0;
    return D3D_OK;
}

static HRESULT WINAPI device_end_block(IDirect3DDevice7 *d, DWORD *block)
{
    (void)d;
    *block = 1;
    return D3D_OK;
}

static HRESULT WINAPI device_preload(IDirect3DDevice7 *d, IDirectDrawSurface7 *s)
{
    (void)d;
    (void)s;
    return D3D_OK;
}

static HRESULT WINAPI device_draw(IDirect3DDevice7 *d, D3DPRIMITIVETYPE type, DWORD fvf,
                                  void *vertices, DWORD count, DWORD flags)
{
    (void)d;
    (void)type;
    (void)fvf;
    (void)vertices;
    (void)count;
    (void)flags;
    return D3D_OK;
}

static HRESULT WINAPI device_draw_indexed(IDirect3DDevice7 *d, D3DPRIMITIVETYPE type, DWORD fvf,
                                          void *vertices, DWORD count, WORD *indices,
                                          DWORD index_count, DWORD flags)
{
    (void)d;
    (void)type;
    (void)fvf;
    (void)vertices;
    (void)count;
    (void)indices;
    (void)index_count;
    (void)flags;
    return D3D_OK;
}

static HRESULT WINAPI device_clip_status(IDirect3DDevice7 *d, D3DCLIPSTATUS *status)
{
    (void)d;
    (void)status;
    return D3D_OK;
}

static HRESULT WINAPI device_draw_strided(IDirect3DDevice7 *d, D3DPRIMITIVETYPE type, DWORD fvf,
                                          D3DDRAWPRIMITIVESTRIDEDDATA *data, DWORD count,
                                          DWORD flags)
{
    (void)d;
    (void)type;
    (void)fvf;
    (void)data;
    (void)count;
    (void)flags;
    return D3D_OK;
}

static HRESULT WINAPI device_draw_indexed_strided(IDirect3DDevice7 *d, D3DPRIMITIVETYPE type,
                                                  DWORD fvf, D3DDRAWPRIMITIVESTRIDEDDATA *data,
                                                  DWORD count, WORD *indices, DWORD index_count,
                                                  DWORD flags)
{
    (void)d;
    (void)type;
    (void)fvf;
    (void)data;
    (void)count;
    (void)indices;
    (void)index_count;
    (void)flags;
    return D3D_OK;
}

static HRESULT WINAPI device_draw_buffer(IDirect3DDevice7 *d, D3DPRIMITIVETYPE type,
                                         IDirect3DVertexBuffer7 *b, DWORD at, DWORD count,
                                         DWORD flags)
{
    (void)d;
    (void)type;
    (void)b;
    (void)at;
    (void)count;
    (void)flags;
    return D3D_OK;
}

static HRESULT WINAPI device_draw_indexed_buffer(IDirect3DDevice7 *d, D3DPRIMITIVETYPE type,
                                                 IDirect3DVertexBuffer7 *b, DWORD at, DWORD count,
                                                 WORD *indices, DWORD index_count, DWORD flags)
{
    (void)d;
    (void)type;
    (void)b;
    (void)at;
    (void)count;
    (void)indices;
    (void)index_count;
    (void)flags;
    return D3D_OK;
}

static HRESULT WINAPI device_sphere(IDirect3DDevice7 *d, D3DVECTOR *centres, D3DVALUE *radii,
                                    DWORD count, DWORD flags, DWORD *visible)
{
    (void)d;
    (void)centres;
    (void)radii;
    (void)flags;
    memset(visible, 0, count * sizeof(*visible));     /* all of it in view */
    return D3D_OK;
}

static HRESULT WINAPI device_texture(IDirect3DDevice7 *d, DWORD stage, IDirectDrawSurface7 **out)
{
    (void)d;
    (void)stage;
    *out = NULL;
    return D3D_OK;
}

static HRESULT WINAPI device_set_texture(IDirect3DDevice7 *d, DWORD stage, IDirectDrawSurface7 *s)
{
    (void)d;
    (void)stage;
    (void)s;
    return D3D_OK;
}

static HRESULT WINAPI device_stage_state(IDirect3DDevice7 *d, DWORD stage,
                                         D3DTEXTURESTAGESTATETYPE which, DWORD *out)
{
    *out = stage < 8 && (unsigned)which < 32 ? as_device(d)->stages[stage][which] : 0;
    return D3D_OK;
}

static HRESULT WINAPI device_set_stage_state(IDirect3DDevice7 *d, DWORD stage,
                                             D3DTEXTURESTAGESTATETYPE which, DWORD value)
{
    if (stage < 8 && (unsigned)which < 32) as_device(d)->stages[stage][which] = value;
    return D3D_OK;
}

static HRESULT WINAPI device_validate(IDirect3DDevice7 *d, DWORD *passes)
{
    (void)d;
    *passes = 1;
    return D3D_OK;
}

static HRESULT WINAPI device_block(IDirect3DDevice7 *d, DWORD block)
{
    (void)d;
    (void)block;
    return D3D_OK;      /* apply, capture, delete */
}

static HRESULT WINAPI device_create_block(IDirect3DDevice7 *d, D3DSTATEBLOCKTYPE type,
                                          DWORD *block)
{
    (void)d;
    (void)type;
    *block = 1;
    return D3D_OK;
}

static HRESULT WINAPI device_load(IDirect3DDevice7 *d, IDirectDrawSurface7 *to, POINT *at,
                                  IDirectDrawSurface7 *from, RECT *part, DWORD flags)
{
    (void)d;
    (void)to;
    (void)at;
    (void)from;
    (void)part;
    (void)flags;
    return D3D_OK;
}

static HRESULT WINAPI device_light_enable(IDirect3DDevice7 *d, DWORD i, WINBOOL on)
{
    (void)d;
    (void)i;
    (void)on;
    return D3D_OK;
}

static HRESULT WINAPI device_light_enabled(IDirect3DDevice7 *d, DWORD i, WINBOOL *out)
{
    (void)d;
    (void)i;
    *out = FALSE;
    return D3D_OK;
}

static HRESULT WINAPI device_set_plane(IDirect3DDevice7 *d, DWORD i, D3DVALUE *plane)
{
    (void)d;
    (void)i;
    (void)plane;
    return D3D_OK;
}

static HRESULT WINAPI device_plane(IDirect3DDevice7 *d, DWORD i, D3DVALUE *plane)
{
    (void)d;
    (void)i;
    memset(plane, 0, 4 * sizeof(*plane));
    return D3D_OK;
}

static HRESULT WINAPI device_info(IDirect3DDevice7 *d, DWORD which, void *out, DWORD size)
{
    (void)d;
    (void)which;
    (void)out;
    (void)size;
    return S_FALSE;
}

static const IDirect3DDevice7Vtbl device_methods = {
    .QueryInterface = device_query,
    .AddRef = device_add_ref,
    .Release = device_release,
    .GetCaps = device_caps,
    .EnumTextureFormats = device_texture_formats,
    .BeginScene = device_plain,
    .EndScene = device_plain,
    .GetDirect3D = device_direct3d,
    .SetRenderTarget = device_set_target,
    .GetRenderTarget = device_target,
    .Clear = device_clear,
    .SetTransform = device_set_transform,
    .GetTransform = device_transform,
    .SetViewport = device_set_viewport,
    .MultiplyTransform = device_multiply_transform,
    .GetViewport = device_viewport,
    .SetMaterial = device_set_material,
    .GetMaterial = device_material,
    .SetLight = device_set_light,
    .GetLight = device_light,
    .SetRenderState = device_set_state,
    .GetRenderState = device_state,
    .BeginStateBlock = device_plain,
    .EndStateBlock = device_end_block,
    .PreLoad = device_preload,
    .DrawPrimitive = device_draw,
    .DrawIndexedPrimitive = device_draw_indexed,
    .SetClipStatus = device_clip_status,
    .GetClipStatus = device_clip_status,
    .DrawPrimitiveStrided = device_draw_strided,
    .DrawIndexedPrimitiveStrided = device_draw_indexed_strided,
    .DrawPrimitiveVB = device_draw_buffer,
    .DrawIndexedPrimitiveVB = device_draw_indexed_buffer,
    .ComputeSphereVisibility = device_sphere,
    .GetTexture = device_texture,
    .SetTexture = device_set_texture,
    .GetTextureStageState = device_stage_state,
    .SetTextureStageState = device_set_stage_state,
    .ValidateDevice = device_validate,
    .ApplyStateBlock = device_block,
    .CaptureStateBlock = device_block,
    .DeleteStateBlock = device_block,
    .CreateStateBlock = device_create_block,
    .Load = device_load,
    .LightEnable = device_light_enable,
    .GetLightEnable = device_light_enabled,
    .SetClipPlane = device_set_plane,
    .GetClipPlane = device_plane,
    .GetInfo = device_info,
};

/* ---------- Direct3D ---------- */

static HRESULT WINAPI d3d_query(IDirect3D7 *d, REFIID iid, void **out)
{
    (void)d;
    (void)iid;
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI d3d_keep(IDirect3D7 *d)
{
    (void)d;
    return 1;
}

static HRESULT WINAPI d3d_devices(IDirect3D7 *d, LPD3DENUMDEVICESCALLBACK7 each, void *context)
{
    (void)d;
    D3DDEVICEDESC7 desc;
    describe_device(&desc);
    char text[] = "OpenBC no drawing", name[] = "OpenBC no drawing T&L";
    each(text, name, &desc, context);
    return D3D_OK;
}

static HRESULT WINAPI d3d_create_device(IDirect3D7 *d, REFCLSID kind, IDirectDrawSurface7 *target,
                                        IDirect3DDevice7 **out)
{
    (void)d;
    (void)kind;
    device *me = calloc(1, sizeof(*me));
    if (!me) return E_OUTOFMEMORY;
    me->i.lpVtbl = (IDirect3DDevice7Vtbl *)&device_methods;
    me->refs = 1;
    device_set_target(&me->i, target, 0);
    *out = &me->i;
    return D3D_OK;
}

static HRESULT WINAPI d3d_create_buffer(IDirect3D7 *d, D3DVERTEXBUFFERDESC *desc,
                                        IDirect3DVertexBuffer7 **out, DWORD flags)
{
    (void)d;
    (void)flags;
    buffer *me = calloc(1, sizeof(*me));
    if (!me) return E_OUTOFMEMORY;
    me->i.lpVtbl = (IDirect3DVertexBuffer7Vtbl *)&buffer_methods;
    me->refs = 1;
    me->desc = *desc;
    me->size = desc->dwNumVertices * vertex_bytes(desc->dwFVF);
    *out = &me->i;
    return D3D_OK;
}

static HRESULT WINAPI d3d_depth_formats(IDirect3D7 *d, REFCLSID kind,
                                        LPD3DENUMPIXELFORMATSCALLBACK each, void *context)
{
    (void)d;
    (void)kind;
    DDPIXELFORMAT formats[] = { depth(16, 0), depth(32, 0), depth(32, 8) };
    for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++)
        if (each(&formats[i], context) != D3DENUMRET_OK) break;
    return D3D_OK;
}

static HRESULT WINAPI d3d_evict(IDirect3D7 *d)
{
    (void)d;
    return D3D_OK;
}

static const IDirect3D7Vtbl direct3d_methods = {
    .QueryInterface = d3d_query,
    .AddRef = d3d_keep,
    .Release = d3d_keep,
    .EnumDevices = d3d_devices,
    .CreateDevice = d3d_create_device,
    .CreateVertexBuffer = d3d_create_buffer,
    .EnumZBufferFormats = d3d_depth_formats,
    .EvictManagedTextures = d3d_evict,
};
static IDirect3D7 g_direct3d = { (IDirect3D7Vtbl *)&direct3d_methods };

/* ---------- DirectDraw ---------- */

static void describe_screen(DDSURFACEDESC2 *d, DWORD width, DWORD height, DWORD bits)
{
    memset(d, 0, sizeof(*d));
    d->dwSize = sizeof(*d);
    d->dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
    d->dwWidth = width;
    d->dwHeight = height;
    d->lPitch = (LONG)(width * bits / 8);
    d->dwRefreshRate = 60;
    d->ddpfPixelFormat = screen_format(bits);
}

static HRESULT WINAPI draw_query(IDirectDraw7 *dd, REFIID iid, void **out)
{
    if (IsEqualGUID(iid, &IID_IDirect3D7)) {
        *out = &g_direct3d;
        return S_OK;
    }
    if (IsEqualGUID(iid, &IID_IDirectDraw7) || IsEqualGUID(iid, &IID_IUnknown)) {
        *out = dd;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI draw_keep(IDirectDraw7 *dd)
{
    (void)dd;
    return 1;
}

static HRESULT WINAPI draw_plain(IDirectDraw7 *dd)
{
    (void)dd;
    return DD_OK;       /* Compact, FlipToGDI, RestoreDisplayMode and the like */
}

static HRESULT WINAPI draw_create_clipper(IDirectDraw7 *dd, DWORD flags, IDirectDrawClipper **out,
                                          IUnknown *outer)
{
    (void)dd;
    (void)flags;
    (void)outer;
    clipper *me = calloc(1, sizeof(*me));
    if (!me) return DDERR_OUTOFMEMORY;
    me->i.lpVtbl = (IDirectDrawClipperVtbl *)&clipper_methods;
    me->refs = 1;
    *out = &me->i;
    return DD_OK;
}

static HRESULT WINAPI draw_create_palette(IDirectDraw7 *dd, DWORD flags, PALETTEENTRY *colors,
                                          IDirectDrawPalette **out, IUnknown *outer)
{
    (void)dd;
    (void)flags;
    (void)colors;
    (void)outer;
    *out = NULL;
    return DDERR_UNSUPPORTED;
}

static HRESULT WINAPI draw_create_surface(IDirectDraw7 *dd, DDSURFACEDESC2 *desc,
                                          IDirectDrawSurface7 **out, IUnknown *outer)
{
    (void)dd;
    (void)outer;
    surface *s;
    HRESULT result = create_surface(desc, &s);
    *out = result == DD_OK ? &s->i : NULL;
    return result;
}

static HRESULT WINAPI draw_duplicate(IDirectDraw7 *dd, IDirectDrawSurface7 *from,
                                     IDirectDrawSurface7 **out)
{
    (void)dd;
    surface *s = new_surface(&as_surface(from)->desc);
    *out = s ? &s->i : NULL;
    return s ? DD_OK : DDERR_OUTOFMEMORY;
}

static HRESULT WINAPI draw_modes(IDirectDraw7 *dd, DWORD flags, DDSURFACEDESC2 *like,
                                 void *context, LPDDENUMMODESCALLBACK2 each)
{
    (void)dd;
    (void)flags;
    (void)like;
    static const DWORD size[][2] = { { 640, 480 },   { 800, 600 },   { 1024, 768 },
                                     { 1280, 1024 }, { 1600, 1200 }, { 1920, 1080 } };
    for (size_t i = 0; i < sizeof(size) / sizeof(size[0]); i++)
        for (DWORD bits = 16; bits <= 32; bits += 16) {
            DDSURFACEDESC2 d;
            describe_screen(&d, size[i][0], size[i][1], bits);
            if (each(&d, context) == DDENUMRET_CANCEL) return DD_OK;
        }
    return DD_OK;
}

static HRESULT WINAPI draw_surfaces(IDirectDraw7 *dd, DWORD flags, DDSURFACEDESC2 *like,
                                    void *context, LPDDENUMSURFACESCALLBACK7 each)
{
    (void)dd;
    (void)flags;
    (void)like;
    (void)context;
    (void)each;
    return DD_OK;
}

static HRESULT WINAPI draw_caps(IDirectDraw7 *dd, DDCAPS *driver, DDCAPS *software)
{
    (void)dd;
    DDCAPS *both[2] = { driver, software };
    for (int i = 0; i < 2; i++) {
        DDCAPS c;
        DWORD size;
        if (!both[i]) continue;
        memcpy(&size, both[i], sizeof(size));
        if (size > sizeof(c)) size = sizeof(c);
        memset(&c, 0, sizeof(c));
        c.dwSize = size;
        c.dwCaps = DDCAPS_3D | DDCAPS_BLT | DDCAPS_BLTSTRETCH | DDCAPS_COLORKEY;
        c.dwCaps2 = DDCAPS2_CANRENDERWINDOWED;
        c.dwVidMemTotal = c.dwVidMemFree = MEMORY_BYTES;
        memcpy(both[i], &c, size);
    }
    return DD_OK;
}

static HRESULT WINAPI draw_display_mode(IDirectDraw7 *dd, DDSURFACEDESC2 *out)
{
    (void)dd;
    describe_screen(out, SCREEN_WIDTH, SCREEN_HEIGHT, 32);
    return DD_OK;
}

static HRESULT WINAPI draw_fourcc(IDirectDraw7 *dd, DWORD *count, DWORD *codes)
{
    (void)dd;
    static const DWORD ours[3] = { MAKEFOURCC('D', 'X', 'T', '1'), MAKEFOURCC('D', 'X', 'T', '3'),
                                   MAKEFOURCC('D', 'X', 'T', '5') };
    if (codes && *count >= 3) memcpy(codes, ours, sizeof(ours));
    *count = 3;
    return DD_OK;
}

static HRESULT WINAPI draw_gdi_surface(IDirectDraw7 *dd, IDirectDrawSurface7 **out)
{
    (void)dd;
    *out = NULL;
    return DDERR_NOTFOUND;
}

static HRESULT WINAPI draw_frequency(IDirectDraw7 *dd, DWORD *out)
{
    (void)dd;
    *out = 60;
    return DD_OK;
}

static HRESULT WINAPI draw_scan_line(IDirectDraw7 *dd, DWORD *out)
{
    (void)dd;
    *out = 0;
    return DD_OK;
}

static HRESULT WINAPI draw_blank(IDirectDraw7 *dd, WINBOOL *out)
{
    (void)dd;
    *out = TRUE;
    return DD_OK;
}

static HRESULT WINAPI draw_initialize(IDirectDraw7 *dd, GUID *guid)
{
    (void)dd;
    (void)guid;
    return DDERR_ALREADYINITIALIZED;
}

static HRESULT WINAPI draw_cooperate(IDirectDraw7 *dd, HWND window, DWORD flags)
{
    (void)dd;
    (void)window;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI draw_set_mode(IDirectDraw7 *dd, DWORD width, DWORD height, DWORD bits,
                                    DWORD rate, DWORD flags)
{
    (void)dd;
    (void)width;
    (void)height;
    (void)bits;
    (void)rate;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI draw_wait_blank(IDirectDraw7 *dd, DWORD flags, HANDLE event)
{
    (void)dd;
    (void)flags;
    (void)event;
    return DD_OK;
}

static HRESULT WINAPI draw_memory(IDirectDraw7 *dd, DDSCAPS2 *caps, DWORD *total, DWORD *left)
{
    (void)dd;
    (void)caps;
    if (total) *total = MEMORY_BYTES;
    if (left) *left = MEMORY_BYTES;
    return DD_OK;
}

static HRESULT WINAPI draw_from_dc(IDirectDraw7 *dd, HDC dc, IDirectDrawSurface7 **out)
{
    (void)dd;
    (void)dc;
    *out = NULL;
    return DDERR_NOTFOUND;
}

static HRESULT WINAPI draw_identify(IDirectDraw7 *dd, DDDEVICEIDENTIFIER2 *out, DWORD flags)
{
    (void)dd;
    (void)flags;
    memset(out, 0, sizeof(*out));
    strcpy(out->szDriver, "openbc");
    strcpy(out->szDescription, "OpenBC no drawing");
    return DD_OK;
}

static HRESULT WINAPI draw_test_mode(IDirectDraw7 *dd, SIZE *modes, DWORD count, DWORD flags)
{
    (void)dd;
    (void)modes;
    (void)count;
    (void)flags;
    return DD_OK;
}

static HRESULT WINAPI draw_evaluate_mode(IDirectDraw7 *dd, DWORD flags, DWORD *timeout)
{
    (void)dd;
    (void)flags;
    if (timeout) *timeout = 0;
    return DD_OK;
}

static const IDirectDraw7Vtbl draw_methods = {
    .QueryInterface = draw_query,
    .AddRef = draw_keep,
    .Release = draw_keep,
    .Compact = draw_plain,
    .CreateClipper = draw_create_clipper,
    .CreatePalette = draw_create_palette,
    .CreateSurface = draw_create_surface,
    .DuplicateSurface = draw_duplicate,
    .EnumDisplayModes = draw_modes,
    .EnumSurfaces = draw_surfaces,
    .FlipToGDISurface = draw_plain,
    .GetCaps = draw_caps,
    .GetDisplayMode = draw_display_mode,
    .GetFourCCCodes = draw_fourcc,
    .GetGDISurface = draw_gdi_surface,
    .GetMonitorFrequency = draw_frequency,
    .GetScanLine = draw_scan_line,
    .GetVerticalBlankStatus = draw_blank,
    .Initialize = draw_initialize,
    .RestoreDisplayMode = draw_plain,
    .SetCooperativeLevel = draw_cooperate,
    .SetDisplayMode = draw_set_mode,
    .WaitForVerticalBlank = draw_wait_blank,
    .GetAvailableVidMem = draw_memory,
    .GetSurfaceFromDC = draw_from_dc,
    .RestoreAllSurfaces = draw_plain,
    .TestCooperativeLevel = draw_plain,
    .GetDeviceIdentifier = draw_identify,
    .StartModeTest = draw_test_mode,
    .EvaluateMode = draw_evaluate_mode,
};
static IDirectDraw7 g_draw = { (IDirectDraw7Vtbl *)&draw_methods };

/* ---------- what the game calls ---------- */

HRESULT WINAPI stand_in_create(GUID *driver, void **out, REFIID iid, IUnknown *outer)
{
    (void)driver;
    (void)outer;
    return draw_query(&g_draw, iid, out);
}

BOOL WINAPI stand_in_enumerate(LPDDENUMCALLBACKA each, void *context)
{
    char description[] = "OpenBC no drawing", name[] = "display";
    each(NULL, description, name, context);
    return DD_OK;
}
