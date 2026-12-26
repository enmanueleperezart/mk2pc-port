#include <vector>
#include "menu.h"
#include <algorithm>
#include <math.h>
#include "romfont.h"   // menu fonts built at start-up from the game's own graphics ROM

void menu_fill(uint32_t *px, int x, int y, int w, int h, uint32_t c)
{
    unsigned a = c >> 24, ia = 255 - a;
    for (int j = std::max(0, y); j < std::min(Menu::H, y + h); j++)
        for (int i = std::max(0, x); i < std::min(Menu::W, x + w); i++) {
            uint32_t &d = px[j * Menu::W + i];
            unsigned r = ((c & 255) * a + (d & 255) * ia) / 255, g = (((c >> 8) & 255) * a + ((d >> 8) & 255) * ia) / 255, b = (((c >> 16) & 255) * a + ((d >> 16) & 255) * ia) / 255;
            unsigned da = std::max(a, (unsigned)(d >> 24));
            d = r | (g << 8) | (b << 16) | (da << 24);
        }
}
int menu_text_width(const std::string &s)
{
    int w = 0;
    for (char ch : s) w += (ch >= 32 && ch < 127) ? g_font_body.adv[ch - 32] : 4;
    return w;
}
void menu_text(uint32_t *px, int x, int y, const std::string &s, uint32_t c) { menu_text_big(px, x, y, s, 1, c & 0xffffffu, 0); }

void Menu::key(MenuKey k)
{
    if (!open || locked) return;
    MenuPage &pg = pages[cur];
    int n = (int)pg.e.size();
    if (pg.custom_key && pg.custom_key(k)) return;
    if (n == 0) { if (k == MenuKey::Back) { if (sfx) sfx(2); back(); } return; }
    auto snd = [this](int id) { if (sfx) sfx(id); };
    switch (k) {
    case MenuKey::Up: do pg.sel = (pg.sel + n - 1) % n; while (pg.e[pg.sel].hidden); snd(0); if (fancy) footer.clear(); break;
    case MenuKey::Down: do pg.sel = (pg.sel + 1) % n; while (pg.e[pg.sel].hidden); snd(0); if (fancy) footer.clear(); break;
    case MenuKey::Back: snd(2); back(); if (fancy) footer.clear(); break;
    case MenuKey::Left: { MenuEntry &e = pg.e[pg.sel]; if (e.act && !e.only_ok) { e.act(-1); snd(0); } break; }
    case MenuKey::Right: case MenuKey::Ok: { MenuEntry &e = pg.e[pg.sel]; if (e.enabled && !e.enabled()) { snd(2); footer = e.why; break; } if (e.act) { snd(e.leaves ? 2 : e.only_ok ? 1 : 0); e.act(1); } break; }
    }
}

static void put(uint32_t *px, int x, int y, uint32_t c) { if (x >= 0 && x < Menu::W && y >= 0 && y < Menu::H) px[y * Menu::W + x] = c | 0xff000000u; }
static void draw_arrow(uint32_t *px, int x, int y, char dir)
{
    // 9x9 arrow pointing right, rotated; white with a dark outline
    bool m[9][9] = {};
    for (int j = 3; j <= 5; j++) for (int i = 0; i <= 5; i++) m[j][i] = true;
    for (int i = 4; i <= 8; i++) for (int j = 4 - (8 - i); j <= 4 + (8 - i); j++) m[j][i] = true;
    auto get = [&](int i, int j, int &mi, int &mj) {   // destination (i,j) -> source cell
        switch (dir) { case 'F': mi = i; mj = j; break; case 'B': mi = 8 - i; mj = j; break; case 'D': mi = j; mj = i; break; default: mi = 8 - j; mj = i; }
    };
    if (dir == 'r' || dir == 'l') {   // diagonal arrows (up+forward / up+back), drawn by hand: head in the top corner + 3-px shaft
        bool d[9][9] = {};
        for (int j = 0; j < 9; j++) for (int i = 0; i < 9; i++) {
            bool head = i >= 3 && j <= 5 && (i - j) >= 3 && i <= 8;
            bool shaft = (i + j) >= 7 && (i + j) <= 9 && i <= 6 && j >= 2;
            d[j][dir == 'r' ? i : 8 - i] = head || shaft;
        }
        for (int pass = 0; pass < 2; pass++)
            for (int j = 0; j < 9; j++) for (int i = 0; i < 9; i++) {
                if (!d[j][i]) continue;
                if (pass == 0) { for (int oy = -1; oy <= 1; oy++) for (int ox = -1; ox <= 1; ox++) put(px, x + i + ox, y + 1 + j + oy, 0x000000u); }
                else put(px, x + i, y + 1 + j, 0xffffffu);
            }
        return;
    }
    for (int pass = 0; pass < 2; pass++)
        for (int j = 0; j < 9; j++) for (int i = 0; i < 9; i++) {
            int mi, mj; get(i, j, mi, mj);
            if (!m[mj][mi]) continue;
            if (pass == 0) { for (int oy = -1; oy <= 1; oy++) for (int ox = -1; ox <= 1; ox++) put(px, x + i + ox, y + 1 + j + oy, 0x000000u); }
            else put(px, x + i, y + 1 + j, 0xffffffu);
        }
}
// right-aligned note (e.g. "CLOSE"); the "(U, UF, UB)" direction list is drawn with arrows
void menu_draw_note(uint32_t *px, int xr, int y, const std::string &d, uint32_t c)
{
    const std::string key = "(U, UF, UB)";
    size_t k = d.find(key);
    if (k == std::string::npos) { menu_text(px, xr - menu_text_width(d), y, d, c); return; }
    std::string pre = d.substr(0, k) + "(", post = ")";
    const int aw = 12, comma = menu_text_width(",") + 3;
    int w = menu_text_width(pre) + 3 * aw + 2 * comma + menu_text_width(post);
    int x = xr - w;
    menu_text(px, x, y, pre, c); x += menu_text_width(pre);
    draw_arrow(px, x, y, 'U'); x += aw; menu_text(px, x - 1, y, ",", c); x += comma;
    draw_arrow(px, x, y, 'r'); x += aw; menu_text(px, x - 1, y, ",", c); x += comma;
    draw_arrow(px, x, y, 'l'); x += aw;
    menu_text(px, x, y, post, c);
}
int menu_draw_input(uint32_t *px, int x, int y, const std::string &in)
{
    int x0 = x;
    size_t p = 0;
    while (p < in.size()) {
        if (in[p] == ' ') { p++; continue; }
        if (in[p] == '{') {
            size_t e = in.find('}', p); if (e == std::string::npos) e = in.size();
            std::string t = in.substr(p + 1, e - p - 1); for (char &c : t) if (c == '_') c = ' ';
            menu_text(px, x, y, t, 0x50b4ffu); x += menu_text_width(t) + 4; p = e + 1; continue;
        }
        size_t e = in.find(' ', p); if (e == std::string::npos) e = in.size();
        std::string t = in.substr(p, e - p); p = e;
        if (t == "F" || t == "B" || t == "U" || t == "D") { draw_arrow(px, x, y, t[0]); x += 12; }
        else if (t == "+") { menu_text(px, x, y, "+", 0xffffffu); x += menu_text_width("+") + 3; }
        else {
            uint32_t col = (t[0] == 'L' || t[0] == 'H') && t[1] == 'P' ? 0x2850e6u : (t == "BL" ? 0x46b45au : 0xd2822eu);   // punches red, kicks blue, block green
            int w = menu_text_width(t) + 3;
            menu_fill(px, x, y - 1, w, 12, 0xff000000u); menu_fill(px, x + 1, y, w - 2, 10, 0xff000000u | col);
            menu_text(px, x + 2, y, t, 0xffffffu); x += w + 3;
        }
    }
    return x - x0;
}

// font 0 = 11 px ROM font (small), 1 = 15 px ROM font (titles / big options); both as 32-bit row bitmaps, bit 31 = leftmost pixel
static int font_h(int f) { return f ? g_font_title.H : g_font_body.H; }
static int font_adv(int f, char ch) { return ch >= 32 && ch < 127 ? (f ? g_font_title.adv[ch - 32] : g_font_body.adv[ch - 32]) : 4; }
static uint32_t font_row(int f, char ch, int j) { return f ? g_font_title.rows[ch - 32][j] : g_font_body.rows[ch - 32][j]; }
int menu_text_width_f(const std::string &s, int f) { int w = 0; for (char ch : s) w += font_adv(f, ch); return w; }

// Text in one flat colour with a black drop shadow (down-right), like the texts of the game; integer scale.
void menu_text_big(uint32_t *px, int x, int y, const std::string &s, int sc, uint32_t col, int font)
{
    const int H = font_h(font); const uint32_t c = 0xff000000u | col;
    for (int pass = 0; pass < 2; pass++) {
        int cx = x;
        for (char ch : s) {
            if (ch < 32 || ch >= 127) { cx += 4 * sc; continue; }
            for (int j = 0; j < H; j++) {
                const uint32_t row = font_row(font, ch, j); if (!row) continue;
                for (int i = 0; i < 32; i++) {
                    if (!(row & (0x80000000u >> i))) continue;
                    for (int dy = 0; dy < sc; dy++) for (int dx = 0; dx < sc; dx++) {
                        const int o = pass == 0 ? sc : 0, X = cx + i * sc + dx + o, Y = y + j * sc + dy + o;
                        if (X < 0 || X >= Menu::W || Y < 0 || Y >= Menu::H) continue;
                        uint32_t &d = px[Y * Menu::W + X];
                        if (pass) d = c; else if ((d >> 24) < 0xc0) d = 0xc0000000u;
                    }
                }
            }
            cx += font_adv(font, ch) * sc;
        }
    }
}
// Big font at 1.5x (main menu), on the double-size canvas: every pixel of the letter is exactly 3x3 there, so nothing has to be blended.
static void text_mid(uint32_t *px, int x, int y, const std::string &s, uint32_t col)
{
    const int CW = Menu::W * 2, CH = Menu::H * 2;
    for (int pass = 0; pass < 2; pass++) {
        int cx = x;
        for (char ch : s) {
            if (ch >= 32 && ch < 127) for (int j = 0; j < g_font_title.H; j++) {
                const uint32_t row = font_row(1, ch, j); if (!row) continue;
                for (int i = 0; i < 32; i++) if (row & (0x80000000u >> i)) for (int k = 0; k < 9; k++) {
                    const int o = pass ? 0 : 3, X = cx + i * 3 + k % 3 + o, Y = y + j * 3 + k / 3 + o;
                    if (X < 0 || X >= CW || Y < 0 || Y >= CH) continue;
                    uint32_t &d = px[(size_t)Y * CW + X];
                    if (pass) d = 0xff000000u | col; else if ((d >> 24) < 0xc0) d = 0xc0000000u;
                }
            }
            cx += font_adv(1, ch) * 3;
        }
    }
}
static int text_w(const std::string &s, int sc, int f = 0) { return menu_text_width_f(s, f) * sc; }

// small 7x7 star: "#<filled><total>" values are drawn as stars (yellow = filled, dim = empty), right edge at xr
static void draw_stars(uint32_t *px, int xr, int y, int filled, int total)
{
    static const uint8_t ST[7] = {0x08, 0x08, 0x7f, 0x3e, 0x1c, 0x36, 0x22};
    for (int k = 0; k < total; k++) {
        int x0 = xr - (total - k) * 10;
        for (int pass = 0; pass < 2; pass++)
            for (int j = 0; j < 7; j++)
                for (int i = 0; i < 7; i++) {
                    if (!(ST[j] & (0x40 >> i))) continue;
                    int dx = x0 + i + (pass == 0 ? 1 : 0), dy = y + 1 + j + (pass == 0 ? 1 : 0);
                    if (dx < 0 || dx >= Menu::W || dy < 0 || dy >= Menu::H) continue;
                    if (pass == 0) { if ((px[dy * Menu::W + dx] >> 24) < 0xc0) px[dy * Menu::W + dx] = 0xc0000000u; }
                    else px[dy * Menu::W + dx] = (k < filled ? (j < 3 ? 0xff40f0ffu : 0xff00c8ffu) : 0xff404848u);
                }
    }
}

int Menu::scale() const { const MenuPage &pg = pages[cur]; return fancy && pg.big && pg.title.empty() && !pg.custom_draw ? 2 : 1; }

void Menu::draw(uint32_t *px) const
{
    if (scale() == 1) { draw_page(px); return; }
    std::vector<uint32_t> b((size_t)W * H); draw_page(b.data());           // everything but the entries, doubled
    for (int y = 0; y < H * 2; y++) for (int x = 0; x < W * 2; x++) px[(size_t)y * W * 2 + x] = b[(size_t)(y / 2) * W + x / 2];
    const MenuPage &pg = pages[cur]; const int n = (int)pg.e.size(), pitch = 64, y0 = H - ((n - 1) * pitch + 50) / 2 + 4;
    for (int i = 0; i < n; i++) {
        uint32_t c = i == pg.sel ? MENU_SEL : MENU_TEXT; if (pg.e[i].enabled && !pg.e[i].enabled()) c = (c >> 1) & 0x7f7f7fu;   // not available: 50% brightness
        text_mid(px, W - text_w(pg.e[i].label, 3, 1) / 2, y0 + i * pitch, pg.e[i].label, c);
    }
}

void Menu::draw_page(uint32_t *px) const
{
    for (int i = 0; i < W * H; i++) px[i] = 0;
    if (fancy) {
        const MenuPage &pg = pages[cur];
        if (!pg.nodim) menu_fill(px, 0, 0, W, H, 0x98000000u);
        int n = (int)pg.e.size();
        if (pg.custom_draw) { pg.custom_draw(px); return; }
        if (pg.big && pg.title.empty()) {}                            // main menu: its entries are drawn in draw()
        else if (pg.big) {                                            // pause: everything centred, both ways, over the frozen fight
            const int pitch = 24, gap = 34;
            int y0 = (H - (n - 1) * pitch - 17 - gap) / 2 + 2;
            menu_text_big(px, (W - text_w(pg.title, 1, 1)) / 2, y0, pg.title, 1, MENU_TITLE, 1); y0 += gap;
            for (int i = 0; i < n; i++) {
                const bool s = i == pg.sel, off = pg.e[i].enabled && !pg.e[i].enabled();
                uint32_t c = s ? MENU_SEL : MENU_TEXT; if (off) c = (c >> 1) & 0x7f7f7fu;   // not available: 50% brightness
                menu_text_big(px, (W - text_w(pg.e[i].label, 1, 1)) / 2, y0 + i * pitch, pg.e[i].label, 1, c, 1);
            }
        } else {
            menu_text_big(px, 24, 8, pg.title, 1, MENU_TITLE, 1);
            const int lf = pg.saturn ? 1 : 0, pitch = pg.saturn ? 20 : 16, y_first = pg.saturn ? 44 : 42, rh = pg.saturn ? 19 : 16;
            std::vector<int> vis; int selp = 0;
            for (int i = 0; i < n; i++) if (!pg.e[i].hidden) { if (i == pg.sel) selp = (int)vis.size(); vis.push_back(i); }
            int nv = (int)vis.size(), per = pg.saturn ? 11 : 14, first = std::max(0, std::min(selp - per / 2, nv - per));
            for (int k = first; k < nv && k < first + per; k++) {
                int i = vis[k];
                int y = y_first + (k - first) * pitch;
                bool s = i == pg.sel;
                if (s) { menu_fill(px, 20, y - 3, 360, rh, 0x6000a0ffu); }
                menu_text_big(px, 28, y - (pg.saturn ? 1 : 0), pg.e[i].label, 1, s ? MENU_SEL : MENU_TEXT, lf);
                if (pg.e[i].value) {
                    std::string v = pg.e[i].value();
                    if (v.size() == 3 && v[0] == '#') draw_stars(px, 374, y + (pg.saturn ? 3 : 0), v[1] - '0', v[2] - '0');
                    else if (!v.empty()) menu_text(px, 372 - menu_text_width(v), y + (pg.saturn ? 1 : 0), v, s ? MENU_SEL : MENU_TEXT);
                }
            }
        }
        if (!footer.empty()) menu_text(px, 12, 284, footer, 0x969696u);
        return;
    }
}


void menu_ps_button(uint32_t *px, int cx, int cy, int R, int which, bool on)
{
    static const uint32_t COL[4] = {0xf0a070u, 0x5a5af0u, 0xd88ce8u, 0xa8d050u};      // 0xBBGGRR: blue, red, pink, green
    const float r = R * .56f, t = R * .11f;                                         // half size of the symbol and half width of its line
    auto seg = [](float x, float y, float ax, float ay, float bx, float by) { const float dx = bx - ax, dy = by - ay, k = std::max(0.f, std::min(1.f, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy))); return hypotf(x - ax - k * dx, y - ay - k * dy); };
    for (int j = -R - 1; j <= R + 1; j++) for (int i = -R - 1; i <= R + 1; i++) {
        int disc = 0, sym = 0;                                                      // 4x4 samples per pixel
        for (int b = 0; b < 4; b++) for (int a = 0; a < 4; a++) {
            const float x = i + (a - 1.5f) / 4, y = j + (b - 1.5f) / 4; if (x * x + y * y > R * R) continue;
            disc++; float d;
            if (which == 0) d = std::min(seg(x, y, -r * .8f, -r * .8f, r * .8f, r * .8f), seg(x, y, -r * .8f, r * .8f, r * .8f, -r * .8f));
            else if (which == 1) d = fabsf(hypotf(x, y) - r);
            else if (which == 2) d = fabsf(std::max(fabsf(x), fabsf(y)) - r * .8f);
            else { const float h = r * 1.05f, top = -h, bot = h * .55f; d = std::min(seg(x, y, 0, top, h, bot), std::min(seg(x, y, h, bot, -h, bot), seg(x, y, -h, bot, 0, top))); }
            if (d <= t) sym++;
        }
        const uint32_t half = on ? 0xffffffu : 0x7f7f7fu, sh = on ? 0 : 1;
        if (disc) menu_fill(px, cx + i, cy + j, 1, 1, (uint32_t)(disc * 255 / 16) << 24 | 0x302a28u);
        if (sym) menu_fill(px, cx + i, cy + j, 1, 1, (uint32_t)(sym * 255 / 16) << 24 | ((COL[which & 3] >> sh) & half));
    }
}
