// Technical menu (ESC): a bar with the icon of the app, tabs, a list of options and a panel that explains the chosen one. It draws itself into an RGBA buffer
// (0xAABBGGRR, straight alpha) of any width and 672 rows, and knows nothing about SDL: the front-end gives it keys and the mouse. The letters are the small and
// the big font of the game (romfont.h).
#pragma once
#include <algorithm>
#include <functional>
#include <math.h>
#include <stdint.h>
#include <string>
#include <vector>
#include "menu.h"
#include "png.h"
#include "romfont.h"

struct TechItem {
    enum Kind { Section, Toggle, List, Action, Key } kind = Action;
    std::string label, help;
    std::vector<std::string> values;             // List
    std::function<int()> get;                    // Toggle: 0 / 1; List: index
    std::function<void(int)> set;
    int def = 0;                                 // factory value
    std::function<void()> act;                   // Action, Key (starts waiting for a key)
    std::function<std::string()> text;           // Key: what is assigned now
    std::function<bool()> waiting, is_default;   // Key
    std::function<void()> to_default;            // Key
    bool danger = false, ask = false;            // drawn in red; asks "are you sure?" first
};
struct TechTab { std::string name; std::vector<TechItem> items; int sel = -1, top = 0; };
enum class TechKey { Up, Down, Left, Right, Ok, Back, PrevTab, NextTab, Default, Close };

class TechMenu {
public:
    static constexpr int H = 672;
    bool open = false;
    std::vector<TechTab> tabs;
    Image icon;                                  // icon of the app, already at ICON x ICON pixels
    static constexpr int ICON = 42;
    std::function<void()> on_close, on_reset, on_quit;
    bool ps = false;                             // PlayStation names in the help line

    void show() { open = true; zone = LIST; armed = -1; asking = false; for (auto &t : tabs) if (t.sel < 0) t.sel = step(t, -1, 1); }
    void close() { if (!open) return; open = false; hits.clear(); asking = false; armed = -1; if (on_close) on_close(); }

    void key(TechKey k)
    {
        if (!open) return;
        TechTab &t = tabs[tab];
        if (k == TechKey::Close) { close(); return; }
        if (asking) {
            if (k == TechKey::Up || k == TechKey::Down) yes = !yes;
            else if (k == TechKey::Back) { asking = false; hits.clear(); }
            else if (k == TechKey::Ok) { asking = false; hits.clear(); if (yes && t.items[t.sel].act) t.items[t.sel].act(); }
            return;
        }
        if (k == TechKey::PrevTab || k == TechKey::NextTab) { set_tab(tab + (k == TechKey::NextTab ? 1 : -1)); if (zone == BAR) zone = LIST; return; }
        if (k == TechKey::Back) { close(); return; }
        if (zone == BAR) {
            const int was = armed; armed = -1;
            if (k == TechKey::Left) bar = (bar + NBAR - 1) % NBAR; else if (k == TechKey::Right) bar = (bar + 1) % NBAR;
            else if (k == TechKey::Down) zone = TABS; else if (k == TechKey::Ok) press_bar(bar, was);
            return;
        }
        if (zone == TABS) {
            if (k == TechKey::Left) set_tab(tab - 1); else if (k == TechKey::Right) set_tab(tab + 1);
            else if (k == TechKey::Up) { zone = BAR; armed = -1; } else if (k == TechKey::Down || k == TechKey::Ok) zone = LIST;
            return;
        }
        TechItem &e = t.items[t.sel];
        switch (k) {
        case TechKey::Up: { const int n = step(t, t.sel, -1); if (n < 0) zone = TABS; else t.sel = n; break; }
        case TechKey::Down: { const int n = step(t, t.sel, 1); t.sel = n < 0 ? step(t, -1, 1) : n; break; }
        case TechKey::Left: case TechKey::Right: change(e, k == TechKey::Right ? 1 : -1, false); break;
        case TechKey::Ok: if (e.kind == TechItem::Action || e.kind == TechItem::Key) run(e); else change(e, 1, true); break;
        case TechKey::Default: if (e.kind == TechItem::Key) { if (e.to_default) e.to_default(); } else if (e.set) e.set(e.def); break;
        default: break;
        }
    }
    // Mouse, in pixels of the buffer: moving chooses, the left button confirms (button 1), the right one goes back (button 2)
    void mouse_move(int x, int y) { const Hit *h = find(x, y); if (h) point(*h); }
    void mouse_click(int x, int y, int button)
    {
        if (!open) return;
        if (button == 2) { key(TechKey::Back); return; }
        const Hit *f = find(x, y); if (!f) return; const Hit h = *f; const int was = armed; point(h);
        TechTab &t = tabs[tab];
        if (h.what == H_BAR) press_bar(h.i, was);
        else if (h.what == H_TAB) set_tab(h.i);
        else if (h.what == H_ASK) { yes = h.i == 1; key(TechKey::Ok); }
        else if (h.what == H_ROW) key(TechKey::Ok);
        else if (h.what == H_LESS || h.what == H_MORE) change(t.items[t.sel], h.what == H_MORE ? 1 : -1, false);
        else if (h.what == H_VALUE) { TechItem &e = t.items[t.sel]; if (e.set) e.set(h.i); }
    }
    void wheel(int d) { if (open && !asking) { zone = LIST; TechTab &t = tabs[tab]; const int n = step(t, t.sel, d < 0 ? 1 : -1); if (n >= 0) t.sel = n; } }

    void draw(uint32_t *buf, int width)
    {
        px = buf; W = width; hits.clear();
        for (int y = 0; y < H; y++) { const uint32_t c = 0xd6000000u | mix(0x2c2422, 0x1f1715, y, H - 1); for (int x = 0; x < W; x++) px[(size_t)y * W + x] = c; }
        const int X0 = 15, X1 = W - 15, SPLIT = X0 + (X1 - X0) * 680 / 1000;
        rrect(X0, 22, X1 - X0, 627, 12, 0xfa16100du);
        fill(SPLIT, 122, X1 - SPLIT, 489, 0xff1a130fu); fill(X0, 78, X1 - X0, 43, 0xff1a130fu);
        for (int y : {77, 121, 611}) fill(X0, y, X1 - X0, 1, LINE);
        fill(SPLIT - 1, 122, 1, 489, LINE);
        draw_bar(X0, X1); draw_tabs(X0);
        if (asking) draw_ask(X0, SPLIT); else draw_list(X0, SPLIT);
        draw_panel(SPLIT, X1); draw_foot(X0, X1);
    }

private:
    enum { BAR, TABS, LIST }; enum { NBAR = 4 };                       // Back, Reset, Quit, Resume
    enum { H_BAR, H_TAB, H_ROW, H_LESS, H_MORE, H_VALUE, H_ASK };
    struct Hit { int x, y, w, h, what, i; };
    static constexpr uint32_t BLUE = 0xffffc47cu, WHITE = 0xffffffffu, TEXT = 0xfff2ece8u, GREY = 0xffa8978du, SOFT = 0xffd2c2b8u, LINE = 0xff382c25u, SELBG = 0xff31241au, RED = 0xff9cb0f4u, DARK = 0xff1c1108u;
    uint32_t *px = nullptr; int W = 896, zone = LIST, tab = 0, bar = 3, armed = -1; bool asking = false, yes = false;
    std::vector<Hit> hits;

    static int step(const TechTab &t, int from, int d) { for (int i = from + d; i >= 0 && i < (int)t.items.size(); i += d) if (t.items[i].kind != TechItem::Section) return i; return -1; }
    void set_tab(int n) { const int c = (int)tabs.size(); tab = (n % c + c) % c; armed = -1; asking = false; hits.clear(); }     // no clicks on what is no longer there
    void press_bar(int i, int was)
    {
        if (i == 0 || i == 3) { close(); return; }
        if (was != i) { armed = i; return; }                            // the first press only turns it red
        armed = -1; close(); if (i == 1) { if (on_reset) on_reset(); } else if (on_quit) on_quit();
    }
    void run(TechItem &e) { if (e.ask) { asking = true; yes = false; hits.clear(); } else if (e.act) e.act(); }
    static void change(TechItem &e, int d, bool wrap)
    {
        if (!e.get || !e.set) return; const int v = e.get();
        if (e.kind == TechItem::Toggle) e.set(wrap ? !v : d > 0);
        else if (e.kind == TechItem::List) { const int n = (int)e.values.size(); e.set(wrap ? (v + 1) % n : std::max(0, std::min(n - 1, v + d))); }
    }
    static bool changed(const TechItem &e) { return e.kind == TechItem::Key ? e.is_default && !e.is_default() : e.get && e.get() != e.def; }
    const Hit *find(int x, int y) const { for (size_t k = hits.size(); k-- > 0;) { const Hit &h = hits[k]; if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) return &h; } return nullptr; }
    void point(const Hit &h)
    {
        if (h.what == H_BAR) { if (zone != BAR || bar != h.i) armed = -1; zone = BAR; bar = h.i; }
        else if (h.what == H_ROW || h.what == H_LESS || h.what == H_MORE) { zone = LIST; armed = -1; tabs[tab].sel = h.i; }
        else if (h.what == H_ASK) yes = h.i == 1;
    }

    // ---- drawing ----
    static uint32_t mix(uint32_t a, uint32_t b, int i, int n) { uint32_t r = 0; for (int s = 0; s < 24; s += 8) { const int p = a >> s & 255, q = b >> s & 255; r |= (uint32_t)(p + (q - p) * i / n) << s; } return r; }
    void dot(int x, int y, uint32_t c, int cov = 255)                    // "over", with the result still in straight alpha
    {
        if (x < 0 || x >= W || y < 0 || y >= H) return;
        const int a = (int)(c >> 24) * cov / 255; if (a <= 0) return; uint32_t &d = px[(size_t)y * W + x];
        if (a == 255) { d = c | 0xff000000u; return; }
        const int da = d >> 24, oa = a * 255 + da * (255 - a); uint32_t r = 0;
        for (int s = 0; s < 24; s += 8) r |= (uint32_t)((((c >> s & 255) * a * 255) + (d >> s & 255) * da * (255 - a)) / oa) << s;
        d = r | (uint32_t)(oa / 255) << 24;
    }
    void fill(int x, int y, int w, int h, uint32_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) dot(x + i, y + j, c); }
    void frame(int x, int y, int w, int h, uint32_t c) { fill(x, y, w, 2, c); fill(x, y + h - 2, w, 2, c); fill(x, y + 2, 2, h - 4, c); fill(x + w - 2, y + 2, 2, h - 4, c); }
    void rrect(int x, int y, int w, int h, float r, uint32_t c)
    {
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
            const float ex = std::max(0.f, std::max(r - (i + .5f), (i + .5f) - (w - r))), ey = std::max(0.f, std::max(r - (j + .5f), (j + .5f) - (h - r)));
            const float d = ex > 0 && ey > 0 ? hypotf(ex, ey) - r : -1; const int cov = d <= -.5f ? 255 : d >= .5f ? 0 : (int)((.5f - d) * 255); dot(x + i, y + j, c, cov);
        }
    }
    // font: 0 small (capitals 8 rows high), 1 big (15). half = scale in halves (2 = 1x, 3 = 1.5x, 4 = 2x). y = top of the capitals.
    static int width(const std::string &s, int half, int font = 0) { return menu_text_width_f(s, font) * half / 2; }
    void text(int x, int y, const std::string &s, int half, uint32_t c, int font = 0)
    {
        const RomFont &f = font ? g_font_title : g_font_body; if (!font) y -= half; int cx = 0;       // the capitals of the small font start on row 2 of the cell
        for (char ch : s) {
            if (ch >= 32 && ch < 127) {
                const uint32_t *rows = f.rows[ch - 32]; const int adv = f.adv[ch - 32], x0 = cx * half / 2, x1 = (cx + adv) * half / 2;
                for (int j = 0; j < (f.H * half + 1) / 2; j++) for (int i = x0; i <= x1; i++) {        // 2x2 samples: exact at 2x, even strokes at 1.5x
                    int n = 0; for (int b = 0; b < 2; b++) for (int a = 0; a < 2; a++) { const int sx = (i * 2 + a) / half - cx, sy = (j * 2 + b) / half; if (sx >= 0 && sx < adv && sx < 32 && sy < f.H && rows[sy] & 0x80000000u >> sx) n++; }
                    if (n) dot(x + i, y + j, c, n * 255 / 4);
                }
                cx += adv;
            } else cx += 4;
        }
    }
    void chevron(int x, int y, int dir, uint32_t c) { for (int k = 0; k < 7; k++) { const int d = dir > 0 ? k : 6 - k; fill(x + d, y - 6 + k, 2, 2, c); fill(x + d, y + 6 - k, 2, 2, c); } }   // y = middle; 8 wide
    static std::vector<std::string> wrap(const std::string &s, int w, int half, int font)
    {
        std::vector<std::string> out; std::string line; size_t p = 0;
        while (p < s.size()) { size_t e = s.find(' ', p); if (e == std::string::npos) e = s.size(); const std::string word = s.substr(p, e - p), t = line.empty() ? word : line + " " + word; if (!line.empty() && width(t, half, font) > w) { out.push_back(line); line = word; } else line = t; p = e + 1; }
        if (!line.empty()) out.push_back(line); return out;
    }

    void bar_button(int i, int x, const std::string &s, uint32_t c, int w)
    {
        const bool on = zone == BAR && bar == i, red = armed == i;
        if (i == 3) { rrect(x, 30, w, 39, 8, BLUE); if (on) frame(x + 4, 34, w - 8, 31, DARK); }
        else if (on) { fill(x, 33, w, 33, red ? 0xff24265cu : SELBG); frame(x, 33, w, 33, BLUE); }
        const int tw = width(s, 4) - 4, tx = x + (w - tw) / 2 + (i == 0 ? 10 : 0);
        if (i == 0) chevron(tx - 20, 49, -1, c);
        text(tx, 42, s, 4, red ? WHITE : c); hits.push_back({x, 26, w, 48, H_BAR, i});
    }
    void draw_bar(int X0, int X1)
    {
        for (int y = 0; y < icon.h; y++) for (int x = 0; x < icon.w; x++) dot(X0 + 10 + x, 50 - icon.h / 2 + y, icon.px[(size_t)y * icon.w + x]);
        int x = X0 + 10 + ICON + 6; bar_button(0, x, "BACK", GREY, 116);
        const int res = 124; bar_button(3, X1 - 8 - res, "RESUME", DARK, res);
        x = X1 - 8 - res - 24 - 92; bar_button(2, x, "QUIT", RED, 92); x -= 12 + 108; bar_button(1, x, "RESET", TEXT, 108);
    }
    void draw_tabs(int X0)
    {
        int x = X0 + 30;
        for (int i = 0; i < (int)tabs.size(); i++) {
            const int w = width(tabs[i].name, 4) - 4; const bool on = i == tab;
            if (on && zone == TABS) { fill(x - 8, 83, w + 16, 33, SELBG); frame(x - 8, 83, w + 16, 33, BLUE); }
            text(x, 92, tabs[i].name, 4, on ? WHITE : GREY); if (on) fill(x - 8, 119, w + 16, 3, BLUE);
            hits.push_back({x - 12, 79, w + 24, 42, H_TAB, i}); x += w + 36;
        }
    }
    static constexpr int ROW = 36, LISTY = 132, LISTH = 474;
    static int row_h(const TechItem &e) { return e.kind == TechItem::Section ? 28 : ROW; }
    void draw_list(int X0, int SPLIT)
    {
        TechTab &t = tabs[tab]; const int n = (int)t.items.size(), LX = X0 + 13, RX = SPLIT - 15; int total = 0; std::vector<int> y0(n);
        for (int i = 0; i < n; i++) { y0[i] = total; total += row_h(t.items[i]); }
        const int first = t.sel > 0 && t.items[t.sel - 1].kind == TechItem::Section ? y0[t.sel - 1] : y0[t.sel];                 // keep the heading of the row in view
        t.top = std::max(0, std::min(std::max(0, total - LISTH), std::max(std::min(t.top, first), y0[t.sel] + ROW - LISTH)));
        for (int i = 0; i < n; i++) {
            const TechItem &e = t.items[i]; const int y = LISTY + y0[i] - t.top; if (y < LISTY - 2 || y + row_h(e) > LISTY + LISTH + 2) continue;
            if (e.kind == TechItem::Section) { text(LX + 8, y + 12, e.label, 2, GREY); continue; }
            const bool sel = i == t.sel, wait = e.waiting && e.waiting(); const int c = y + 17;
            if (sel) { fill(LX, y, RX - LX, 34, zone == LIST ? SELBG : 0xff1f1814u); if (zone == LIST) frame(LX, y, RX - LX, 34, BLUE); }
            hits.push_back({LX, y, RX - LX, ROW, H_ROW, i});
            if (changed(e)) rrect(LX + 7, c - 3, 6, 6, 3, BLUE);
            text(LX + 20, c - 8, e.label, 4, e.danger ? RED : TEXT);
            if (e.kind == TechItem::Toggle) { const bool on = e.get(); rrect(RX - 54, c - 11, 42, 22, 11, on ? BLUE : 0xff40312au); rrect(on ? RX - 32 : RX - 51, c - 8, 17, 17, 8.5f, on ? DARK : GREY); }
            else if (e.kind == TechItem::List) {
                const std::string v = e.values[e.get()]; const int mid = RX - 100, vw = width(v, 4) - 4; text(mid - vw / 2, c - 8, v, 4, TEXT);
                chevron(RX - 184, c - 1, -1, e.get() > 0 ? SOFT : 0xff50443cu); chevron(RX - 22, c - 1, 1, e.get() + 1 < (int)e.values.size() ? SOFT : 0xff50443cu);
                hits.push_back({RX - 196, y, 34, ROW, H_LESS, i}); hits.push_back({RX - 34, y, 34, ROW, H_MORE, i});
            } else if (e.kind == TechItem::Key) { const std::string v = wait ? "PRESS A KEY" : e.text(); text(RX - 14 - width(v, 4) + 4, c - 8, v, 4, wait ? BLUE : SOFT); }
        }
        if (total > LISTH) { fill(SPLIT - 11, 130, 4, 476, 0xff2b2623u); fill(SPLIT - 11, 130 + 476 * t.top / total, 4, 476 * LISTH / total, GREY); }
    }
    void draw_ask(int X0, int SPLIT)
    {
        const int LX = X0 + 13, RX = SPLIT - 15; text(LX + 8, 142, tabs[tab].items[tabs[tab].sel].label + ": ARE YOU SURE?", 3, RED);
        for (int i = 0; i < 2; i++) { const int y = 168 + i * ROW; if (yes == (i == 1)) { fill(LX, y, RX - LX, 34, SELBG); frame(LX, y, RX - LX, 34, BLUE); } text(LX + 20, y + 9, i ? "YES" : "NO", 4, i ? RED : TEXT); hits.push_back({LX, y, RX - LX, ROW, H_ASK, i}); }
    }
    void draw_panel(int SPLIT, int X1)
    {
        const int x = SPLIT + 20, w = X1 - 18 - x; int y = 142; std::string head, help; uint32_t hc = SOFT; const TechItem *it = nullptr;
        if (zone == BAR && !asking) {
            static const char *N[NBAR] = {"BACK", "RESET GAME", "QUIT GAME", "RESUME"}, *D[NBAR] = {"BACK TO THE GAME.", "STARTS THE BOARD AGAIN, AS IF SWITCHED OFF AND ON.", "CLOSES THE GAME. EVERYTHING IS SAVED BY ITSELF.", "CLOSES THIS MENU AND THE GAME GOES ON."};
            head = N[bar]; help = D[bar]; if (armed == bar) { help = bar == 1 ? "PRESS AGAIN TO RESET THE GAME." : "PRESS AGAIN TO QUIT THE GAME."; hc = BLUE; }
        } else if (zone == TABS && !asking) { head = tabs[tab].name; }
        else { it = &tabs[tab].items[tabs[tab].sel]; head = it->label; help = asking ? (yes ? it->help : "KEEPS EVERYTHING AS IT IS.") : it->help; if (it->waiting && it->waiting()) { help = "PRESS THE NEW KEY. ESC: UNCHANGED."; hc = BLUE; } }
        for (const std::string &l : wrap(head, w, 3, 1)) { text(x, y, l, 3, WHITE, 1); y += 30; }
        y += 4; for (const std::string &l : wrap(help, w, 3, 0)) { text(x, y, l, 3, hc); y += 21; }
        if (it && !asking && it->kind == TechItem::List) {
            const int cur = it->get(), n = (int)it->values.size(); y += 14; const int fit = std::max(1, (598 - y) / 28), top = std::max(0, std::min(n - fit, cur - fit / 2));
            for (int i = top; i < n && i < top + fit; i++, y += 28) {
                if (i == cur) fill(x - 8, y - 2, w + 16, 26, SELBG);
                text(x, y + 5, it->values[i], 3, i == cur ? WHITE : SOFT); if (i == it->def) text(x + w - width("DEFAULT", 2), y + 7, "DEFAULT", 2, GREY); hits.push_back({x - 8, y - 2, w + 16, 28, H_VALUE, i});
            }
        }
    }
    void draw_foot(int X0, int X1)
    {
        int x = X0 + 18; const int y = 624;
        auto say = [&](const std::string &s) { text(x, y, s, 3, GREY); x += width(s, 3); };
        auto sym = [&](int which) { x += 11; for (int j = -9; j <= 9; j++) for (int i = -9; i <= 9; i++) ps_dot(x, y + 6, i, j, which); x += 16; };
        say(ps ? "Q/E OR L1/R1: TAB" : "Q/E OR LB/RB: TAB"); x += 26;
        if (ps) { sym(1); say("BACK"); x += 26; sym(2); say("DEFAULT"); } else { say("B: BACK"); x += 26; say("X OR DEL: DEFAULT"); }
        x += 26; say("ESC: CLOSE");
        const int cw = width("CHANGED", 3); text(X1 - 16 - cw, y, "CHANGED", 3, GREY); rrect(X1 - 30 - cw, y + 3, 6, 6, 3, BLUE);
    }
    void ps_dot(int cx, int cy, int i, int j, int which)                 // circle or square of a PlayStation controller, 13 px
    {
        const float d = which == 1 ? fabsf(hypotf((float)i, (float)j) - 6) : fabsf(std::max(fabsf((float)i), fabsf((float)j)) - 5.5f); const int c = (int)((1.6f - d) * 255);
        if (c > 0) dot(cx + i, cy + j, which == 1 ? 0xff5a5af0u : 0xffd88ce8u, std::min(255, c));
    }
};
