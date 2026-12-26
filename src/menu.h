// Platform-independent menu: pages of entries, driven by abstract keys, drawn into a 400x300 RGBA buffer (0xAABBGGRR).
// Used by the PC/Mac (SDL) front-end, which builds its own pages (common entries come from add_common_entries).
#pragma once
#include <functional>
#include <stdint.h>
#include <string>
#include <vector>
#include "options.h"

enum class MenuKey { Up, Down, Left, Right, Ok, Back };
struct MenuPage;

struct MenuEntry {
    std::string label;
    std::function<std::string()> value;      // right-aligned text (may be empty / null)
    std::function<void(int dir)> act;        // dir: -1 left, +1 right or OK
    bool only_ok = false;                    // command entry: reacts to OK/right only (not left)
    bool leaves = false;                     // BACK / EXIT: sounds like going back
    bool hidden = false;                     // not shown / not selectable (e.g. main-menu-only options during a fight)
    std::function<bool()> enabled;           // null = always; false = drawn at half brightness and OK does nothing (e.g. VERSUS without two controllers)
    std::string why;                         // footer text shown when an unavailable entry is chosen
};
struct MenuPage {
    std::string title;
    std::vector<MenuEntry> e;
    int sel = 0;
    std::function<void(uint32_t *)> custom_draw;   // fully custom page (command list)
    std::function<bool(MenuKey)> custom_key;       // returns true when the key was handled
    bool saturn = false;                     // fancy style: row labels in the big font (OPTION)
    bool big = false;                        // fancy style: large centred items (main menu, pause)
    bool nodim = false;                      // fancy style: do not darken the picture behind the page (intro screen)
};

class Menu {
public:
    static constexpr int W = 400, H = 300;
    std::vector<MenuPage> pages;             // pages[0] = main
    bool open = false;
    bool locked = false;                     // leaving: no more keys until the sound has been heard (FrontMenu::leave)
    std::string footer = "Up/Down  Left/Right change  OK select  Back";
    bool fancy = false;                      // game-style look (flat text over the picture, no panel)
    std::function<void(int)> sfx;            // UI sounds: 0 move, 1 accept, 2 back
    std::function<void()> on_close;          // called when the menu closes (save settings etc.)

    void show() { open = true; locked = false; stack.clear(); cur = 0; }
    void show_page(int p) { open = true; locked = false; stack.clear(); cur = p; first(); }
    void hide() { if (open) { open = false; if (on_close) on_close(); } }
    void goto_page(int p) { stack.push_back(cur); cur = p; first(); }
    void back() { if (!stack.empty()) { cur = stack.back(); stack.pop_back(); } else hide(); }
    int current() const { return cur; }
    void key(MenuKey k);
    int scale() const;                       // the main menu is drawn on a canvas of twice the size (2), the rest at 1
    void draw(uint32_t *rgba) const;         // (W*scale) x (H*scale) pixels; transparent outside the panel is not used: the whole area is dimmed

    int page() const { return cur; }
    int player = 0;                         // who produced the next key (0 = player 1 / keyboard, 1 = player 2); used by the button page
private:
    void draw_page(uint32_t *rgba) const;
    void first() { MenuPage &g = pages[cur]; g.sel = 0; while (g.sel + 1 < (int)g.e.size() && g.e[g.sel].hidden) g.sel++; }   // first visible entry
    std::vector<int> stack;
    int cur = 0;
};

// tiny drawing helpers on the same buffer
void menu_fill(uint32_t *rgba, int x, int y, int w, int h, uint32_t abgr);   // alpha-blended
void menu_text(uint32_t *rgba, int x, int y, const std::string &s, uint32_t abgr);
int menu_text_width(const std::string &s);
// command-list notation (see cmdlist.h): arrows and button chips; returns the drawn width
void menu_draw_note(uint32_t *rgba, int xr, int y, const std::string &s, uint32_t abgr);
int menu_draw_input(uint32_t *rgba, int x, int y, const std::string &input);
void menu_text_big(uint32_t *rgba, int x, int y, const std::string &s, int scale, uint32_t bgr, int font = 0);   // font 0 = the small one of the prologue, 1 = titles and big options
constexpr uint32_t MENU_TITLE = 0x2929ffu, MENU_SEL = 0x00ffffu, MENU_TEXT = 0xe7e7e7u;   // 0xBBGGRR: the flat red, yellow and white of the game's texts
int menu_text_width_f(const std::string &s, int font);
void menu_ps_button(uint32_t *rgba, int cx, int cy, int radius, int which, bool on);   // round button with a symbol: 0 cross, 1 circle, 2 square, 3 triangle (same order as A B X Y)
