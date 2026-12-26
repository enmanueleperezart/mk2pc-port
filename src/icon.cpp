#include "icon.h"
#include "tunit.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>

bool icon_capture_art(const std::string &romdir, const std::string &cmos, Image &out)
{
    TUnit *t = new TUnit; std::string e;
    if (!t->load_roms(romdir, e)) { delete t; return false; }
    t->audio_on = false; t->dsw = 0xfc8d; t->reset(); t->load_cmos(cmos);
    for (int f = 0; f <= 400; f++) {
        t->in0 = t->in1 = t->in2 = 0xffff;
        if (f >= 60 && f < 64) t->in1 &= ~0x0003;                              // two coins
        if (f >= 150 && f < 154) t->in1 &= ~0x0024;                            // both STARTs: the "BATTLE" screen only exists for two players
        auto tap = [&](int a, int m) { if (f >= a && f < a + 5) t->in0 &= ~m; };
        tap(190, 0x02); tap(205, 0x02); tap(220, 0x08); tap(235, 0x08);        // cursor to Scorpion
        tap(255, 0x10); tap(255, 0x1000);
        t->run_frame();
    }
    const bool ok = t->ram_data()[0x6028] == 10;                               // fighter id 10 = Scorpion
    std::vector<uint32_t> px((size_t)TUnit::W * TUnit::H); t->render_rgba(px.data());
    const int X0 = 53, Y0 = 50, N = ICON_ART;
    out.w = out.h = N; out.px.resize((size_t)N * N);
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) out.px[(size_t)y * N + x] = px[(size_t)(Y0 + y) * TUnit::W + X0 + x] | 0xff000000u;
    delete t;
    return ok;
}

// Same look as the icons of the CPS2 ports: everything on one grid of square pixels (6x6 at 1024): a dark outline of 3, a line of 2 that fades from
// cream to bronze, stepped round corners, and the picture (ICON_ART x ICON_ART) at its native size, one picture pixel per grid pixel.
Image icon_compose(const Image &art)
{
    const int S = 1024, P = 6, B = ICON_ART + 10, M = (S - B * P) / 2;         // body: 138 pixels = 828, Apple's icon grid
    Image im; im.w = im.h = S; im.px.assign((size_t)S * S, 0);
    if (art.w < ICON_ART || art.h < ICON_ART) return im;
    auto inside = [&](int x, int y, int in, float r) {                         // rounded square shrunk by `in` pixels
        const float h = B / 2.f - in, qx = fabsf(x + .5f - B / 2.f) - (h - r), qy = fabsf(y + .5f - B / 2.f) - (h - r);
        const float ax = std::max(qx, 0.f), ay = std::max(qy, 0.f);
        return qx <= r && qy <= r && ax * ax + ay * ay <= r * r;
    };
    auto rgb = [](float r, float g, float b) { return 0xff000000u | (uint32_t)b << 16 | (uint32_t)g << 8 | (uint32_t)r; };
    auto line = [&](int y) {                                                   // the inner line, in steps like a palette ramp
        static const float K[4][4] = {{0, 255, 243, 184}, {.22f, 252, 198, 84}, {.62f, 222, 138, 36}, {1, 124, 58, 14}};
        const float t = floorf(y / (float)(B - 1) * 23) / 22.f; int k = 0; while (k < 2 && t > K[k + 1][0]) k++;
        const float u = std::min(1.f, (t - K[k][0]) / (K[k + 1][0] - K[k][0]));
        return rgb(K[k][1] + (K[k + 1][1] - K[k][1]) * u, K[k][2] + (K[k + 1][2] - K[k][2]) * u, K[k][3] + (K[k + 1][3] - K[k][3]) * u);
    };
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
        const int gx = (x - M + P * 100) / P - 100, gy = (y - M + P * 100) / P - 100;
        uint32_t &o = im.px[(size_t)y * S + x];
        if (!inside(gx, gy, 0, 26)) {                                          // soft shadow
            const float h = B * P / 2.f, r = 26 * P, qx = fabsf(x - S / 2.f) - (h - r), qy = fabsf(y - 10 - S / 2.f) - (h - r), ax = std::max(qx, 0.f), ay = std::max(qy, 0.f);
            const float d = sqrtf(ax * ax + ay * ay) + std::min(std::max(qx, qy), 0.f) - r, a = std::max(0.f, 1 - std::max(d, 0.f) / 30);
            o = (uint32_t)(a * a * 90) << 24;
        } else if (!inside(gx, gy, 3, 23)) o = rgb(20, 10, 36);
        else if (!inside(gx, gy, 5, 21)) o = line(gy);
        else o = art.px[(size_t)(gy - 5) * art.w + gx - 5] | 0xff000000u;
    }
    return im;
}

Image icon_resize(const Image &s, int S)
{
    if (s.w == S) return s;
    Image o; o.w = o.h = S; o.px.resize((size_t)S * S);
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
        const int x0 = x * s.w / S, x1 = std::max(x0 + 1, (x + 1) * s.w / S), y0 = y * s.h / S, y1 = std::max(y0 + 1, (y + 1) * s.h / S);
        double c[4] = {}; int n = 0;
        for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) { const uint32_t p = s.px[(size_t)j * s.w + i]; const double a = p >> 24; for (int q = 0; q < 3; q++) c[q] += a * (p >> (8 * q) & 255); c[3] += a; n++; }
        uint32_t v = (uint32_t)lround(c[3] / n) << 24;
        if (c[3] > 0) for (int q = 0; q < 3; q++) v |= (uint32_t)lround(c[q] / c[3]) << (8 * q);
        o.px[(size_t)y * S + x] = v;
    }
    return o;
}

bool icon_save_icns(const std::string &path, const Image &full)
{
    static const struct { const char *id; int s; } T[] = {{"icp4", 16}, {"icp5", 32}, {"ic11", 32}, {"ic12", 64}, {"ic07", 128}, {"ic13", 256}, {"ic08", 256}, {"ic14", 512}, {"ic09", 512}, {"ic10", 1024}};
    std::vector<uint8_t> out = {'i', 'c', 'n', 's', 0, 0, 0, 0};
    auto be = [&](size_t at, uint32_t v) { for (int i = 0; i < 4; i++) out[at + i] = (uint8_t)(v >> (24 - 8 * i)); };
    const std::string tmp = path + ".tmp.png";
    for (auto &e : T) {
        if (!png_save(tmp, icon_resize(full, e.s))) return false;
        std::vector<uint8_t> d; FILE *f = fopen(tmp.c_str(), "rb"); if (!f) return false;
        uint8_t b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) d.insert(d.end(), b, b + n); fclose(f);
        const size_t at = out.size(); out.insert(out.end(), e.id, e.id + 4); out.insert(out.end(), 4, 0); be(at + 4, (uint32_t)d.size() + 8);
        out.insert(out.end(), d.begin(), d.end());
    }
    remove(tmp.c_str()); be(4, (uint32_t)out.size());
    FILE *f = fopen(path.c_str(), "wb"); if (!f) return false;
    const bool ok = fwrite(out.data(), 1, out.size(), f) == out.size();
    return fclose(f) == 0 && ok;
}
