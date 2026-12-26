// Midway T-Unit DMA blitter. Algorithm ported from MAME's midtunit_v.cpp (BSD-3-Clause,
// Alex Pasadyn, Zsolt Vasvari, Aaron Giles), reorganised as plain C++.
#pragma once
#include <stdint.h>

struct DmaState {
    const uint8_t *gfxrom;
    uint32_t offset;     // source offset in bits
    int32_t xpos, ypos, width, height;
    uint16_t palette, color;
    uint8_t yflip, preskip, postskip;
    int32_t topclip, botclip, leftclip, rightclip;
    int32_t startskip, endskip;
    int32_t xstep, ystep;
    bool shadow = false;  // COLOR writes only flag the pixel (bit 15) instead of replacing it
};

enum { PIXEL_SKIP = 0, PIXEL_COLOR = 1, PIXEL_COPY = 2 };

// Draw one sprite into `vram` (uint16 entries, 512 per row, low byte = pixel, high byte = palette).
void dma_draw(const DmaState &st, uint16_t *vram, int bpp, bool xflip, bool skip, bool scale, int zero, int nonzero);
