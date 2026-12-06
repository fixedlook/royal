// Royal - Windows DirectWrite glyph rasteriser.
//
// Compiled only on Windows. draw.c falls back to stb_truetype everywhere else
// (the screenshot and interaction tests run on Linux), so this file must never
// leak into a non-Windows build.
#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
// Required: dwrite.h only exposes its callable method macros under COBJMACROS,
// and without them every IDWrite* method is unreachable from C.
#define COBJMACROS
#include <windows.h>
#include <dwrite.h>
#include <stdlib.h>
#include <string.h>

#include "dwrite_glyph.h"

// MinGW's dwrite.h declares these IIDs extern but not every CRT flavour exports
// them from a linkable library, so define the two we actually reference. The
// GUID values are from dwrite.h; keep them in sync if the SDK ever changes.
static const GUID k_iid_factory = {
    0xb859ee5a, 0xd838, 0x4b5b, { 0xa2, 0xe8, 0x1a, 0xdc, 0x7d, 0x93, 0xdb, 0x48 }
};   // IID_IDWriteFactory
static const GUID k_iid_glyph_run_analysis = {
    0x7d97dbf7, 0xe085, 0x42d4, { 0x81, 0xe3, 0x6a, 0x88, 0x3b, 0xde, 0xd1, 0x18 }
};   // IID_IDWriteGlyphRunAnalysis

// ---------------------------------------------------------------------------
// In-memory font stream
//
// The fonts ship embedded in the exe rather than installed on the system, so the
// font file is presented to DirectWrite from memory instead of by path. A COM
// object in C puts the vtable pointer first, so &obj == the interface pointer.
// ---------------------------------------------------------------------------

typedef struct {
    IDWriteFontFileStreamVtbl *vtbl;
    LONG refs;
    const void *data;
    UINT32 len;
} MemStream;

typedef struct {
    IDWriteFontFileLoaderVtbl *vtbl;
    LONG refs;
} MemLoader;

static MemStream *S(IDWriteFontFileStream *self) { return (MemStream *)self; }
static MemLoader *L(IDWriteFontFileLoader *self) { return (MemLoader *)self; }

static HRESULT STDMETHODCALLTYPE st_QIF(IDWriteFontFileStream *self, REFIID riid, void **out) {
    (void)riid; if (!out) return E_INVALIDARG; *out = self; return S_OK;
}
static ULONG STDMETHODCALLTYPE st_AddRef(IDWriteFontFileStream *self) {
    return (ULONG)InterlockedIncrement(&S(self)->refs);
}
static ULONG STDMETHODCALLTYPE st_Release(IDWriteFontFileStream *self) {
    MemStream *s = S(self);
    LONG r = InterlockedDecrement(&s->refs);
    if (r == 0) { free(s->vtbl); free(s); }
    return (ULONG)r;
}
static HRESULT STDMETHODCALLTYPE st_Read(IDWriteFontFileStream *self,
        const void **fragment, UINT64 offset, UINT64 size, void **ctx) {
    MemStream *s = S(self);
    if (!fragment || !ctx) return E_INVALIDARG;
    if (offset > s->len || size > (UINT64)s->len - offset) {
        *fragment = NULL; *ctx = NULL; return E_FAIL;
    }
    *fragment = (const unsigned char *)s->data + offset;
    *ctx = NULL;
    return S_OK;
}
static void STDMETHODCALLTYPE st_RelFrag(IDWriteFontFileStream *self, void *ctx) {
    (void)self; (void)ctx;
}
static HRESULT STDMETHODCALLTYPE st_Size(IDWriteFontFileStream *self, UINT64 *size) {
    if (!size) return E_INVALIDARG;
    *size = S(self)->len;
    return S_OK;
}

// The loader owns the current blob. The app registers each embedded font once
// and creates its face immediately, so a single-slot loader is sufficient: the
// stream copies the pointer it needs at creation time, and nothing re-reads a
// previous font afterwards.
static const void *g_blob = NULL;
static UINT32 g_blob_len = 0;

static HRESULT STDMETHODCALLTYPE ld_QIF(IDWriteFontFileLoader *self, REFIID riid, void **out) {
    (void)riid; if (!out) return E_INVALIDARG; *out = self; return S_OK;
}
static ULONG STDMETHODCALLTYPE ld_AddRef(IDWriteFontFileLoader *self) {
    return (ULONG)InterlockedIncrement(&L(self)->refs);
}
static ULONG STDMETHODCALLTYPE ld_Release(IDWriteFontFileLoader *self) {
    (void)L(self); return 1;   // static, never freed
}
static HRESULT STDMETHODCALLTYPE ld_CreateStream(IDWriteFontFileLoader *self,
        const void *key, UINT32 key_size, IDWriteFontFileStream **out) {
    (void)self; (void)key; (void)key_size;
    if (!out) return E_INVALIDARG;
    MemStream *s = (MemStream *)calloc(1, sizeof(*s));
    if (!s) return E_OUTOFMEMORY;
    IDWriteFontFileStreamVtbl *vt = (IDWriteFontFileStreamVtbl *)malloc(sizeof(*vt));
    if (!vt) { free(s); return E_OUTOFMEMORY; }
    vt->QueryInterface = st_QIF;
    vt->AddRef = st_AddRef;
    vt->Release = st_Release;
    vt->ReadFileFragment = st_Read;
    vt->ReleaseFileFragment = st_RelFrag;
    vt->GetFileSize = st_Size;
    s->vtbl = vt; s->refs = 1; s->data = g_blob; s->len = g_blob_len;
    *out = (IDWriteFontFileStream *)s;
    return S_OK;
}

static IDWriteFontFileLoaderVtbl g_loader_vtbl = {
    ld_QIF, ld_AddRef, ld_Release, ld_CreateStream
};
static MemLoader g_loader = { &g_loader_vtbl, 1 };

// ---------------------------------------------------------------------------
// Factory and font faces
// ---------------------------------------------------------------------------

struct DwGlyphFont {
    IDWriteFontFace *face;
    UINT16 em;
};

static IDWriteFactory *g_factory = NULL;
static bool g_tried = false;

bool dw_glyph_available(void) {
    if (g_factory) return true;
    if (g_tried) return false;
    g_tried = true;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                                   &k_iid_factory,
                                   (IUnknown **)&g_factory)) || !g_factory) {
        g_factory = NULL;
        return false;
    }
    if (FAILED(IDWriteFactory_RegisterFontFileLoader(g_factory,
              (IDWriteFontFileLoader *)&g_loader))) {
        return false;
    }
    return true;
}

DwGlyphFont *dw_glyph_font_create(const void *ttf, unsigned int len) {
    if (!ttf || !len || !dw_glyph_available()) return NULL;

    g_blob = ttf;
    g_blob_len = (UINT32)len;

    IDWriteFontFile *file = NULL;
    const void *key = ttf;
    if (FAILED(IDWriteFactory_CreateCustomFontFileReference(
            g_factory, &key, (UINT32)sizeof(key),
            (IDWriteFontFileLoader *)&g_loader, &file)) || !file) {
        return NULL;
    }

    BOOL supported = FALSE;
    DWRITE_FONT_FILE_TYPE ftype;
    DWRITE_FONT_FACE_TYPE ctype;
    UINT32 nfaces = 0;
    if (FAILED(IDWriteFontFile_Analyze(file, &supported, &ftype, &ctype, &nfaces)) ||
        !supported || nfaces < 1) {
        IDWriteFontFile_Release(file);
        return NULL;
    }

    IDWriteFontFace *face = NULL;
    if (FAILED(IDWriteFactory_CreateFontFace(g_factory, ctype, 1, &file,
              0, DWRITE_FONT_SIMULATIONS_NONE, &face)) || !face) {
        IDWriteFontFile_Release(file);
        return NULL;
    }
    IDWriteFontFile_Release(file);

    DwGlyphFont *f = (DwGlyphFont *)calloc(1, sizeof(*f));
    if (!f) { IDWriteFontFace_Release(face); return NULL; }
    f->face = face;
    DWRITE_FONT_METRICS fm;
    IDWriteFontFace_GetMetrics(face, &fm);
    f->em = fm.designUnitsPerEm ? fm.designUnitsPerEm : 2048;
    return f;
}

void dw_glyph_font_destroy(DwGlyphFont *f) {
    if (!f) return;
    if (f->face) IDWriteFontFace_Release(f->face);
    free(f);
}

static UINT16 glyph_index(DwGlyphFont *f, unsigned int cp) {
    if (!f || cp > 0x10FFFF) return 0;
    UINT32 c = cp;
    UINT16 g = 0;
    if (FAILED(IDWriteFontFace_GetGlyphIndices(f->face, &c, 1, &g))) return 0;
    return g;
}

float dw_glyph_advance(DwGlyphFont *f, unsigned int cp, float px) {
    if (!f) return 0.f;
    UINT16 g = glyph_index(f, cp);
    if (!g) return 0.f;
    DWRITE_GLYPH_METRICS m;
    if (FAILED(IDWriteFontFace_GetDesignGlyphMetrics(f->face, &g, 1, &m, FALSE)))
        return 0.f;
    return (float)m.advanceWidth * (px / (float)f->em);
}

static void vmetrics(DwGlyphFont *f, float px, float *a, float *d, float *g) {
    DWRITE_FONT_METRICS fm;
    IDWriteFontFace_GetMetrics(f->face, &fm);
    float s = px / (float)f->em;
    if (a) *a = (float)fm.ascent  * s;
    if (d) *d = (float)fm.descent * s;
    if (g) *g = (float)fm.lineGap * s;
}

float dw_glyph_ascent(DwGlyphFont *f, float px) {
    if (!f) return 0.f; float v = 0.f; vmetrics(f, px, &v, NULL, NULL); return v;
}
float dw_glyph_descent(DwGlyphFont *f, float px) {
    if (!f) return 0.f; float v = 0.f; vmetrics(f, px, NULL, &v, NULL); return v;
}
float dw_glyph_line_gap(DwGlyphFont *f, float px) {
    if (!f) return 0.f; float v = 0.f; vmetrics(f, px, NULL, NULL, &v); return v;
}

bool dw_glyph_mask(DwGlyphFont *f, unsigned int cp, float px,
                   unsigned char **out_mask, int *out_w, int *out_h,
                   float *out_offx, float *out_offy) {
    if (!f || !out_mask || !out_w || !out_h) return false;
    *out_mask = NULL; *out_w = 0; *out_h = 0;
    if (out_offx) *out_offx = 0.f;
    if (out_offy) *out_offy = 0.f;

    UINT16 g = glyph_index(f, cp);
    if (!g) return false;

    FLOAT advance = dw_glyph_advance(f, cp, px);
    DWRITE_GLYPH_RUN run;
    memset(&run, 0, sizeof(run));
    run.fontFace = f->face;
    run.fontEmSize = px;
    run.glyphCount = 1;
    run.glyphIndices = &g;
    run.glyphAdvances = &advance;
    run.glyphOffsets = NULL;
    run.isSideways = FALSE;
    run.bidiLevel = 0;

    IDWriteGlyphRunAnalysis *an = NULL;
    if (FAILED(IDWriteFactory_CreateGlyphRunAnalysis(
            g_factory, &run, 1.0f, NULL,
            DWRITE_RENDERING_MODE_GDI_CLASSIC,
            DWRITE_MEASURING_MODE_GDI_CLASSIC,
            0.f, 0.f, &an)) || !an) {
        return false;
    }

    RECT b;
    if (FAILED(IDWriteGlyphRunAnalysis_GetAlphaTextureBounds(
            an, DWRITE_TEXTURE_ALIASED_1x1, &b))) {
        IDWriteGlyphRunAnalysis_Release(an);
        return false;
    }
    int w = b.right - b.left, h = b.bottom - b.top;
    if (w <= 0 || h <= 0) { IDWriteGlyphRunAnalysis_Release(an); return false; }

    unsigned char *buf = (unsigned char *)malloc((size_t)w * (size_t)h);
    if (!buf) { IDWriteGlyphRunAnalysis_Release(an); return false; }

    if (FAILED(IDWriteGlyphRunAnalysis_CreateAlphaTexture(
            an, DWRITE_TEXTURE_ALIASED_1x1, &b, buf, (UINT32)(w * h)))) {
        IDWriteGlyphRunAnalysis_Release(an);
        free(buf);
        return false;
    }
    IDWriteGlyphRunAnalysis_Release(an);

    *out_mask = buf;
    *out_w = w;
    *out_h = h;
    // Bounds are relative to the glyph origin at the baseline: left is an x
    // offset from the pen, and top is negative-up, so negate it for a
    // downward offset from the baseline.
    if (out_offx) *out_offx = (float)b.left;
    if (out_offy) *out_offy = (float)(-b.top);
    return true;
}

#endif // _WIN32
