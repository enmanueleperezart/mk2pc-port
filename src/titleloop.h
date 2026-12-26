// The attract title screen (logo with the lightning) as a seamless looping animation for the main menu.
// Generated from the user's own ROMs by running the arcade headless (make_title_loop): the lightning animation repeats exactly,
// so one period is stored as frame 0 + per-frame pixel diffs (RGB555). Playback needs no emulation (cheap).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "tunit.h"

struct TitleLoop {
    int w = TUnit::W, h = TUnit::H, n = 0, pos = 0, music = 0;
    bool have = false;
    std::vector<uint16_t> cur;
    std::vector<uint8_t> blob; std::vector<uint32_t> off;   // diff k (frame k -> k+1, wrapping) starts at blob[off[k]]

    static void put32(std::vector<uint8_t> &v, uint32_t x) { for (int i = 0; i < 4; i++) v.push_back((uint8_t)(x >> (8 * i))); }
    static uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

    bool load(const std::string &path)
    {
        FILE *f = fopen(path.c_str(), "rb"); if (!f) return false;
        std::vector<uint8_t> d; static uint8_t buf[65536]; size_t r;
        while ((r = fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + r);
        fclose(f);
        if (d.size() < 24 || memcmp(d.data(), "MK2U", 4)) return false;
        w = (int)get32(&d[4]); h = (int)get32(&d[8]); n = (int)get32(&d[12]); music = (int)get32(&d[16]);
        size_t px = (size_t)w * h, p = 20;
        if (w != TUnit::W || h != TUnit::H || n < 2 || n > 2000 || d.size() < p + px * 2) return false;
        first.assign(px, 0);
        for (size_t i = 0; i < px; i++) first[i] = (uint16_t)(d[p + 2 * i] | d[p + 2 * i + 1] << 8);
        p += px * 2;
        blob.assign(d.begin() + p, d.end());
        off.clear(); size_t q = 0;
        for (int k = 0; k < n; k++) {   // walk the diffs once to index them
            off.push_back((uint32_t)q);
            if (q + 4 > blob.size()) return false;
            uint32_t runs = get32(&blob[q]); q += 4;
            for (uint32_t i = 0; i < runs; i++) { if (q + 6 > blob.size()) return false; uint32_t c = blob[q + 4] | blob[q + 5] << 8; q += 6 + c * 2; }
        }
        if (q > blob.size()) return false;
        have = true; reset(); return true;
    }
    void reset() { cur = first; pos = 0; }
    void step()
    {
        if (!have) return;
        const uint8_t *p = &blob[off[pos]]; uint32_t runs = get32(p); p += 4; size_t at = 0;
        for (uint32_t i = 0; i < runs; i++) {
            at += get32(p); uint32_t c = p[4] | p[5] << 8; p += 6;
            for (uint32_t j = 0; j < c; j++, p += 2) cur[at + j] = (uint16_t)(p[0] | p[1] << 8);
            at += c;
        }
        if (++pos >= n) pos = 0;
    }
    void rgba(uint32_t *out) const   // 0xAABBGGRR
    {
        for (size_t i = 0; i < cur.size(); i++) {
            uint16_t c = cur[i]; uint32_t r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31;
            out[i] = 0xff000000u | (b << 3 | b >> 2) << 16 | (g << 3 | g >> 2) << 8 | (r << 3 | r >> 2);
        }
    }
private:
    std::vector<uint16_t> first;
};

namespace titleloop_detail {
struct Tap { int b0 = 0, nb = 0, music = 0; };
inline void hook(void *c, uint16_t v)
{
    Tap *t = (Tap *)c;
    if (t->nb == 0) { t->b0 = v & 255; t->nb = 1; }
    else { int b1 = v & 255; t->nb = 0; if (t->b0 == 0 && b1 != 0) t->music = b1; }
}
// the lightning/logo title: dark picture, red-orange logo in the lower half
inline bool title_like(const uint16_t *f, int w, int h)
{
    long nbT = 0, totT = 0, nbB = 0, totB = 0, red = 0;
    for (int y = 0; y < h; y += 2) {
        bool top = y < 90, bot = y >= 120 && y < 230; if (!top && !bot) continue;
        for (int x = 0; x < w; x += 2) {
            uint16_t c = f[y * w + x]; int r = (c >> 10 & 31) << 3, g = (c >> 5 & 31) << 3, b = (c & 31) << 3;
            bool nb = r + g + b > 60;
            if (top) { totT++; nbT += nb; } else { totB++; nbB += nb; if (nb && r > g * 1.6 && r > 90) red++; }
        }
    }
    double t = (double)nbT / totT, bo = (double)nbB / totB, rd = nbB ? (double)red / nbB : 0;
    return rd > 0.45 && bo > 0.12 && bo < 0.35 && t < 0.21;
}
}

// `t` must be loaded (ROMs, CMOS, DIP switches) and reset. Runs it until the title screen has played, finds one exact animation period
// and writes the loop file image to `out`. Returns false (with `err`) when no title screen showed up.
inline bool make_title_loop(TUnit &t, std::vector<uint8_t> &out, std::string &err, int max_frames = 7000)
{
    using namespace titleloop_detail;
    Tap tap; t.snd_hook = hook; t.snd_ctx = &tap;
    const int W = TUnit::W, H = TUnit::H;
    std::vector<uint32_t> px((size_t)W * H);
    std::vector<std::vector<uint16_t>> run, best; int run_music = 0, best_music = 0; long best_changes = -1;
    auto close_run = [&] {
        if (run.size() >= 100) {
            long ch = 0; for (size_t k = 1; k < run.size(); k++) for (size_t i = 0; i < run[k].size(); i += 3) ch += run[k][i] != run[k - 1][i];
            if (ch > best_changes) { best_changes = ch; best.swap(run); best_music = run_music; }
        }
        run.clear();
    };
    for (int f = 0; f < max_frames; f++) {
        t.in0 = t.in1 = t.in2 = 0xffff; t.run_frame();
        if (f < 2000) continue;
        t.render_rgba(px.data());
        std::vector<uint16_t> fr((size_t)W * H);
        for (size_t i = 0; i < fr.size(); i++) { uint32_t c = px[i]; fr[i] = (uint16_t)(((c & 255) >> 3) << 10 | (((c >> 8) & 255) >> 3) << 5 | ((c >> 16) & 255) >> 3); }
        if (title_like(fr.data(), W, H)) { if (run.empty()) run_music = tap.music; run.push_back(std::move(fr)); }
        else if (!run.empty()) { close_run(); if (best_changes > 5000 && f > 3600) break; }
    }
    close_run();
    t.snd_hook = nullptr;
    if (best.size() < 100) { err = "no se encontro la pantalla de titulo"; return false; }
    // an exact repeat of the animation: frame a == frame a+P
    int ba = -1, bp = -1; long bd = 1L << 60; const size_t m = best.size(), px_n = (size_t)W * H;
    for (size_t a = 0; a + 60 < m && bd > 0; a++)
        for (size_t p = 60; p <= 300 && a + p < m; p++) {
            long d = 0; const uint16_t *x = best[a].data(), *y = best[a + p].data();
            for (size_t i = 0; i < px_n && d < bd; i++) d += x[i] != y[i];
            if (d < bd) { bd = d; ba = (int)a; bp = (int)p; if (d == 0) break; }
        }
    if (ba < 0) { err = "no se encontro un bucle"; return false; }
    out.assign({'M', 'K', '2', 'U'});
    TitleLoop::put32(out, W); TitleLoop::put32(out, H); TitleLoop::put32(out, (uint32_t)bp); TitleLoop::put32(out, (uint32_t)best_music);
    for (size_t i = 0; i < px_n; i++) { out.push_back(best[ba][i] & 255); out.push_back(best[ba][i] >> 8); }
    for (int k = 0; k < bp; k++) {   // diff k -> k+1 (the last one wraps to the first frame)
        const std::vector<uint16_t> &A = best[ba + k], &B = (k + 1 < bp) ? best[ba + k + 1] : best[ba];
        std::vector<uint8_t> runs; uint32_t nruns = 0; size_t i = 0, last = 0;
        while (i < px_n) {
            if (A[i] == B[i]) { i++; continue; }
            size_t s = i, e = i;
            while (e < px_n && e - s < 60000) {   // extend while changed pixels are close together
                if (A[e] != B[e]) { e++; continue; }
                size_t g = e; while (g < px_n && A[g] == B[g] && g - e < 8) g++;
                if (g < px_n && A[g] != B[g] && g - e < 8) e = g; else break;
            }
            TitleLoop::put32(runs, (uint32_t)(s - last)); runs.push_back((uint8_t)((e - s) & 255)); runs.push_back((uint8_t)((e - s) >> 8));
            for (size_t j = s; j < e; j++) { runs.push_back(B[j] & 255); runs.push_back(B[j] >> 8); }
            nruns++; last = e; i = e;
        }
        TitleLoop::put32(out, nruns); out.insert(out.end(), runs.begin(), runs.end());
    }
    return true;
}
