// Captures, for each of the 12 fighters, what the Color Edit screen needs: the fighter's palette (block 2 = player 1), which entries its sprites
// really use, the idle animation of the fighter (palette-index frames, so it can be recoloured live) and the character-select portrait.
// Runs the game headless from the user's own ROM (see romdata.h).
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>
#include <functional>
#include "tunit.h"
#include "romdata.h"
#include "titleloop.h"

namespace {
static const int GRID_ID[12] = {1, 0, 2, 9, 8, 6, 4, 11, 5, 3, 10, 7};   // select grid order (left->right, top->bottom) -> arcade fighter id
static const char *GRID_NAME[12] = {"LIU KANG", "KUNG LAO", "JOHNNY CAGE", "REPTILE", "SUB-ZERO", "SHANG TSUNG", "KITANA", "JAX", "MILEENA", "BARAKA", "SCORPION", "RAIDEN"};

static void put16(std::vector<uint8_t> &v, uint16_t x) { v.push_back(x & 255); v.push_back(x >> 8); }

// Which palette entries a fighter's sprites really use: seen over a normal one-player fight (idle, hits, attacks of the CPU opponent).
static void used_entries(const char *romdir, const char *cmos, int g, std::vector<uint16_t> &used)
{
    TUnit *t = new TUnit; std::string err;
    if (!t->load_roms(romdir, err)) { delete t; return; }
    t->reset(); t->load_cmos(cmos); t->dsw = 0xfc8d; t->audio_on = false;
    const int row = g / 4, col = g % 4;
    std::vector<uint16_t> idx(TUnit::W * TUnit::H);
    int fight_f = -1;
    for (int f = 0; f < 3000; f++) {
        t->in0 = t->in1 = t->in2 = 0xffff;
        uint16_t *r = t->ram_data();
        if (f >= 402 && f < 406) t->in1 &= ~0x0001;
        if (f >= 452 && f < 456) t->in1 &= ~0x0004;
        int base = 560, nmoves = col + row;
        if (f >= base && f < base + nmoves * 14) { int k = (f - base) / 14, ph = (f - base) % 14; if (ph < 3) t->in0 &= (k < col) ? ~0x08 : ~0x02; }
        int sel = base + nmoves * 14 + 20;
        if (f >= sel && f < sel + 4) t->in0 &= ~0x10;
        if (r[0x601f] == 1 && r[0x5e50] == 0 && r[0x5e44] == 0 && f > sel + 10 && (f % 10) < 3) { t->in1 &= ~0x0004; t->in0 &= ~0x0070; }
        t->run_frame();
        if (fight_f < 0 && r[0x601f] == 1 && r[0x5e50] >= 160 && r[0x5e44] >= 160 && f > sel + 40) fight_f = f;
        if (fight_f >= 0 && f >= fight_f + 60 && f < fight_f + 360) {
            t->render_indices(idx.data());
            for (int i = 0; i < TUnit::W * TUnit::H; i++) if ((idx[i] >> 8) == 2) used[idx[i] & 255] = 1;
        }
        if (fight_f >= 0 && f >= fight_f + 360) break;
    }
    delete t;
}

}

bool make_fighter_colors(const std::string &romdir, const std::string &cmos, std::vector<uint8_t> &result, const std::function<void(int, int)> &progress)
{
    std::vector<uint8_t> out = {'M', 'K', '2', 'D'}; put16(out, 12);
    // ---- select-screen portraits (cell 0 is read after moving the cursor off it: the selected cell shows the player marker) ----
    const int PW = 55, PH = 70;
    std::vector<std::vector<uint16_t>> portrait(12, std::vector<uint16_t>(PW * PH));
    {
        TUnit *t = new TUnit; std::string err;
        if (!t->load_roms(romdir.c_str(), err)) { fprintf(stderr, "%s\n", err.c_str()); return false; }
        t->reset(); t->load_cmos(cmos.c_str()); t->dsw = 0xfc8d; t->audio_on = false;
        std::vector<uint32_t> rgba(TUnit::W * TUnit::H);
        auto grab = [&](int g) {
            t->render_rgba(rgba.data());
            int c = g % 4, r = g / 4, x0 = 83 + 60 * c, y0 = 24 + 75 * r;
            for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) {
                uint32_t v = rgba[(y0 + y) * TUnit::W + x0 + x];
                portrait[g][y * PW + x] = (uint16_t)(((v & 255) >> 3) << 10 | (((v >> 8) & 255) >> 3) << 5 | ((v >> 16) & 255) >> 3);
            }
        };
        for (int f = 0; f <= 620; f++) {
            t->in0 = t->in1 = t->in2 = 0xffff;
            if (f >= 402 && f < 406) t->in1 &= ~0x0001;
            if (f >= 452 && f < 456) t->in1 &= ~0x0004;
            if (f >= 561 && f < 564) t->in0 &= ~0x08;     // cursor one cell to the right
            t->run_frame();
            if (f == 560) for (int g = 1; g < 12; g++) grab(g);
            if (f == 620) grab(0);
        }
        delete t;
    }
    for (int g = 0; g < 12; g++) {
        if (progress) progress(g, 12);
        TUnit *t = new TUnit; std::string err;
        if (!t->load_roms(romdir.c_str(), err)) { fprintf(stderr, "%s\n", err.c_str()); return false; }
        t->reset(); t->load_cmos(cmos.c_str()); t->dsw = 0xfc8d; t->audio_on = false;
        const int row = g / 4, col = g % 4;
        std::vector<uint16_t> idx(TUnit::W * TUnit::H), used(256, 0), pv(TUnit::W * TUnit::H, 0);
        used_entries(romdir.c_str(), cmos.c_str(), g, used);
        int fight_f = -1; int step = 0, moves_done = 0;
        int x0 = 999, y0 = 999, x1 = -1, y1 = -1;
        std::vector<std::vector<uint16_t>> seq;   // idle animation: one palette-index frame per game frame
        bool seq_open = true;
        for (int f = 0; f < 3000; f++) {
            t->in0 = t->in1 = t->in2 = 0xffff;
            uint16_t *r = t->ram_data();
            if (f >= 402 && f < 406) t->in1 &= ~0x0003;      // coins for both players
            if (f >= 452 && f < 456) t->in1 &= ~0x0024;      // START 1 + START 2: a two-player game, so nobody attacks the fighter while its idle is captured
            // cursor: 'col' x right, 'row' x down, then HP; each press 3 frames, 14 frames apart, starting once the select screen is up
            int base = 560;
            int nmoves = col + row;
            if (f >= base && f < base + nmoves * 14) {
                int k = (f - base) / 14, ph = (f - base) % 14;
                if (ph < 3) t->in0 &= (k < col) ? ~0x08 : ~0x02;
            }
            int sel = base + nmoves * 14 + 20;
            if (f >= sel && f < sel + 4) t->in0 &= ~(0x10 | 0x1000);   // P1 and P2 confirm (P2 picks whatever its cursor is on)
            if (r[0x601f] == 1 && r[0x5e50] == 0 && r[0x5e44] == 0 && f > sel + 10 && (f % 10) < 3) { t->in1 &= ~0x0004; t->in0 &= ~0x0070; }   // skip the Battle Plan
            t->run_frame();
            if (fight_f < 0 && r[0x601f] == 1 && r[0x5e50] >= 160 && r[0x5e44] >= 160 && f > sel + 40) fight_f = f;
            if (fight_f >= 0 && f >= fight_f + 60 && f < fight_f + 360) {
                t->render_indices(idx.data());
                const uint16_t *pal = t->pal_data();
                for (int i = 0; i < TUnit::W * TUnit::H; i++) if ((idx[i] >> 8) == 2) used[idx[i] & 255] = 1;
                (void)pal;
            }
            if (fight_f >= 0 && f == fight_f + 80) t->fighter_only = true;   // from here on only the fighter is drawn: nothing of the stage can hide part of it
            if (fight_f >= 0 && f >= fight_f + 90 && seq_open) {   // idle animation, once the life bars have refilled (stops if the fighter gets hit)
                if (r[0x5e50] < 160 || (int)seq.size() >= 600) { seq_open = false; if (r[0x5e50] < 160) seq.resize(seq.size() > 10 ? seq.size() - 10 : 0); }   // the hit reaction starts a few frames before the life bar moves
                else {
                    t->render_indices(idx.data());
                    std::vector<uint16_t> fr(TUnit::W * TUnit::H, 0);
                    for (int i = 0; i < TUnit::W * TUnit::H; i++) if ((idx[i] >> 8) == 2) fr[i] = (idx[i] & 255) + 1;
                    seq.push_back(std::move(fr));
                }
            }
            if (fight_f >= 0 && f >= fight_f + 360 && !seq_open) break;
            if (fight_f >= 0 && f >= fight_f + 700) break;
        }
        const uint16_t *pal = t->pal_data();
        int id = t->ram_data()[0x6b38];
        if (0) printf("grid %d (%s): P1 id=%d P2 id=%d fight at %d bbox=%d,%d..%d,%d\n", g, GRID_NAME[g], t->ram_data()[0x6028], t->ram_data()[0x60e5], fight_f, x0, y0, x1, y1);
        out.push_back((uint8_t)GRID_ID[g]);
        for (int i = 0; i < 256; i++) put16(out, pal[2 * 256 + i]);
        for (int i = 0; i < 256; i++) out.push_back(used[i]);
        // loop length: the first later frame from which the sequence repeats the start for at least 24 frames
        // The idle loop is the smallest period p such that, from some frame on (S0), the whole capture repeats every p frames (the first
        // frames are the round intro, which does not repeat).
        int n = (int)seq.size(), P = 0, S0 = 0;
        std::vector<uint64_t> hs(n);
        for (int k = 0; k < n; k++) { uint64_t h = 1469598103934665603ull; for (uint16_t v : seq[k]) h = (h ^ v) * 1099511628211ull; hs[k] = h; }
        for (int p = 1; p + 24 <= n && !P; p++) {      // everything after S0 must repeat with period p (checked over the whole capture)
            int last = -1; for (int k = 0; k + p < n; k++) if (hs[k] != hs[k + p]) last = k;
            if (n - p - (last + 1) >= 24) { P = p; S0 = last + 1; }
        }
        if (!P) { fprintf(stderr, "WARNING: no idle loop found for grid %d (%d frames)\n", g, n); P = n > 0 ? n : 1; S0 = 0; }
        if (0) printf("   idle: %d captured frames, loop starts at %d, period %d\n", n, S0, P);
        // merge equal consecutive frames -> (duration, frame)
        struct Fr { int dur, x0, y0, x1, y1; const std::vector<uint16_t> *px; int outy = 0; };
        std::vector<Fr> frs;
        for (int k = S0; k < S0 + P && k < n; k++) {
            if (!frs.empty() && *frs.back().px == seq[k]) { frs.back().dur++; continue; }
            Fr q{1, 999, 999, -1, -1, &seq[k], 0};
            for (int y = 0; y < TUnit::H; y++) for (int x = 0; x < TUnit::W; x++) if (seq[k][y * TUnit::W + x]) { q.x0 = std::min(q.x0, x); q.x1 = std::max(q.x1, x); q.y0 = std::min(q.y0, y); q.y1 = std::max(q.y1, y); }
            frs.push_back(q);
        }
        // Some stages slide the whole picture vertically during the loop (the fighter looks like it sinks and rises): the feet of an idle
        // fighter stay on the floor, so every frame is aligned to the most common bottom edge.
        {
            std::map<int, int> hist; for (auto &q : frs) if (q.y1 >= 0) hist[q.y1] += q.dur;
            int mb = -1, mc = -1; for (auto &kv : hist) if (kv.second > mc) { mc = kv.second; mb = kv.first; }
            for (auto &q : frs) q.outy = q.y1 >= 0 ? q.y0 - (q.y1 - mb) : 0;
        }
        int ux0 = 999, uy0 = 999, ux1 = -1, uy1 = -1;
        for (auto &q : frs) if (q.x1 >= 0) { ux0 = std::min(ux0, q.x0); uy0 = std::min(uy0, q.outy); ux1 = std::max(ux1, q.x1); uy1 = std::max(uy1, q.outy + q.y1 - q.y0); }
        if (0) printf("   idle: %d captured frames, loop %d, %zu distinct poses, union %dx%d\n", n, P, frs.size(), ux1 - ux0 + 1, uy1 - uy0 + 1);
        for (int i = 0; i < PW * PH; i++) put16(out, portrait[g][i]);
        put16(out, (uint16_t)frs.size());
        for (auto &q : frs) {
            if (q.x1 < 0) { q.x0 = q.y0 = 0; q.x1 = q.y1 = -1; }
            put16(out, q.dur); put16(out, q.x0); put16(out, q.outy); put16(out, q.x1 - q.x0 + 1); put16(out, q.y1 - q.y0 + 1);
            std::vector<uint16_t> words;   // 0x8000|n = n transparent pixels, otherwise palette index + 1
            for (int y = q.y0; y <= q.y1; y++) for (int x = q.x0; x <= q.x1; x++) {
                uint16_t v = (*q.px)[y * TUnit::W + x];
                if (v == 0 && !words.empty() && (words.back() & 0x8000) && (words.back() & 0x7fff) < 0x7fff) words.back()++;
                else words.push_back(v == 0 ? 0x8001 : v);
            }
            put16(out, (uint16_t)words.size() & 0xffff); put16(out, (uint16_t)(words.size() >> 16));
            for (uint16_t wv : words) put16(out, wv);
        }
        delete t;
    }
    result = std::move(out);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// A valid CMOS (the arcade's settings memory) made by the game itself: boot from a blank one, acknowledge the "CMOS error" screen and let it write its defaults.
bool make_cmos(const std::string &romdir, const std::string &path)
{
    TUnit *t = new TUnit; std::string e;
    if (!t->load_roms(romdir, e)) { delete t; return false; }
    t->reset(); t->audio_on = false; t->dsw = 0xfc8d;
    for (int f = 0; f < 1500; f++) {
        t->in0 = t->in1 = t->in2 = 0xffff;
        if (f >= 700 && f < 704) t->in0 &= ~0x10;
        t->run_frame();
    }
    bool ok = t->save_cmos(path);
    delete t;
    return ok;
}

bool make_title_loop_file(const std::string &romdir, const std::string &cmos, std::vector<uint8_t> &out)
{
    TUnit *t = new TUnit; std::string err;
    if (!t->load_roms(romdir, err)) { delete t; return false; }
    t->load_cmos(cmos); t->reset(); t->dsw = 0xf48d; t->audio_on = false;
    bool ok = make_title_loop(*t, out, err);
    delete t;
    return ok;
}

// The wall of the "BATTLE" screen: the borders, with their cracks, are kept; the middle (portraits, texts) is covered with small pieces of the plain stone of the
// right side, placed at random and blended at the edges.
static std::vector<uint16_t> stone_wall(TUnit *t)
{
    const int W = TUnit::W, H = TUnit::H; std::vector<uint16_t> ix((size_t)W * H), in((size_t)W * H), out; t->render_indices(ix.data());
    for (size_t i = 0; i < in.size(); i++) in[i] = t->pal_data()[ix[i] & 0x7fff];
    std::vector<float> acc((size_t)W * H * 3, 0.f), w((size_t)W * H, 0.f); uint32_t seed = 12345;
    auto rnd = [&](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % (uint32_t)n); };
    const int P = 24, STEP = 18, CX = 351, CW = 47, CY = 152, CH = 88;                  // plain stone: 47 x 88 pixels
    for (int y = -4; y < H; y += STEP) for (int x = -4; x < W; x += STEP) {
        const int sx = CX + rnd(CW - P), sy = CY + rnd(CH - P); const bool fl = rnd(2) != 0;
        for (int j = 0; j < P; j++) for (int i = 0; i < P; i++) {
            const int X = x + i, Y = y + j; if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
            auto edge = [&](int k) { return k < P - STEP ? (k + 1) / (float)(P - STEP + 1) : k >= STEP ? (P - k) / (float)(P - STEP + 1) : 1.f; };
            const float a = edge(i) * edge(j); const uint16_t c = in[(size_t)(sy + j) * W + sx + (fl ? P - 1 - i : i)]; float *q = &acc[((size_t)Y * W + X) * 3];
            q[0] += a * (c >> 10 & 31); q[1] += a * (c >> 5 & 31); q[2] += a * (c & 31); w[(size_t)Y * W + X] += a;
        }
    }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        auto in_rect = [&](int x0, int y0, int x1, int y1) { return std::min(std::min(x - x0, x1 - x), std::min(y - y0, y1 - y)); };       // > 0 inside
        const int d = std::max(std::max(in_rect(-99, 4, 45, 999), in_rect(351, 4, 999, 999)), std::max(std::max(in_rect(-99, 4, 108, 42), in_rect(266, 4, 999, 42)), std::max(in_rect(-99, 212, 80, 999), in_rect(316, 212, 999, 999))));
        const float k = d <= 0 ? 0.f : d >= 5 ? 1.f : d / 5.f; const size_t i = (size_t)y * W + x; uint16_t c = 0;
        for (int n = 0; n < 3; n++) { const float v = acc[i * 3 + n] / std::max(w[i], .001f), o = (float)(in[i] >> (10 - 5 * n) & 31); c = (uint16_t)(c << 5 | (int)(v + (o - v) * k + .5f)); }
        out.push_back(c);
    }
    return out;
}
// A two-player match is started on each stage (word 0x61ac) and its first picture, drawn before the fighters, is kept. In The Tower, The Portal and Goro's Lair
// part of the scenery is not there yet at that point: two later pictures are joined, with the fighters in different places, leaving the fighters out.
bool make_stage_pictures(const std::string &romdir, const std::string &cmos, std::vector<uint8_t> &out, const std::function<void(int, int)> &progress)
{
    const size_t N = (size_t)TUnit::W * TUnit::H;
    out.assign({'M', 'K', 'S', '2'}); std::vector<uint16_t> wall;
    for (int s = 0; s < STAGES; s++) {
        progress(s, STAGES);
        TUnit *t = new TUnit; std::string e;
        if (!t->load_roms(romdir, e)) { delete t; return false; }
        t->audio_on = false; t->hide_junk = false; t->shadow_alpha = 0; t->dsw = 0xfc8d; t->reset(); t->load_cmos(cmos);
        std::vector<uint16_t> pic(N), b(N); int m1 = -1;
        const bool late = s == 3 || s == 7 || s == 9; const int last = s == 3 ? 460 : late ? 530 : 232;      // (the monk of The Tower moves: one picture only)
        auto join = [&]() {                                                       // everything but the fighters
            const uint16_t *r = t->ram_data(), *pal = t->pal_data(); bool man[128] = {};
            for (int k = 0; k < 128; k++) for (int id : {(int)r[0x6028], (int)r[0x60e5]}) for (uint32_t tb : {0x20f22u, 0x20f66u})
                if (const uint16_t *q = t->rom_pal(tb, id)) { int z = 0; for (int i = 1; i < 64; i++) z += pal[k * 256 + i] == q[i]; if (z >= 50) man[k] = true; }
            t->render_indices(b.data());
            for (size_t i = 0; i < N; i++) if (!man[b[i] >> 8 & 127]) pic[i] = b[i];
        };
        for (int f = 0; f < 2000 && (m1 < 0 || f <= m1 + last); f++) {
            uint16_t *r = t->ram_data();
            t->in0 = t->in1 = t->in2 = 0xffff;
            if (f >= 60 && f < 64) t->in1 &= ~0x0003;
            if (f >= 150 && f < 154) t->in1 &= ~0x0024;
            if (f >= 250 && f < 255) t->in0 &= ~0x1010;                         // both take the fighter under the cursor
            if (m1 > 0 && f > m1 + 460) t->in0 &= ~0x0408;                       // both walk to the middle
            if (s == 3 && m1 > 0 && f > m1 + 400) t->in0 &= ~0x0202;             // The Tower: both crouch, so that they do not cover the clouds, which move
            if (r[0x601f] == 4) r[0x61ac] = (uint16_t)s;
            t->run_frame();
            if (m1 < 0 && r[0x601f] == 1) m1 = f;
            if (s == 0 && m1 > 0 && f == m1 + 160) wall = stone_wall(t);
            if (m1 > 0 && f == m1 + 232) t->render_indices(pic.data());
            if (late && m1 > 0 && (f == m1 + 460 || f == m1 + 530)) join();
        }
        const bool ok = m1 > 0 && t->ram_data()[0x61ac] == s;
        const uint16_t *pal = t->pal_data();
        const int X0 = (TUnit::W - STAGE_W) / 2, Y0 = 50;
        for (int y = 0; y < STAGE_H; y++) for (int x = 0; x < STAGE_W; x++) { const uint16_t c = pal[pic[(size_t)(Y0 + y) * TUnit::W + X0 + x] & 0x7fff]; out.push_back((uint8_t)c); out.push_back((uint8_t)(c >> 8)); }
        delete t; if (!ok || wall.empty()) return false;
    }
    for (uint16_t c : wall) { out.push_back((uint8_t)c); out.push_back((uint8_t)(c >> 8)); }
    return true;
}
