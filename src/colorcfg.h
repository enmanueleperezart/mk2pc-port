// Color Edit data: the real palette of every fighter (as the arcade loads it for player 1: palette block 2), which entries its sprites use,
// the fighter's idle animation made of palette indices (so the editor can recolour it live) and its character-select portrait. Generated from the user's own ROMs by
// romdata.cpp (make_fighter_colors) the first time the program runs, and kept in the per-user folder.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

struct FighterColors {
    struct F {
        int id = 0;                          // arcade fighter id (0 Kung Lao, 1 Liu Kang, 2 Cage, 3 Baraka, 4 Kitana, 5 Mileena, 6 Shang Tsung, 7 Raiden, 8 Sub-Zero, 9 Reptile, 10 Scorpion, 11 Jax)
        uint16_t base[256] = {};             // RGB555 as loaded by the game
        uint8_t used[256] = {};
        uint16_t alt[256] = {}; bool have_alt = false;   // the alternative palette (same fighter on both sides), read from the ROM at run time
        std::vector<int> list;               // used entries, ascending
        static constexpr int PW = 55, PH = 70;
        std::vector<uint16_t> port;          // PW*PH RGB555: character-select portrait (fixed colours)
        struct Frame { int dur = 1, x = 0, y = 0, w = 0, h = 0; std::vector<uint16_t> pv; };   // pv: w*h, 0 = nothing, else palette index + 1; x,y absolute
        std::vector<Frame> anim;             // idle animation (looping); dur = game frames (54.7 per second)
        int total = 1;                       // sum of dur
        int x = 0, y = 0, w = 0, h = 0;      // bounding box of all frames
    };
    std::vector<F> f;                        // in character-select grid order
    bool have = false;

    static const char *name(int g) {
        static const char *n[12] = {"LIU KANG", "KUNG LAO", "JOHNNY CAGE", "REPTILE", "SUB-ZERO", "SHANG TSUNG", "KITANA", "JAX", "MILEENA", "BARAKA", "SCORPION", "RAIDEN"};
        return n[g % 12];
    }
    bool load(const std::string &path) {
        FILE *fp = fopen(path.c_str(), "rb"); if (!fp) return false;
        std::vector<uint8_t> d; static uint8_t buf[65536]; size_t r;
        while ((r = fread(buf, 1, sizeof buf, fp)) > 0) d.insert(d.end(), buf, buf + r);
        fclose(fp);
        if (d.size() < 6 || memcmp(d.data(), "MK2D", 4)) return false;
        int n = d[4] | d[5] << 8; size_t p = 6;
        auto u16 = [&](size_t q) { return (int)(d[q] | d[q + 1] << 8); };
        std::vector<F> v;
        for (int g = 0; g < n; g++) {
            if (p + 1 + 512 + 256 + 2 * (size_t)F::PW * F::PH + 2 > d.size()) return false;
            F q; q.id = d[p++];
            for (int i = 0; i < 256; i++, p += 2) q.base[i] = (uint16_t)u16(p);
            for (int i = 0; i < 256; i++) { q.used[i] = d[p++]; if (q.used[i]) q.list.push_back(i); }
            q.port.resize((size_t)F::PW * F::PH);
            for (auto &w : q.port) { w = (uint16_t)u16(p); p += 2; }
            int nf = u16(p); p += 2;
            int ux0 = 9999, uy0 = 9999, ux1 = -1, uy1 = -1; q.total = 0;
            for (int k = 0; k < nf; k++) {
                if (p + 14 > d.size()) return false;
                F::Frame fr; fr.dur = u16(p); fr.x = u16(p + 2); fr.y = u16(p + 4); fr.w = u16(p + 6); fr.h = u16(p + 8);
                size_t nw = (size_t)u16(p + 10) | (size_t)u16(p + 12) << 16; p += 14;
                if (fr.w > 400 || fr.h > 254 || p + nw * 2 > d.size()) return false;
                fr.pv.assign((size_t)fr.w * fr.h, 0); size_t o = 0;
                for (size_t i = 0; i < nw; i++, p += 2) {
                    int wv = u16(p);
                    if (wv & 0x8000) o += wv & 0x7fff; else if (o < fr.pv.size()) fr.pv[o++] = (uint16_t)wv;
                }
                if (fr.w > 0) { ux0 = std::min(ux0, fr.x); uy0 = std::min(uy0, fr.y); ux1 = std::max(ux1, fr.x + fr.w - 1); uy1 = std::max(uy1, fr.y + fr.h - 1); }
                q.total += fr.dur > 0 ? fr.dur : 1; q.anim.push_back(std::move(fr));
            }
            if (q.anim.empty() || ux1 < 0) return false;
            q.x = ux0; q.y = uy0; q.w = ux1 - ux0 + 1; q.h = uy1 - uy0 + 1;
            v.push_back(std::move(q));
        }
        if (v.size() != 12) return false;
        f.swap(v); have = true; return true;
    }
};
