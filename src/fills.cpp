#include <map>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include "fills.h"
#include <stdio.h>
#include <stdlib.h>
#define ENVON(n) ([]{ static const bool v_ = getenv(n) != nullptr; return v_; }())   // environment debug switches: looked up once per call site (not every frame / DMA)


static bool rd_line_list(const std::string &path, std::vector<std::vector<std::string>> &out)
{
    FILE *f = fopen(path.c_str(), "r");
    if (!f) return false;
    char l[512];
    while (fgets(l, sizeof l, f)) {
        char a[64], b[256], c[128] = "";
        if (l[0] == '#') continue;
        int n = sscanf(l, "%63s %255s %127s", a, b, c);
        if (n >= 2) out.push_back({a, b, c});
    }
    fclose(f);
    return true;
}

void Fills::load_nodim(const std::string &dir)
{
    nodim.clear(); memset(nodim_blk, 0, sizeof nodim_blk); nodim_any = false;
    FILE *f = fopen((dir + "/nodim.txt").c_str(), "r"); if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char nm[64]; int n = 0; unsigned blk;
        if (sscanf(line, "%63s %x%n", nm, &blk, &n) < 2) continue;
        NoDim d; d.name = nm; d.block = (int)(blk & 127);
        const char *q = line + n; unsigned idx, val; int m;
        while (sscanf(q, " %u=%x%n", &idx, &val, &m) == 2) { d.sig.push_back({(int)idx, (uint16_t)val}); q += m; }
        nodim_blk[d.block] = true; nodim_any = true; nodim.push_back(d);
    }
    fclose(f);
}

bool Fills::nodim_skip(const uint16_t *pal, uint32_t pi, uint16_t v) const
{
    int blk = (pi >> 8) & 127; if (!nodim_blk[blk]) return false;
    uint16_t o = pal[pi];
    int os = (o >> 10 & 31) + (o >> 5 & 31) + (o & 31), ns = (v >> 10 & 31) + (v >> 5 & 31) + (v & 31);
    if (os < 12 || ns * 100 > os * 70) return false;               // only a sudden, deep darkening (a normal fade moves in small steps)
    for (auto &d : nodim) {
        if (d.block != blk) continue;
        bool ok = true;
        for (auto &sg : d.sig) if (pal[(size_t)(blk << 8) + sg.first] != sg.second) { ok = false; break; }
        if (ok) return true;
    }
    return false;
}

void Fills::load_whitefx(const std::string &dir)
{
    whitefx.clear();
    FILE *f = fopen((dir + "/whitefx.txt").c_str(), "r"); if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char nm[64]; int n = 0; unsigned blk;
        if (sscanf(line, "%63s %x%n", nm, &blk, &n) < 2) continue;
        NoDim d; d.name = nm; d.block = (int)(blk & 127);
        const char *q = line + n; unsigned idx, val; int m;
        while (sscanf(q, " %u=%x%n", &idx, &val, &m) == 2) { d.sig.push_back({(int)idx, (uint16_t)val}); q += m; }
        whitefx.push_back(d);
    }
    fclose(f);
}

bool Fills::whitefx_match(const uint16_t *pal) const
{
    for (auto &d : whitefx) {
        bool ok = !d.sig.empty();
        for (auto &sg : d.sig) if (pal[(size_t)(d.block << 8) + sg.first] != sg.second) { ok = false; break; }
        if (ok) return true;
    }
    return false;
}

void Fills::load(const std::string &dir)
{
    load_edges(dir);
    load_nodim(dir);
    load_whitefx(dir);
    load_sprext(dir);
}

void Fills::load_sprext(const std::string &dir)
{
    sprext.clear();
    FILE *f = fopen((dir + "/sprext.txt").c_str(), "r");
    if (!f) return;
    char l[256];
    while (fgets(l, sizeof l, f)) {
        if (l[0] == '#') continue;
        unsigned off; int w, h, shift = 0; char side[16];
        if (sscanf(l, "%x %dx%d %15s %d", &off, &w, &h, side, &shift) < 4) continue;
        SprExt x; x.off = off; x.w = w; x.h = h; x.left = strcmp(side, "right") != 0; x.shift = shift; x.vert = !strcmp(side, "up") ? -1 : !strcmp(side, "down") ? 1 : 0;
        sprext.push_back(x);
    }
    fclose(f);
}

void Fills::load_edges(const std::string &dir)
{
    edges.clear(); edges_have_spr = false;
    FILE *f = fopen((dir + "/edges.txt").c_str(), "r"); if (!f) return;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        std::string L = line;
        size_t b1 = L.find('|'); if (b1 == std::string::npos) continue;
        size_t b2 = L.find('|', b1 + 1); if (b2 == std::string::npos) continue;
        Edge e; char nm[64]; int n = 0;
        if (sscanf(L.c_str(), "%63s%n", nm, &n) < 1) continue;
        e.name = nm;
        std::string sg = L.substr(n, b1 - n);
        for (const char *q = sg.c_str(); *q;) {
            unsigned blk, idx, val; int m = 0;
            if (sscanf(q, " %x:%u=%x%n", &blk, &idx, &val, &m) != 3) break;
            e.sig.push_back({(int)((blk & 127) * 256 + idx), (uint16_t)val}); q += m;
        }
        std::string rg = L.substr(b1 + 1, b2 - b1 - 1);
        for (const char *q = rg.c_str(); *q;) {
            char side, xf = 0; int y0, y1, m = 0;
            if (sscanf(q, " %c%c%n", &side, &xf, &m) < 2) break;
            bool prow = xf == 'P' || xf == 'S'; bool shl = xf == 'S'; bool ext = xf == 'X';                       // LX / RX: "extend the layer": its end is not at the screen edge (see apply_edges)
            q += (ext || prow) ? m : m - 1;
            if (sscanf(q, ":%d-%d:%n", &y0, &y1, &m) != 2) break;
            EdgeReg r; r.right = side == 'R'; r.ext = ext; r.prow = prow; r.shl = shl; r.y0 = y0; r.y1 = y1; q += m;
            while (*q && *q != ' ' && *q != '\n') { char *en; long v = strtol(q, &en, 16); if (en == q) break; if (v >= 0 && v < 128) r.blk[v] = true; q = *en == ',' ? en + 1 : en; }
            e.reg.push_back(r);
        }
        unsigned lo, hi; const char *fq = strstr(L.c_str() + b2, "fondo=");
        if (fq && sscanf(fq, "fondo=%x-%x", &lo, &hi) == 2) { e.bg_lo = (int)lo; e.bg_hi = (int)hi; }
        const char *sq = strstr(L.c_str() + b2, "spr=");
        if (sq) for (sq += 4; *sq && *sq != ' ' && *sq != '\n';) { char *en; unsigned long v = strtoul(sq, &en, 16); if (en == sq) break; e.spr.push_back((uint32_t)v); sq = *en == ',' ? en + 1 : en; }
        if (!e.spr.empty()) edges_have_spr = true;
        if (!e.sig.empty() && !e.reg.empty()) edges.push_back(std::move(e));
    }
    fclose(f);
}

void Fills::apply_edges(const uint16_t *fb, uint32_t *rgba, int W, int H, const uint16_t *palette)
{
    if (!palette) return;
    long tick = edge_tick++;
    for (auto &e : edges) {
        // the stage's own layer sprites were blitted this frame (or the one before): no need for the palette (fatality fades, flashes...)
        bool by_spr = !e.spr.empty() && tick - e.seen <= 1;
        // palette signature, tolerant to a uniform fade (the whole palette darkens by one factor k)
        long sr = 0, sc = 0;
        for (auto &sg : e.sig) { uint16_t a = sg.second, c = palette[sg.first]; sr += (a >> 10 & 31) + (a >> 5 & 31) + (a & 31); sc += (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); }
        bool ok = true;
        if (!by_spr && (sr <= 0 || sc * 100 < sr * 6 || sc > sr * 105 / 100)) ok = false;     // k outside 0.06..1.05: nothing worth fixing / another scene
        double k = sr > 0 ? (double)sc / (double)sr : 1.0;
        if (ok && !by_spr) for (auto &sg : e.sig) {
            uint16_t a = sg.second, c = palette[sg.first];
            for (int sh = 0; sh <= 10; sh += 5) { double want = (double)(a >> sh & 31) * k, got = (double)(c >> sh & 31); if (got < want - 2.5 - want * 0.12 || got > want + 2.5 + want * 0.12) { ok = false; break; } }
            if (!ok) break;
        }
        // Grace period: stage fatalities, flashes and camera tricks rewrite the palette for a few seconds. The patch keeps working for ~7 s after
        // the last frame in which the stage was recognised (the pixel conditions of each patch still decide what is touched).
        if (!edge_fight) e.alive = -100000;
        if (ok) e.alive = tick;
        else if (tick - e.alive > 400) continue;
        std::vector<uint8_t> touched((size_t)W * H, 0);   // pixels already filled by this stage's edge mirroring
        for (auto &r : e.reg) {
            if (r.ext) { extend_layer(e, r, fb, rgba, W, H, touched); continue; }
            const int MAXG = 16;
            int y1 = std::min(r.y1, H - 1);
            int cnt[MAXG + 1] = {};
            std::vector<int> gy(y1 - r.y0 + 1, -1);
            for (int y = r.y0; y <= y1; y++) {
                int g = -1;
                for (int k = 0; k <= MAXG; k++) {
                    int x = r.right ? W - 1 - k : k;
                    if (r.blk[fb[y * W + x] >> 8 & 127]) { g = k; break; }
                    if (r.prow && fb[y * W + x] != 0x003f) break;   // per-row mode: the gap is a pure run of the clear colour
                }
                gy[y - r.y0] = g;
                if (g >= 0) cnt[g]++;
            }
            if (r.prow) {   // per-row width: independent of the vertical camera position (jumps move the layers up/down)
                // A real gap (the layer ends short of the screen edge) has the same width over a long band of rows; the empty sky beside a lamp or a
                // post (a few rows of an unrelated width) is not a gap and must not be filled.
                int ghist[MAXG + 1] = {};
                for (int y = r.y0; y <= y1; y++) { int gr = gy[y - r.y0]; if (gr > 0 && gr <= MAXG) ghist[gr]++; }
                // Memory: a width that was a real band a moment ago stays valid for ~2 s even when this frame shows only a few rows of it (a fighter covers
                // the edge, a jump, the end of a round), so single frames never lose pixels.
                if (!r.okw_init) { for (int k = 0; k < 13; k++) r.okw[k] = -100000; r.okw_init = true; }
                for (int k = 1; k <= 12; k++) if (ghist[k] >= 16) r.okw[k] = tick;
                for (int k = 1; k <= 12; k++) if (ghist[k] < 16 && ghist[k] >= 2 && tick - r.okw[k] <= 120) ghist[k] = 16;
                // The stage floor repeats (same pattern every ~375 px): when the columns next to the gap continue as the columns one period away, the gap is
                // filled with the real pattern (period found per frame), otherwise with the mirror image.
                int bestP = -1, bestEq = 0, bestN = 0;
                for (int P = 366; P <= 384; P++) {
                    int eq = 0, n = 0;
                    for (int y = r.y0; y <= y1; y++) {
                        int gr = gy[y - r.y0]; if (gr <= 0 || gr > 12 || ghist[gr] < 16) continue;
                        for (int j = 0; j < 18; j++) {
                            int x = r.right ? W - 1 - gr - j : gr + j, sx = r.right ? x - P : x + P;
                            if (x < 0 || x >= W || sx < 0 || sx >= W) continue;
                            if (!r.blk[fb[y * W + x] >> 8 & 127] || !r.blk[fb[y * W + sx] >> 8 & 127]) continue;
                            n++; if (fb[y * W + x] == fb[y * W + sx]) eq++;
                        }
                    }
                    if (eq > bestEq) { bestEq = eq; bestN = n; bestP = P; }
                }
                bool usep = bestP > 0 && bestN >= 60 && bestEq * 100 >= bestN * 55;
                if (usep) { r.lastP = bestP; r.lastP_t = tick; }
                else if (r.lastP > 0 && tick - r.lastP_t <= 120 && bestN < 60) { bestP = r.lastP; usep = true; }   // too little to measure this frame: keep the period found a moment ago
                if (getenv("EDGELOG")) fprintf(stderr, "PERIOD %s %c P=%d eq=%d/%d use=%d\n", e.name.c_str(), r.right ? 'R' : 'L', bestP, bestEq, bestN, (int)usep);
                for (int y = r.y0; y <= y1; y++) {
                    int gr = gy[y - r.y0]; if (gr <= 0 || gr > 12 || ghist[gr] < 16) continue;
                    if (getenv("EDGELOG")) fprintf(stderr, "EDGEP %s %c y%d gap=%d\n", e.name.c_str(), r.right ? 'R' : 'L', y, gr);
                    for (int k = 0; k < gr; k++) {
                        int dx = r.right ? W - 1 - k : k;
                        int sx = usep ? (r.right ? dx - bestP : dx + bestP) : (r.right ? W - 1 - (2 * gr - 1 - k) : 2 * gr - 1 - k);
                        if (sx < 0 || sx >= W) continue;
                        int db = fb[y * W + dx] >> 8 & 127, sb = fb[y * W + sx] >> 8 & 127;
                        if ((db != 0 && (db < e.bg_lo || db > e.bg_hi)) || r.blk[db]) continue;
                        if (!r.blk[sb] || (fb[y * W + sx] & 0x7fff) == 0x003f) continue;
                        rgba[y * W + dx] = rgba[y * W + sx]; touched[y * W + dx] = 1;
                    }
                }
                if (r.shl && !r.right) {
                    // Camera at the left limit: the lamp there is cut by the screen edge and a few of its pixels are missing (sky shows where its left frame /
                    // glass should be). The same lamp repeats one period to the right (the period is a little different from the floor's, so it is searched per
                    // row on the columns that are on screen); only pixels that are not part of any layer yet are completed, nothing is moved.
                    auto isl = [&](int y, int x) { return r.blk[fb[y * W + x] >> 8 & 127] || touched[y * W + x]; };
                    auto okd = [&](int y, int x) { int b = fb[y * W + x] >> 8 & 127; return b == 0 || (b >= e.bg_lo && b <= e.bg_hi); };
                    const int XW = 24;
                    int filled = 0;
                    for (int y = r.y0; y <= y1; y++) {
                        int rowP = -1, bq = 0;
                        for (int P = 366; P <= 384; P++) {
                            int eq = 0;
                            for (int xa = 0; xa < XW; xa++) {
                                int xs = xa + P; if (xs >= W) break;
                                if (isl(y, xa) && isl(y, xs) && fb[y * W + xa] == fb[y * W + xs]) eq++;
                            }
                            if (eq > bq) { bq = eq; rowP = P; }
                        }
                        if (rowP < 0 || bq < 5) continue;
                        for (int x = 0; x < XW; x++) {
                            int xs = x + rowP; if (xs >= W) break;
                            if (isl(y, x) || !okd(y, x)) continue;
                            if (!r.blk[fb[y * W + xs] >> 8 & 127]) continue;
                            rgba[y * W + x] = rgba[y * W + xs]; filled++;
                        }
                    }
                    if (getenv("EDGELOG") && filled) fprintf(stderr, "LAMPFILL %s px=%d\n", e.name.c_str(), filled);
                }
                continue;
            }
            int g = 0;
            for (int k = 1; k <= MAXG; k++) if (cnt[k] > cnt[g]) g = k;
            if (r.last_g > 0 && g != r.last_g && cnt[g] < 14 && cnt[r.last_g] >= 3) g = r.last_g;   // fighter hiding most rows: keep the known width
            if (g == 0 || cnt[g] < 10) {
                // no clear strip this frame. Camera at the limit but a jumping fighter hides the rows: keep the last width for a while.
                // (only when the layer does not already reach the edge on most rows)
                if (cnt[0] < 12 && r.last_g > 0 && r.stale < 90) { g = r.last_g; r.stale++; }
                else { r.last_g = 0; r.stale = 0; continue; }
            } else { r.last_g = g; r.stale = 0; }
            if (getenv("EDGELOG")) fprintf(stderr, "EDGE %s %c y%d-%d gap=%d rows=%d\n", e.name.c_str(), r.right ? 'R' : 'L', r.y0, r.y1, g, cnt[g]);
            for (int y = r.y0; y <= y1; y++) {
                if (gy[y - r.y0] != g) continue;
                for (int k = 0; k < g; k++) {
                    int dx = r.right ? W - 1 - k : k;                       // gap pixel (k = distance from the screen edge)
                    int sx = r.right ? W - 1 - (2 * g - 1 - k) : 2 * g - 1 - k;   // mirrored source inside the layer
                    if (sx < 0 || sx >= W) continue;
                    int db = fb[y * W + dx] >> 8 & 127, sb = fb[y * W + sx] >> 8 & 127;
                    if ((db != 0 && (db < e.bg_lo || db > e.bg_hi)) || r.blk[db]) continue;  // never overwrite fighters / HUD
                    if (!r.blk[sb]) continue;
                    rgba[y * W + dx] = rgba[y * W + sx]; touched[y * W + dx] = 1;
                }
            }
        }
    }
}

// A layer that is narrower than the screen (The Dead Pool's acid band) ends somewhere inside the picture when the camera is at the limit:
// the gap between its end and the stage's front pieces shows the page-clear colour. The band's texture is mirrored over those pixels
// (only pixels that are exactly the clear colour, block 0 / entry 0x3f: nothing else is touched).
void Fills::extend_layer(const Edge &e, const EdgeReg &r, const uint16_t *fb, uint32_t *rgba, int W, int H, const std::vector<uint8_t> &touched)
{
    int y1 = std::min(r.y1, H - 1);
    std::vector<int> ends(y1 - r.y0 + 1, -1);
    std::map<int, int> hist;
    for (int y = r.y0; y <= y1; y++) {
        int x = -1;
        if (!r.right) { for (int k = 0; k < W; k++) if (r.blk[fb[y * W + k] >> 8 & 127]) { x = k; break; } }
        else          { for (int k = W - 1; k >= 0; k--) if (r.blk[fb[y * W + k] >> 8 & 127]) { x = k; break; } }
        ends[y - r.y0] = x;
        if (x >= 0) hist[x]++;
    }
    int ex = -1, best = 0;                       // the band's end: the most common one over the rows
    for (auto &kv : hist) if (kv.second > best) { best = kv.second; ex = kv.first; }
    if (ex < 0 || best < 6) return;
    if (!r.right && ex <= 0) return;
    if (r.right && ex >= W - 1) return;
    if (getenv("EDGELOG")) fprintf(stderr, "EXT %s %c end=%d rows=%d\n", e.name.c_str(), r.right ? 'R' : 'L', ex, best);
    for (int y = r.y0; y <= y1; y++) {
        if (ends[y - r.y0] < 0) continue;
        for (int k = 1; k < W; k++) {
            int dx = r.right ? ex + k : ex - k, sx = r.right ? ex - k : ex + k;   // pixel to fill and its mirror inside the band
            if (dx < 0 || dx >= W) break;
            if (sx < 0 || sx >= W) break;
            if ((fb[y * W + dx] & 0x7fff) != 0x003f || touched[y * W + dx]) continue;
            if (!r.blk[fb[y * W + sx] >> 8 & 127]) continue;
            rgba[y * W + dx] = rgba[y * W + sx];
        }
    }
}

long Fills::nodim_frame_end(uint16_t *palette)
{
    if (!nodim_any) return 0;
    auto lum = [](uint16_t v) { return (int)(v >> 10 & 31) + (int)(v >> 5 & 31) + (int)(v & 31); };
    uint32_t hud = 0; for (int i = 0; i < 256; i++) hud += lum(palette[256 + i]);
    bool hud_dim = hud_prev > 150 && hud * 100 < hud_prev * 99;      // the whole screen is fading (normal fade out): never interfere
    hud_prev = hud;
    long given = 0;
    for (auto &d : nodim) {
        uint16_t *cur = palette + (size_t)d.block * 256;
        if (d.snap.size() != 256) { d.snap.assign(cur, cur + 256); d.held = 0; continue; }
        bool stage = !d.sig.empty();
        for (auto &sg : d.sig) if (sg.first < 0 || sg.first > 255 || d.snap[sg.first] != sg.second) { stage = false; break; }
        if (!stage) { d.snap.assign(cur, cur + 256); d.held = 0; continue; }
        // only the entries that changed since the last frame count (a fatality dims part of a block, the rest keeps its colours)
        long ssum = 0, csum = 0; int n = 0;
        for (int i = 0; i < 256; i++) if (cur[i] != d.snap[i] && lum(d.snap[i]) >= 12) { ssum += lum(d.snap[i]); csum += lum(cur[i]); n++; }
        double k = ssum > 0 ? (double)csum / (double)ssum : 1.0;
        if (getenv("NODIMLOG") && n) fprintf(stderr, "NODIM %s blk=%02x k=%.2f changed=%d hud_dim=%d held=%d\n", d.name.c_str(), d.block, k, n, (int)hud_dim, d.held);
        bool dim = n >= 8 && k >= 0.2 && k <= 0.95 && !hud_dim && d.held < 600;
        if (dim) {
            int good = 0;
            for (int i = 0; i < 256; i++) {
                if (cur[i] == d.snap[i] || lum(d.snap[i]) < 12) continue;
                bool ok = true;
                for (int sh = 0; sh <= 10; sh += 5) { double want = (double)(d.snap[i] >> sh & 31) * k, got = (double)(cur[i] >> sh & 31); if (got < want - 2.5 - want * 0.2 || got > want + 2.5 + want * 0.2) { ok = false; break; } }
                if (ok) good++;
            }
            dim = good * 100 >= n * 85;
        }
        if (dim) {
            for (int i = 0; i < 256; i++) if (cur[i] != d.snap[i] && lum(cur[i]) < lum(d.snap[i])) { given += lum(d.snap[i]) - lum(cur[i]); cur[i] = d.snap[i]; }
            for (int i = 0; i < 256; i++) if (cur[i] != d.snap[i]) d.snap[i] = cur[i];     // brightened / animated entries are accepted
            d.held++;
        } else { d.snap.assign(cur, cur + 256); d.held = 0; }
    }
    return given;
}


// ---------------- art gaps ----------------
static inline bool und_px(uint16_t v) { v &= 0x7fff; return v == 0 || v == 0x3f; }

// side: 0 bottom, 1 top, 2 right, 3 left
void Fills::apply_gaps(uint16_t *fb, uint32_t *rgba, int W, int H)
{
    if (!gaps_on) return;
    // "BATTLE: n" screen (2 players): its stone starts at row 4 and the rows above keep what the character select left there
    // (palette blocks 19-1b over the stone's 20+): mirror the stone over them.
    {
        const int M = 4; int old = 0, stone = 0;
        for (int x = 0; x < W; x++) { int a = fb[(M - 1) * W + x] >> 8 & 0x7f, b = fb[M * W + x] >> 8 & 0x7f; if (a >= 0x19 && a <= 0x1b) old++; if (b >= 0x20 && b <= 0x27) stone++; }
        if (old >= W * 9 / 10 && stone >= W * 9 / 10)
            for (int y = 0; y < M; y++) { const int s = 2 * M - 1 - y; memcpy(fb + y * W, fb + s * W, (size_t)W * 2); memcpy(rgba + y * W, rgba + s * W, (size_t)W * 4); }
    }
    for (int side = 0; side < 2; side++) {             // only top and bottom: the sides are cut off by the fixed crop of the PC front-end
        const bool horiz = side < 2;                       // bottom/top edge: lines are columns of height H
        const int L = horiz ? W : H, D = horiz ? H : W;    // number of lines and depth of each
        const bool far = (side == 0 || side == 2);         // gap at the far end (bottom / right) of each line
        auto idx = [&](int line, int pos) { return horiz ? pos * W + line : line * W + pos; };   // pos = distance from the near end
        int t[1024]; int hist[9] = {};
        for (int l = 0; l < L && l < 1024; l++) {
            int n = 0;
            for (int k = 0; k < D; k++) { int pos = far ? D - 1 - k : k; if (!und_px(fb[idx(l, pos)])) break; n++; }
            t[l] = n; if (n >= 1 && n <= 8) hist[n]++;
        }
        int m = 0, best = 0; for (int k = 1; k <= 8; k++) if (hist[k] > best) { best = hist[k]; m = k; }
        const int need = horiz ? (L * 9) / 10 : 120;
        if (m == 0 || best < need) { gap_stable[side] = 0; continue; }
        if (gap_m[side] != m) { gap_m[side] = m; gap_stable[side] = 0; }
        if (++gap_stable[side] < gap_need) continue;              // a still picture, not a passing wipe
        for (int l = 0; l < L && l < 1024; l++) {
            if (t[l] != m) continue;
            for (int j = 0; j < m; j++) {
                int dpos = far ? D - m + j : m - 1 - j;
                int spos = (far && horiz) ? D - m - 1 : (far ? D - m - 1 - j : m + j);   // bottom edge: the last drawn row is repeated (a mirror would show the select frames reflected)
                if (spos < 0 || spos >= D) continue;
                int di = idx(l, dpos), si = idx(l, spos);
                if (und_px(fb[si])) continue;
                // palette block 0 holds the game's flat colours (selection cursor, HUD): never mirror those, look further inside for the picture under them
                if ((fb[si] >> 8) == 0 && fb[si] != 0) {
                    // the select grid repeats every 60 columns: the same row of a neighbouring cell has the frame bar without the cursor
                    static const int dl[4] = {-60, 60, -120, 120};
                    bool got = false;
                    if (horiz) for (int q = 0; q < 4 && !got; q++) {
                        int l2 = l + dl[q]; if (l2 < 0 || l2 >= L) continue;
                        int s2 = idx(l2, spos);
                        if (!und_px(fb[s2]) && ((fb[s2] >> 8) != 0 || fb[s2] == 0)) { si = s2; got = true; }
                    }
                    if (!got)
                    for (int k = 1; k <= 14; k++) {
                        int p2 = far ? spos - k : spos + k; if (p2 < 0 || p2 >= D) break;
                        int s2 = idx(l, p2);
                        if (!und_px(fb[s2]) && ((fb[s2] >> 8) != 0 || fb[s2] == 0)) { si = s2; break; }
                    }
                }
                fb[di] = fb[si]; rgba[di] = rgba[si];
            }
        }
    }
}
