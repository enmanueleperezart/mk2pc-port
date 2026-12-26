#include <string.h>
// See blitter.h for provenance.
#include "blitter.h"

static const uint32_t XPOSMASK = 0x3ff;
static const uint32_t YPOSMASK = 0x1ff;

// the graphics ROM is read at any byte offset: memcpy gives a safe (and fast) unaligned 16-bit load on every CPU
static inline uint16_t rd16u(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
template <int BitsPerPixel, bool XFlip, bool Skip, bool Scale, int Zero, int NonZero>
static void draw(const DmaState &s, uint16_t *vram)
{
#define EXTRACTGEN(m) ((rd16u(&base[o >> 3]) >> (o & 7)) & (m))
    const int height = s.height << 8;
    const uint8_t *const base = s.gfxrom;
    uint32_t offset = s.offset;
    uint16_t pal = s.palette;
    uint16_t color = pal | s.color;
    int sy = s.ypos;
    int iy = 0;
    int ty;
    const int mask = (1 << BitsPerPixel) - 1;
    const int xstep = Scale ? s.xstep : 0x100;

    while (iy < height)
    {
        const int startskip = s.startskip << 8;
        int endskip = s.endskip << 8;
        int width = s.width << 8;
        int sx = s.xpos;
        int ix = 0;
        int tx;
        uint32_t o = offset;
        int pre = 0, post = 0;
        uint16_t *d;

        if (Skip)
        {
            const uint8_t value = EXTRACTGEN(0xff);
            o += 8;
            pre = (value & 0x0f) << (s.preskip + 8);
            tx = pre / xstep;
            if (XFlip) sx = (sx - tx) & XPOSMASK; else sx = (sx + tx) & XPOSMASK;
            ix += tx * xstep;
            post = ((value >> 4) & 0x0f) << (s.postskip + 8);
            width -= post;
            endskip -= post;
        }

        if (sy < s.topclip || sy > s.botclip)
            goto clipy;

        if (ix < startskip)
        {
            tx = ((startskip - ix) / xstep) * xstep;
            ix += tx;
            o += (tx >> 8) * BitsPerPixel;
        }

        if ((width >> 8) > s.width - s.endskip)
            width = (s.width - s.endskip) << 8;

        d = &vram[sy * 512];

        if (!Scale)
        {
            // fast path: no scaling. Work out the visible run of this row once (clipping, no X wrap-around) and draw it in a tight loop
            const int n = ix < width ? ((width - ix + 0xff) >> 8) : 0;
            if (n <= 0) goto clipy;
            if (Zero == PIXEL_SKIP && NonZero == PIXEL_SKIP) goto clipy;
            const int step = XFlip ? -1 : 1;
            const int last = sx + step * (n - 1);
            if (last >= 0 && last <= (int)XPOSMASK)
            {
                int kmin = 0, kmax = n - 1;
                if (!XFlip) { if (s.leftclip - sx > kmin) kmin = s.leftclip - sx; if (s.rightclip - sx < kmax) kmax = s.rightclip - sx; }
                else        { if (sx - s.rightclip > kmin) kmin = sx - s.rightclip; if (sx - s.leftclip < kmax) kmax = sx - s.leftclip; }
                if (kmin <= kmax)
                {
                    uint16_t *dp = d + sx + step * kmin;
                    uint32_t ob = o + (uint32_t)kmin * BitsPerPixel;
                    const int cnt = kmax - kmin + 1;
                    if (Zero == NonZero)
                    {
                        if (Zero == PIXEL_COLOR)
                        {
                            if (s.shadow) for (int k = 0; k < cnt; k++, dp += step) *dp |= 0x8000;
                            else          for (int k = 0; k < cnt; k++, dp += step) *dp = color;
                        }
                        else if (Zero == PIXEL_COPY)
                        {
                            if (BitsPerPixel == 8 && (ob & 7) == 0)
                            {
                                const uint8_t *sp = base + (ob >> 3);
                                for (int k = 0; k < cnt; k++, dp += step) *dp = sp[k] | pal;
                            }
                            else for (int k = 0; k < cnt; k++, dp += step, ob += BitsPerPixel) *dp = ((rd16u(&base[ob >> 3]) >> (ob & 7)) & mask) | pal;
                        }
                    }
                    else if (BitsPerPixel == 8 && (ob & 7) == 0)
                    {
                        const uint8_t *sp = base + (ob >> 3);
                        for (int k = 0; k < cnt; k++, dp += step)
                        {
                            int pixel = sp[k];
                            if (pixel) { if (NonZero == PIXEL_COLOR) { if (s.shadow) *dp |= 0x8000; else *dp = color; } else if (NonZero == PIXEL_COPY) *dp = pixel | pal; }
                            else       { if (Zero == PIXEL_COLOR) *dp = color; else if (Zero == PIXEL_COPY) *dp = pal; }
                        }
                    }
                    else
                    {
                        for (int k = 0; k < cnt; k++, dp += step, ob += BitsPerPixel)
                        {
                            int pixel = ((rd16u(&base[ob >> 3]) >> (ob & 7)) & mask);
                            if (pixel) { if (NonZero == PIXEL_COLOR) { if (s.shadow) *dp |= 0x8000; else *dp = color; } else if (NonZero == PIXEL_COPY) *dp = pixel | pal; }
                            else       { if (Zero == PIXEL_COLOR) *dp = color; else if (Zero == PIXEL_COPY) *dp = pal; }
                        }
                    }
                }
                goto clipy;
            }
        }

        while (ix < width)
        {
            if (sx >= s.leftclip && sx <= s.rightclip)
            {
                if (Zero == NonZero)
                {
                    if (Zero == PIXEL_COLOR) { if (s.shadow) d[sx] |= 0x8000; else d[sx] = color; }
                    else if (Zero == PIXEL_COPY) d[sx] = (EXTRACTGEN(mask)) | pal;
                }
                else
                {
                    int pixel = (EXTRACTGEN(mask));
                    if (pixel)
                    {
                        if (NonZero == PIXEL_COLOR) { if (s.shadow) d[sx] |= 0x8000; else d[sx] = color; }
                        else if (NonZero == PIXEL_COPY) d[sx] = pixel | pal;
                    }
                    else
                    {
                        if (Zero == PIXEL_COLOR) d[sx] = color;
                        else if (Zero == PIXEL_COPY) d[sx] = pal;
                    }
                }
            }

            if (XFlip) sx = (sx - 1) & XPOSMASK; else sx = (sx + 1) & XPOSMASK;

            if (!Scale)
            {
                ix += 0x100;
                o += BitsPerPixel;
            }
            else
            {
                tx = ix >> 8;
                ix += xstep;
                tx = (ix >> 8) - tx;
                o += BitsPerPixel * tx;
            }
        }

    clipy:
        if (s.yflip) sy = (sy - 1) & YPOSMASK; else sy = (sy + 1) & YPOSMASK;
        if (!Scale)
        {
            iy += 0x100;
            width = s.width;
            if (Skip)
            {
                offset += 8;
                width -= (pre + post) >> 8;
                if (width > 0) offset += width * BitsPerPixel;
            }
            else
            {
                offset += width * BitsPerPixel;
            }
        }
        else
        {
            ty = iy >> 8;
            iy += s.ystep;
            ty = (iy >> 8) - ty;
            if (!Skip)
            {
                offset += ty * s.width * BitsPerPixel;
            }
            else if (ty--)
            {
                o = offset + 8;
                width = s.width - ((pre + post) >> 8);
                if (width > 0) o += width * BitsPerPixel;
                while (ty--)
                {
                    const uint8_t value = EXTRACTGEN(0xff);
                    o += 8;
                    pre = (value & 0x0f) << s.preskip;
                    post = ((value >> 4) & 0x0f) << s.postskip;
                    width = s.width - pre - post;
                    if (width > 0) o += width * BitsPerPixel;
                }
                offset = o;
            }
        }
    }
#undef EXTRACTGEN
}

template <int Bpp, bool XF, bool SK, bool SC, int Z>
static void dispatch_nz(const DmaState &s, uint16_t *v, int nz)
{
    switch (nz) {
        case PIXEL_SKIP:  draw<Bpp, XF, SK, SC, Z, PIXEL_SKIP>(s, v); break;
        case PIXEL_COLOR: draw<Bpp, XF, SK, SC, Z, PIXEL_COLOR>(s, v); break;
        default:          draw<Bpp, XF, SK, SC, Z, PIXEL_COPY>(s, v); break;
    }
}
template <int Bpp, bool XF, bool SK, bool SC>
static void dispatch_z(const DmaState &s, uint16_t *v, int z, int nz)
{
    switch (z) {
        case PIXEL_SKIP:  dispatch_nz<Bpp, XF, SK, SC, PIXEL_SKIP>(s, v, nz); break;
        case PIXEL_COLOR: dispatch_nz<Bpp, XF, SK, SC, PIXEL_COLOR>(s, v, nz); break;
        default:          dispatch_nz<Bpp, XF, SK, SC, PIXEL_COPY>(s, v, nz); break;
    }
}
template <int Bpp>
static void dispatch_flags(const DmaState &s, uint16_t *v, bool xf, bool sk, bool sc, int z, int nz)
{
    if (xf) {
        if (sk) { if (sc) dispatch_z<Bpp, true, true, true>(s, v, z, nz); else dispatch_z<Bpp, true, true, false>(s, v, z, nz); }
        else    { if (sc) dispatch_z<Bpp, true, false, true>(s, v, z, nz); else dispatch_z<Bpp, true, false, false>(s, v, z, nz); }
    } else {
        if (sk) { if (sc) dispatch_z<Bpp, false, true, true>(s, v, z, nz); else dispatch_z<Bpp, false, true, false>(s, v, z, nz); }
        else    { if (sc) dispatch_z<Bpp, false, false, true>(s, v, z, nz); else dispatch_z<Bpp, false, false, false>(s, v, z, nz); }
    }
}

void dma_draw(const DmaState &st, uint16_t *vram, int bpp, bool xflip, bool skip, bool scale, int zero, int nonzero)
{
    switch (bpp & 7) {
        case 0: dispatch_flags<8>(st, vram, xflip, skip, scale, zero, nonzero); break;
        case 1: dispatch_flags<1>(st, vram, xflip, skip, scale, zero, nonzero); break;
        case 2: dispatch_flags<2>(st, vram, xflip, skip, scale, zero, nonzero); break;
        case 3: dispatch_flags<3>(st, vram, xflip, skip, scale, zero, nonzero); break;
        case 4: dispatch_flags<4>(st, vram, xflip, skip, scale, zero, nonzero); break;
        case 5: dispatch_flags<5>(st, vram, xflip, skip, scale, zero, nonzero); break;
        case 6: dispatch_flags<6>(st, vram, xflip, skip, scale, zero, nonzero); break;
        default: dispatch_flags<7>(st, vram, xflip, skip, scale, zero, nonzero); break;
    }
}
