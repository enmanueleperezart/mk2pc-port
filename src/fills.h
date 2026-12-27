// Small per-stage corrections that need no image files: fatality-dim guard, white flash coverage and stage edge strips.
// The rules are text files (fills/*.txt) with palette signatures and sprite offsets. Pure C++, no platform code.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

struct Fills {
    // "No oscurecer" (fills/nodim.txt): palette entries of listed blocks ignore the sudden fatality darkening.
    // Line: name BLOCK_HEX idx=value555hex ...   (signature = entries the block must currently hold, so only that stage is affected)
    struct NoDim { std::string name; int block = 0; std::vector<std::pair<int, uint16_t>> sig; std::vector<uint16_t> ref; int hud = 0; };
    std::vector<NoDim> nodim;
    bool nodim_blk[128] = {};
    bool nodim_any = false;
    void load_nodim(const std::string &dir);
    // "Destello blanco" (fills/whitefx.txt): stages where a white page-clear flash (palette[0x3f] = white) must cover the whole frame
    // Line: name BLOCK_HEX idx=value555hex ...   (signature of the stage palette)
    std::vector<NoDim> whitefx;
    void load_whitefx(const std::string &dir);
    bool whitefx_match(const uint16_t *palette) const;
    // "Bordes" (fills/edges.txt): stage layers of finite width leave an empty strip at the screen edge when the camera reaches its limit.
    // The strip is completed by mirroring the neighbouring columns of the same layer (matched by palette block).
    struct EdgeReg { bool right = false, ext = false, prow = false, shl = false; int y0 = 0, y1 = 0; bool blk[128] = {}; int last_g = 0, stale = 0; long okw[13] = {}; bool okw_init = false; int lastP = -1; long lastP_t = -100000; };
    struct Edge { std::string name; std::vector<std::pair<int, uint16_t>> sig; std::vector<EdgeReg> reg; int bg_lo = 0, bg_hi = 127; std::vector<uint32_t> spr; long seen = -100, alive = -100000; };
    long edge_tick = 0;
    bool edge_fight = true;   // the game is in a fight scene (mode 1): only then may the patch outlive the stage's palette signature (fatalities); attract screens such as the dragon logo must not inherit it
    void extend_layer(const Edge &e, const EdgeReg &r, const uint16_t *fb, uint32_t *rgba, int W, int H, const std::vector<uint8_t> &touched);
    // called for every DMA blit: marks the stage as present when one of its layer sprites (spr= in edges.txt) is drawn, whatever the palette is doing
    void note_dma(uint32_t off) { for (auto &e : edges) for (uint32_t s : e.spr) if (s == off) { e.seen = edge_tick; break; } }
    bool edges_have_spr = false;
    std::vector<Edge> edges;
    void load_edges(const std::string &dir);
    bool has_edges() const { return !edges.empty(); }
    void apply_edges(const uint16_t *fb, uint32_t *rgba, int W, int H, const uint16_t *palette);
    // "Huecos de arte": some screens leave a strip of 1..8 lines at the top or bottom edge that the game never draws (the arcade monitor hid it).
    // The strip is detected from the picture itself (it is empty along the whole edge, the line next to it is drawn) and completed with the mirror image of the
    // neighbouring real pixels, exactly as if the game's own sprites went on a few pixels further. No images, no signatures, nothing stored.
    // fb = raw VRAM values of the visible page, rgba = the rendered frame (both edited in place).
    void apply_gaps(uint16_t *fb, uint32_t *rgba, int W, int H);
    bool gaps_on = true;
    int gap_need = 3;           // frames in a row the same gap must be seen before it is completed (a still picture, not a passing wipe)
    int gap_stable[4] = {0, 0, 0, 0}, gap_m[4] = {0, 0, 0, 0};
    // "Sprites que se alargan" (fills/sprext.txt): a layer sprite that stops short of where the picture needs it (The Dead Pool's acid band ends inside the screen when the
    // camera is at its left limit) is drawn a second time as its own mirror image, right next to its cut edge, only over pixels nothing has drawn yet.
    // Line: off_hex WxH left|right [shift] [plain|flipped]   (plain / flipped: only when the game draws the sprite that way; offset and size as the game's DMA blitter reports them; left/right = side of the SCREEN; one line per side)
    struct SprExt { uint32_t off = 0; int w = 0, h = 0; bool left = true; int shift = 0; int vert = 0; int flip = -1; };   // shift: pixels the copy is moved towards the sprite (its own transparent margin); vert: -1 = the sprite repeated above itself, +1 = below (tiled columns); 0 = horizontal mirror (left/right)
    std::vector<SprExt> sprext;
    // Line: off_hex WxH tile X Y DX DY   : a tile missing in the game's own map: when the sprite is drawn at X,Y it is drawn once more DX,DY further, only over empty pixels.
    struct Tile { uint32_t off = 0; int w = 0, h = 0, x = 0, y = 0, dx = 0, dy = 0; }; std::vector<Tile> tiles;
    // Line: off_hex WxH chain off_hex WxH   : a rail made of these two sprites side by side across the whole screen. When the camera is very fast the game places the next
    // piece one frame late: at that moment the first one is put where it is missing (TUnit::complete_chain).
    struct Chain { uint32_t off[2] = {0, 0}; int w[2] = {0, 0}, h[2] = {0, 0}; }; Chain chain;
    void load_sprext(const std::string &dir);
    bool has_sprext(uint32_t off, int w, int h) const { for (auto &e : sprext) if (e.off == off && e.w == w && e.h == h) return true; return false; }
    void load(const std::string &dir);   // reads edges.txt, nodim.txt and whitefx.txt from dir (all optional)
};
