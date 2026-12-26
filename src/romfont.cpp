#include "romfont.h"
#include <string.h>
#include <algorithm>
#include <vector>
#include "blitter.h"

RomFont g_font_body, g_font_title;
bool g_font_ok = false;

namespace {
struct Glyph { char ch; uint32_t off; int w, h, yo; };   // off = bit offset in the graphics ROM (1 bit per pixel), w x h pixels, yo = vertical offset used by the game
const Glyph TITLE[] = {
{'A', 0x04000000u, 13, 15, 0},
{'B', 0x040000C3u, 11, 15, 0},
{'C', 0x04000168u, 11, 15, 0},
{'D', 0x0400020Du, 11, 15, 0},
{'E', 0x040002B2u, 11, 15, 0},
{'F', 0x04000357u, 11, 15, 0},
{'G', 0x040003FCu, 11, 15, 0},
{'H', 0x040004A1u, 11, 15, 0},
{'I', 0x04000546u, 5, 15, 0},
{'J', 0x04000591u, 11, 15, 0},
{'K', 0x04000636u, 11, 15, 0},
{'L', 0x040006DBu, 11, 15, 0},
{'M', 0x04000780u, 17, 15, 0},
{'N', 0x0400087Fu, 12, 15, 0},
{'O', 0x04000933u, 11, 15, 0},
{'P', 0x040009D8u, 11, 16, 0},
{'Q', 0x04000A88u, 12, 15, 0},
{'R', 0x04000B3Cu, 11, 15, 0},
{'S', 0x04000BE1u, 10, 15, 0},
{'T', 0x04000C77u, 11, 15, 0},
{'U', 0x04000D1Cu, 11, 15, 0},
{'V', 0x04000DC1u, 13, 15, 0},
{'W', 0x04000E84u, 19, 15, 0},
{'X', 0x04000FA1u, 11, 15, 0},
{'Y', 0x04001046u, 12, 15, 0},
{'Z', 0x040010FAu, 11, 15, 0},
{'1', 0x0400119Fu, 8, 16, 0},
{'2', 0x0400121Fu, 10, 16, 0},
{'3', 0x040012BFu, 10, 16, 0},
{'4', 0x0400135Fu, 10, 16, 0},
{'5', 0x040013FFu, 10, 16, 0},
{'6', 0x0400149Fu, 9, 16, 0},
{'7', 0x0400152Fu, 9, 16, 0},
{'8', 0x040015BFu, 10, 16, 0},
{'9', 0x0400165Fu, 9, 16, 0},
{'0', 0x040016EFu, 9, 16, 0},
{'&', 0x0400177Fu, 16, 16, 0},
{'/', 0x0400187Fu, 10, 16, 0},
{'!', 0x0400191Fu, 3, 16, 0},
{'@', 0x0400194Fu, 12, 15, 0},
{'#', 0x04001A03u, 14, 14, 0},
{'$', 0x04001AC7u, 11, 16, 0},
{'%', 0x04001B77u, 15, 15, 0},
{'*', 0x04001C58u, 13, 13, -3},
{';', 0x04001D01u, 3, 12, 0},
{':', 0x04001D25u, 3, 9, -5},
{',', 0x04001D40u, 4, 6, 0},
{'"', 0x04001D58u, 9, 6, 0},
{'?', 0x04001D8Eu, 12, 16, 0},
{'\'', 0x04001E4Eu, 3, 3, -14},
{'>', 0x04001E57u, 9, 16, 0},
{'<', 0x04001EFFu, 9, 16, 0},
{'(', 0x04001F8Fu, 5, 16, 0},
{')', 0x04001FDFu, 5, 16, 0},
{'-', 0x0400202Fu, 9, 2, -7},
{'=', 0x04002041u, 9, 6, -5},
{'+', 0x04002077u, 11, 11, -3},
};
// The small font of the prologue ("500 YEARS AGO..."): 8 px capitals. Here yo = rows below the top of the capitals.
const Glyph BODY[] = {
{'0', 0x04003189u, 6, 8, 0},
{'1', 0x040031B9u, 4, 8, 0},
{'2', 0x040031D9u, 6, 8, 0},
{'3', 0x04003209u, 6, 8, 0},
{'4', 0x04003239u, 6, 8, 0},
{'5', 0x04003269u, 6, 8, 0},
{'6', 0x04003299u, 6, 8, 0},
{'7', 0x040032C9u, 6, 8, 0},
{'8', 0x040032F9u, 6, 8, 0},
{'9', 0x04003329u, 6, 8, 0},
{'A', 0x04003410u, 6, 8, 0},
{'B', 0x04003440u, 6, 8, 0},
{'C', 0x04003470u, 6, 8, 0},
{'D', 0x040034A0u, 6, 8, 0},
{'E', 0x040034D0u, 6, 8, 0},
{'F', 0x04003500u, 6, 8, 0},
{'G', 0x04003530u, 6, 8, 0},
{'H', 0x04003560u, 6, 8, 0},
{'I', 0x04003590u, 3, 8, 0},
{'J', 0x040035A8u, 6, 8, 0},
{'K', 0x040035D8u, 6, 8, 0},
{'L', 0x04003608u, 5, 8, 0},
{'M', 0x04003630u, 10, 8, 0},
{'N', 0x04003680u, 7, 8, 0},
{'O', 0x040036B8u, 7, 8, 0},
{'P', 0x040036F0u, 6, 8, 0},
{'Q', 0x04003720u, 7, 10, 0},
{'R', 0x04003766u, 6, 8, 0},
{'S', 0x04003796u, 6, 8, 0},
{'T', 0x040037C6u, 6, 8, 0},
{'U', 0x040037F6u, 6, 8, 0},
{'V', 0x04003826u, 7, 8, 0},
{'W', 0x0400385Eu, 11, 8, 0},
{'X', 0x040038B6u, 7, 8, 0},
{'Y', 0x040038EEu, 6, 8, 0},
{'Z', 0x0400391Eu, 6, 8, 0},
{'!', 0x04002F5Bu, 3, 8, 0},
{'\'', 0x040030A1u, 3, 4, 0},
{'(', 0x040030ADu, 3, 10, -1},
{')', 0x040030CBu, 3, 10, -1},
{'*', 0x040030E9u, 8, 7, 0},
{'+', 0x04003121u, 6, 6, 1},
{',', 0x04003145u, 3, 4, 6},
{'-', 0x04003151u, 5, 2, 4},
{'.', 0x0400315Bu, 3, 2, 6},
{'/', 0x04003161u, 5, 8, 0},
{':', 0x04003359u, 3, 6, 1},
{';', 0x0400336Bu, 3, 8, 1},
{'<', 0x04003383u, 4, 7, 0},
{'=', 0x0400339Fu, 5, 5, 1},
{'>', 0x040033B8u, 4, 7, 0},
{'?', 0x040033D4u, 6, 8, 0},
{'_', 0x04003404u, 6, 2, 7},
{'%', 0x04002CCAu, 10, 10, -1},   // from the 11 px font: not found in this one
};

// Draws one glyph with the same blitter code the game uses and returns which pixels were written.
bool decode(GfxStore &gfx, const Glyph &g, std::vector<uint8_t> &mask)
{
    std::vector<uint8_t> scratch(((size_t)g.h * g.w + 7) / 8 + 80);
    uint32_t start = g.off >> 3;
    gfx.read(start, scratch.data(), (uint32_t)scratch.size() - 64);
    memset(scratch.data() + scratch.size() - 64, 0, 64);
    DmaState s{};
    s.gfxrom = scratch.data() - start; s.offset = g.off;
    s.xpos = 8; s.ypos = 8; s.width = g.w; s.height = g.h; s.palette = 0; s.color = 1;
    s.xstep = s.ystep = 0x100; s.botclip = 511; s.rightclip = 1023;
    static std::vector<uint16_t> vram; vram.assign(512 * 512, 0);
    dma_draw(s, vram.data(), 1, false, false, false, PIXEL_SKIP, PIXEL_COLOR);
    mask.assign((size_t)g.w * g.h, 0);
    for (int y = 0; y < g.h; y++) for (int x = 0; x < g.w; x++) mask[(size_t)y * g.w + x] = (vram[(8 + y) * 512 + 8 + x] & 0xff) != 0;
    return true;
}

struct Bmp { int w = 0, h = 0, top = 0; std::vector<uint8_t> m; };

// cap = number of rows of a capital letter (the cell rows 0..cap-1 are the "line"); glyphs with a vertical offset hang from the baseline
Bmp place(const Glyph &g, const std::vector<uint8_t> &mask, int cap, int cellH)
{
    Bmp b; b.w = g.w; b.h = g.h; b.m = mask;
    if (cap < 12) { b.top = std::min(std::max(0, 2 + g.yo), cellH - g.h); return b; }      // small font: capitals on rows 2..9 of the cell
    if (g.yo != 0) b.top = cap + 1 + g.yo - g.h;
    else if (g.ch == ',' || g.ch == ';') b.top = cap - g.h;          // comma / semicolon sit on the baseline
    else b.top = 0;
    if (b.top < 0) b.top = 0;
    if (b.top + b.h > cellH) b.top = cellH - b.h;
    return b;
}
void mirror(Bmp &l) { for (int y = 0; y < l.h; y++) for (int x = 0; x < l.w / 2; x++) std::swap(l.m[(size_t)y * l.w + x], l.m[(size_t)y * l.w + l.w - 1 - x]); }

bool build_one(GfxStore &gfx, const Glyph *tab, size_t n, int cap, int cellH, RomFont &out)
{
    out = RomFont(); out.H = cellH;
    Bmp bm[128]; bool have[128] = {};
    for (size_t i = 0; i < n; i++) {
        std::vector<uint8_t> mask;
        if (!decode(gfx, tab[i], mask)) return false;
        bm[(int)tab[i].ch] = place(tab[i], mask, cap, cellH); have[(int)tab[i].ch] = true;
    }
    auto copy = [&](char to, char from) { bm[(int)to] = bm[(int)from]; have[(int)to] = true; };
    if (have[(int)':'] && !have[(int)'.']) {   // '.' = the lower dot of ':'
        const Bmp &c = bm[(int)':']; int dh = std::min(c.h, 2); Bmp p; p.w = c.w; p.h = dh; p.m.assign((size_t)c.w * dh, 0);
        for (int y = 0; y < dh; y++) for (int x = 0; x < c.w; x++) p.m[(size_t)y * c.w + x] = c.m[(size_t)(c.h - dh + y) * c.w + x];
        p.top = c.top + c.h - dh; bm[(int)'.'] = p; have[(int)'.'] = true;
    }
    if (have[(int)'/']) { Bmp l = bm[(int)'/']; mirror(l); bm[(int)'\\'] = l; have[(int)'\\'] = true; }
    if (have[(int)'-'] && !have[(int)'_']) { Bmp u = bm[(int)'-']; u.top = std::min(cellH - u.h, cap < 12 ? 9 : cap); bm[(int)'_'] = u; have[(int)'_'] = true; }
    if (have[(int)'(']) { copy('[', '('); copy('{', '('); }
    if (have[(int)')']) { copy(']', ')'); copy('}', ')'); }
    for (int c = 32; c < 127; c++) {
        int src = c; if (c >= 'a' && c <= 'z') src = c - 32;
        if (c == ' ') { out.adv[0] = (uint8_t)(cap > 12 ? cap / 2 + 1 : 5); continue; }
        if (!have[src]) continue;                       // not in the ROM font: draws nothing and takes no room
        const Bmp &b = bm[src];
        for (int y = 0; y < b.h; y++) for (int x = 0; x < b.w && x < 32; x++)
            if (b.m[(size_t)y * b.w + x] && b.top + y >= 0 && b.top + y < cellH) out.rows[c - 32][b.top + y] |= 0x80000000u >> x;
        out.adv[c - 32] = (uint8_t)(b.w + 2);
    }
    return true;
}
}

uint64_t romfont_signature(GfxStore &gfx)
{
    uint64_t sig = 1469598103934665603ull;   // hash of the pixels of 'A', 'B', 'C' and '1' of both fonts
    for (const Glyph *tab : {TITLE, BODY}) {
        size_t n = tab == TITLE ? sizeof TITLE / sizeof *TITLE : sizeof BODY / sizeof *BODY;
        for (size_t i = 0; i < n; i++) {
            char c = tab[i].ch; if (c != 'A' && c != 'B' && c != 'C' && c != '1') continue;
            std::vector<uint8_t> mask; if (!decode(gfx, tab[i], mask)) return 0;
            for (uint8_t v : mask) sig = (sig ^ v) * 1099511628211ull;
        }
    }
    return sig;
}

bool romfont_build(GfxStore &gfx)
{
    g_font_ok = false; g_font_body = RomFont(); g_font_title = RomFont();
    if (romfont_signature(gfx) != 0xF6F098A4446146B2ULL) return false;      // not the expected graphics ROM
    if (!build_one(gfx, BODY, sizeof BODY / sizeof *BODY, 8, 13, g_font_body)) return false;
    if (!build_one(gfx, TITLE, sizeof TITLE / sizeof *TITLE, 15, 17, g_font_title)) return false;
    g_font_ok = true;
    return true;
}
