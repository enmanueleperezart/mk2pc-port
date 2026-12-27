#include "romdata.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <random>
#include <algorithm>
// "Front" menu (MvC-style): opens with START in attract mode over the title logo.
// Pages: main (ARCADE / OPTION ...) and OPTION. Later phases add entries (command list, ranking, sound test, practice, color edit).
#pragma once
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <functional>
#include "menu.h"
#include "tunit.h"
#include "cmdlist.h"
#include "titleloop.h"
#include "colorcfg.h"

// Background of the main menu: the arcade's real title screen played as a seamless loop recorded from the player's own ROM
// (title_loop.bin, made at the first start by make_title_loop_file in romdata.cpp). Until it exists the background is dark grey.
struct TitleCache {
    std::vector<uint32_t> img; int w = TUnit::W, h = TUnit::H; bool have = true;
    TitleLoop loop; bool animated = false;
    TitleCache()
    {
        img.assign((size_t)w * h, 0xff202020u);
    }
    bool load_loop(const std::string &path)
    {
        if (!loop.load(path)) return false;
        animated = true; loop.rgba(img.data()); return true;
    }
    void restart() { if (animated) { loop.reset(); loop.rgba(img.data()); } }
    // one displayed frame at ~60 Hz (the arcade ran the animation at 54.7 Hz; ratio handled by the caller if needed)
    bool tick() { if (!animated) return false; loop.step(); loop.rgba(img.data()); return true; }
};

#ifndef TENS
#define TENS 0x69ce
#define ONES 0x69d0
#endif
#ifndef T2
#define T2 0x6b1b
#define O2 0x6b1d
#endif
struct FrontMenu {
    Menu menu;
    TitleCache title;
    int inject = 0;                     // frames left of the automatic coin + START presses (ARCADE / PRACTICE)
    bool inject_boot = false;           // the game was just reset: wait for its boot before the coin
    bool prev_start = false;
    bool pause_open = false;            // the menu is the pause menu over a frozen fight
    bool practice = false, practice_pending = false;
    bool vs_fight_seen = false;
    bool versus = false, versus_pending = false;   // 2-player game started from the menu: the continue screen waits for the players
    bool full1 = false, full2 = false, low1 = false, low2 = false;      // practice: each health bar has reached full in this round
    int mode0_n = 0;
    bool versus_hold = false, hold_off = false; int hold_val = 9, prev_count = -1, prev_ones = -1;
    bool bp_phase = false, saw0 = false; int bp_n2 = 0, last_pm = 0;
    bool show_inf = false;                  // practice: draw an infinity sign where the timer is
    bool bp_skip = false, cover = false; int bp_n = 0;     // practice: tap START to skip the Battle Plan screen
    std::function<void(int, int)> sfxcmd;   // any two-byte sound command (voices)
    int intro_t = 0;                    // frames the intro screen (first START in attract) has been shown
    bool vs_cover = false; static constexpr bool versus_auto = true;   // always: after a VERSUS match the game goes back to the character select
    // START in attract mode: the title screen first (thunder of the intro), the menu after a second START.
    // The game's own cloud-and-lightning intro (attract, before the logo) plays the thunder effects (02,33)/(02,34)/(02,35) at fixed moments:
    // those are the only sounds of the intro page (no music, no voice).
    bool from_attract = false;          // the menu was opened from the attract mode: leaving it restarts the attract
    void thunder_tick()                 // called once per frame while the intro page is shown
    {
        static const int ev_t[] = {47, 71, 127, 143, 191}, ev_c[] = {0x34, 0x35, 0x33, 0x34, 0x35};
        int t = intro_t % 232;
        if (intro_t > 0 && t == 0 && sfxcmd) sfxcmd(2, 0x33);
        for (int i = 0; i < 5; i++) if (t == ev_t[i] && sfxcmd) sfxcmd(2, ev_c[i]);
    }
    void menu_tick()                    // once per arcade frame (54.7 Hz) while a menu is open, whatever the refresh rate of the display is
    {
        if (later && --later_t <= 0) { auto f = later; later = nullptr; menu.locked = false; f(); return; }
        sg_t++;
        if (menu.open && menu.current() == P_INTRO) { intro_t++; thunder_tick(); }
    }
    // Leaving through a reset of the game (or closing the program) silences the sound chip at once: wait half a second so that the sound is heard.
    std::function<void()> later; int later_t = 0;
    void leave(std::function<void()> f) { later = f; later_t = 26; menu.locked = true; }
    // "Restart game" of the technical menu: back to the attract mode, leaving ARCADE / VERSUS / PRACTICE
    void restart_attract() { practice = practice_pending = versus_pending = false; from_attract = false; fresh_start(); inject_boot = false; inject = 0; }
    void menu_closed()                  // Menu::on_close: leaving the main menu back to the attract starts the attract again, with sound
    {
        if (!from_attract) return;
        from_attract = false;
        fresh_start(); inject_boot = false; inject = 0;
    }
    void start_intro()
    {
        intro_t = 0;
        if (music) music(0);   // no music: only the thunder effects (thunder_tick) while the intro page is shown
        if (sfxcmd) sfxcmd(2, 0x33);
    }
    // ARCADE / VERSUS / PRACTICE chosen in the menu: always begin from a freshly reset game, so nothing of a previous (lost) arcade run stays in the
    // game's memory (ladder position, opponent, stage, round state) and none of this front-end's per-match flags survive either
    void fresh_start()
    {
        if (reset_game) reset_game();
        inject_boot = true;
        full1 = full2 = low1 = low2 = false; bp_phase = false; saw0 = false; bp_n = bp_n2 = 0; bp_skip = false; cover = false; vs_cover = false; show_inf = false;
        versus = false; vs_fight_seen = false; vs_stage = -1; sg_n = 0;
        custom[0] = custom[1] = false; pv_plain[0] = pv_plain[1] = false; force_hp[0] = force_hp[1] = 0; last_mode = 0; prev_sel_mode = false;   // the next character select starts clean
        versus_hold = hold_off = false; prev_count = -1; mode0_n = 0; last_pm = 0; input_block = false;
    }
    int st_i = 0;                       // sound test: selected track
    int cl_f = 0, cl_scroll = 0;        // command list: fighter, first visible line
    // Color Edit (CvS2-style): fighter grid -> palette strip -> RGB bars. START on a fighter in the character select = custom colors.
    FighterColors fc;
    Options *opt_ = nullptr;
    std::function<void()> autosave;     // platform: write the settings (ini) right after a color was confirmed
    int ce_g = 0, ce_focus = 0, ce_p = 0, ce_ch = 0, ce_blink = 0;   // grid cursor, 0 grid / 1 palette / 2 bars, strip cursor, bar row
    bool ce_dirty = false;
    bool custom[2] = {false, false};    // player 1 / 2 picked their fighter with START
    int force_hp[2] = {0, 0};           // frames left of the HIGH PUNCH we press for a START pick
    int last_mode = 0;
    bool prev_sel_mode = false, prev_st[2] = {false, false};
    std::function<void(int)> sfx;       // 0 move, 1 accept, 2 back
    std::function<void(int)> music;     // sound test: play music id (0 = stop)
    std::function<void()> reset_game;   // platform: reset the arcade (back to attract)

    // During a fight only the options that make sense mid-match are offered (the rest is for the main menu)
    int opt_page_hide[4] = {0, 0, 0, 0};
    void set_ingame(bool g)
    {
        MenuPage &op = menu.pages[P_OPTION];
        for (MenuEntry &e : op.e)      // during a fight only what makes sense there; the rest is in the OPTION of the main menu
            e.hidden = g && e.label != "SCREEN CONFIG" && e.label != "BUTTON CONFIG" && e.label != "AUDIO" && e.label != "VIBRATION" && e.label != "BACK";
    }
    bool use_title() const { return menu.open && !pause_open; }

    // RAM words of the arcade: 0x601f = 0 only in attract mode; 0x5e50 / 0x5e44 = P1 / P2 health (161 full);
    // 0x6b38 = P1 fighter id; 0x69ce/0x69d0 = round timer digits.
    // 0x601f is really the state of player 1 and 0x60dc the one of player 2: 0 not playing, 1 playing, 2 continue, 3 choosing a fighter, 4 just chosen.
    static constexpr int RAM_ST[2] = {0x601f, 0x60dc};
    static int sel_mode(const uint16_t *r) { const int a = r[RAM_ST[0]]; return a != 2 && r[RAM_ST[1]] == 3 ? 3 : a; }     // 3 while either of them is still choosing
    static bool attract(TUnit &tu) { return tu.ram_data()[0x601f] == 0; }
    static bool in_fight(TUnit &tu)
    {
        const uint16_t *r = tu.ram_data();
        return r[0x601f] == 1 && r[0x5e50] > 0 && r[0x5e50] <= 161 && r[0x5e44] > 0 && r[0x5e44] <= 161;
    }

    // Call once per loop iteration after the inputs were read. Returns true when a menu has just been opened
    // (the caller must stop emulating while a menu is open). The START bit is hidden from the game.
    bool poll_start(TUnit &tu)
    {
        bool st = (tu.in1 & 0x0004) == 0;
        bool edge = st && !prev_start; prev_start = st;
        if (!menu.open) pause_open = false;
        if (!menu.open && open_stage(tu)) return true;
        if (menu.open || inject > 0 || !edge) return false;
        if (attract(tu)) { tu.in1 |= 0x0004; pause_open = false; set_ingame(false); from_attract = true; menu.show_page(P_INTRO); start_intro(); return true; }
        if (in_fight(tu)) {
            tu.in1 |= 0x0004; pause_open = true; set_ingame(true);
            int id = tu.ram_data()[0x6028]; cl_f = id < 12 ? CMD_FROM_ID[id] : 0; cl_scroll = 0;
            menu.show_page(P_PAUSE); return true;
        }
        return false;
    }
    // Called for every emulated frame while the menu is closed: coin 1 then START 1 after ARCADE / PRACTICE was chosen.
    // After the automatic coin + START the player may still be holding the button that chose ARCADE / PRACTICE: ignore the real
    // controls until everything has been released once, otherwise the character select would pick the first fighter by itself.
    bool input_block = false;
    void filter_inputs(TUnit &tu)
    {
        if (!input_block) return;
        if (tu.in0 == 0xffff && tu.in1 == 0xffff && tu.in2 == 0xffff) input_block = false;
        else tu.in0 = tu.in1 = tu.in2 = 0xffff;
    }
    void apply_inject(TUnit &tu)
    {
        if (inject <= 0) return;
        if (inject == 1) input_block = true;
        int total = inject_boot ? 170 : 80, t = total - inject;
        int c0 = inject_boot ? 60 : 2, s0 = inject_boot ? 150 : 52;
        if (t >= c0 && t < c0 + 4) tu.in1 &= ~(versus_pending ? 0x0003 : 0x0001);
        if (t >= s0 && t < s0 + 4) tu.in1 &= ~(versus_pending ? 0x0024 : 0x0004);
        if (--inject == 0) inject_boot = false;
    }
    void restart_versus() { practice = practice_pending = false; versus = false; versus_pending = true; fresh_start(); inject = 170; vs_cover = true; }

    // ---- SELECT STAGE (VERSUS): once both fighters are chosen, before the "BATTLE" screen. The game takes the stage from word 0x61ac; as every VERSUS match starts
    // from a reset game, left alone it would always be the first one, The Dead Pool.
    std::vector<uint16_t> stage_pic;                                     // STAGES x STAGE_W x STAGE_H, see romdata.h (empty = names only)
    int sg_sel = STAGES, sg_put = 0, vs_stage = -1, sg_last = -1, sg_n = 0, sg_t = 0;      // sg_sel: 0..9 stage, 10 = RANDOM (kept from one match to the next)
    static const char *stage_name(int s)
    {
        static const char *n[STAGES + 1] = {"THE DEAD POOL", "KOMBAT TOMB", "WASTELAND", "THE TOWER", "LIVING FOREST", "THE ARMORY", "THE PIT II", "THE PORTAL", "KAHN'S ARENA", "GORO'S LAIR", "RANDOM"};
        return n[s % (STAGES + 1)];
    }
    bool load_stages(const std::string &path)
    {
        FILE *f = fopen(path.c_str(), "rb"); if (!f) return false;
        const size_t n = (size_t)STAGES * STAGE_W * STAGE_H + (size_t)TUnit::W * TUnit::H; std::vector<uint8_t> d(n * 2 + 5); const size_t r = fread(d.data(), 1, d.size(), f); fclose(f);
        if (r != n * 2 + 4 || memcmp(d.data(), "MKS2", 4)) return false;
        stage_pic.resize(n); for (size_t i = 0; i < n; i++) stage_pic[i] = (uint16_t)(d[4 + i * 2] | d[5 + i * 2] << 8);
        return true;
    }
    bool open_stage(TUnit &tu)                                           // true = the page has just been opened
    {
        const uint16_t *r = tu.ram_data(); const int a = r[RAM_ST[0]], b = r[RAM_ST[1]];
        if (!versus || inject > 0 || vs_fight_seen || !(a == 1 || a == 4) || !(b == 1 || b == 4)) { sg_n = 0; return false; }
        // The pictures of the chosen fighters flash first, but never beyond the moment when both are playing (1): soon after it the "BATTLE" screen reads the name of the
        // stage. When the countdown chooses for somebody the arcade goes straight to it.
        if (vs_stage >= 0 || (++sg_n < 12 && !(a == 1 && b == 1))) return false;
        sg_n = 0; pause_open = true; set_ingame(true); menu.show_page(P_STAGE); return true;
    }
    bool key_stage(MenuKey k)
    {
        auto snd = [this](int i) { if (sfx) sfx(i); };
        switch (k) {
        case MenuKey::Left: sg_sel = (sg_sel + STAGES) % (STAGES + 1); snd(0); break;
        case MenuKey::Right: sg_sel = (sg_sel + 1) % (STAGES + 1); snd(0); break;
        case MenuKey::Up: case MenuKey::Down: break;
        case MenuKey::Back: snd(2); leave([this] { menu.hide(); restart_versus(); }); break;   // back to the character select
        case MenuKey::Ok: {
            static std::mt19937 rng(std::random_device{}());
            int s = sg_sel; if (s == STAGES) do s = (int)(rng() % STAGES); while (s == sg_last);         // never the same one twice in a row
            sg_last = vs_stage = s; sg_put = 60; snd(1); menu.hide(); input_block = true; break; }
        }
        return true;
    }
    void draw_stage(uint32_t *px)
    {
        const int W = Menu::W; auto c32 = [](uint16_t c) { const uint32_t r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31; return 0xff000000u | (b << 3 | b >> 2) << 16 | (g << 3 | g >> 2) << 8 | (r << 3 | r >> 2); };
        auto center = [&](int y, const std::string &s, uint32_t c) { menu_text_big(px, (W - menu_text_width_f(s, 1)) / 2 + 1, y + 1, s, 1, 0, 1); menu_text_big(px, (W - menu_text_width_f(s, 1)) / 2, y, s, 1, c, 1); };
        const int PX = (W - STAGE_W) / 2, PY = 28; const bool rnd = sg_sel == STAGES, pics = !stage_pic.empty(); const int show = rnd ? sg_t / 8 % STAGES : sg_sel;   // RANDOM: they go by
        if (pics) for (int y = 0; y < Menu::H; y++) for (int x = 0; x < W; x++) px[y * W + x] = c32(stage_pic[(size_t)STAGES * STAGE_W * STAGE_H + (size_t)(y * TUnit::H / Menu::H) * TUnit::W + x]);   // stone wall
        auto shade = [&](int x, int y, int num, int add) { uint32_t &d = px[y * W + x]; uint32_t o = 0xff000000u; for (int s = 0; s <= 16; s += 8) o |= (uint32_t)std::min(255, (int)(d >> s & 255) * num / 16 + add) << s; d = o; };
        auto frame = [&](int x0, int y0, int w, int h, int n) {              // sunken frame cut in the stone: dark above, light below, like those of the "BATTLE" screen
            for (int k = 0; k < n; k++) {
                for (int x = x0 - n + k; x < x0 + w + n - k; x++) { shade(x, y0 - n + k, 8, 0); shade(x, y0 + h + n - 1 - k, 16, 45); }
                for (int y = y0 - n + k + 1; y < y0 + h + n - 1 - k; y++) { shade(x0 - n + k, y, 16, 24); shade(x0 + w + n - 1 - k, y, 16, 24); }
            }
        };
        center(4, "SELECT STAGE", MENU_TITLE);
        frame(PX, PY, STAGE_W, STAGE_H, 4); menu_fill(px, PX, PY, STAGE_W, STAGE_H, 0xff000000u);
        const int NW = 210, NX = (W - NW) / 2, NY = 214, NH = 19; frame(NX, NY, NW, NH, 1); for (int y = NY; y < NY + NH; y++) for (int x = NX; x < NX + NW; x++) shade(x, y, 7, 0);   // plate of the name
        if (pics) for (int y = 0; y < STAGE_H; y++) for (int x = 0; x < STAGE_W; x++) px[(PY + y) * W + PX + x] = c32(stage_pic[((size_t)show * STAGE_H + y) * STAGE_W + x]);
        center(216, stage_name(sg_sel), 0x00f000u);                            // green, like the name of the zone in the "BATTLE" screen
        const int TW = 32, TH = 26, GAP = 3, X0 = (W - (STAGES + 1) * TW - STAGES * GAP) / 2, Y0 = 240;       // all of them in a row
        for (int k = 0; k <= STAGES; k++) {
            const int x0 = X0 + k * (TW + GAP); const bool on = k == sg_sel;
            menu_fill(px, x0 - 1, Y0 - 1, TW + 2, TH + 2, on ? 0xff000000u | MENU_SEL : 0xff303030u); menu_fill(px, x0, Y0, TW, TH, 0xff000000u);
            if (k < STAGES && pics) for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) {      // reduced 6:1 (average), from the middle of the picture
                int r = 0, g = 0, b = 0; for (int j = 0; j < 6; j++) for (int i = 0; i < 6; i++) { const uint16_t c = stage_pic[((size_t)k * STAGE_H + 12 + y * 6 + j) * STAGE_W + 64 + x * 6 + i]; r += c >> 10 & 31; g += c >> 5 & 31; b += c & 31; }
                const uint32_t c = 0xff000000u | (uint32_t)(b * 255 / 1116) << 16 | (uint32_t)(g * 255 / 1116) << 8 | (uint32_t)(r * 255 / 1116);
                px[(Y0 + y) * W + x0 + x] = on ? c : 0xff000000u | (c >> 1 & 0x7f7f7f);
            } else if (k == STAGES) menu_text_big(px, x0 + (TW - menu_text_width_f("?", 1)) / 2, Y0 + 5, "?", 1, on ? MENU_SEL : MENU_TEXT, 1);
        }
        hint(px, "ARROWS STAGE   OK FIGHT   B FIGHTERS", 0xe7e7e7u);
    }
    // VERSUS: START (either player) on the CONTINUE screen starts a new 2-player match (both join) instead of the one-player ladder
    void versus_inputs(TUnit &tu)
    {
        if (!versus || inject > 0) return;
        const uint16_t *r = tu.ram_data();
        if (r[0x601f] == 1 && vs_stage >= 0) vs_fight_seen = true;                 // (from the "BATTLE" screen on)
        // after a match the game may also drop straight into the attract mode (no continue screen at all): that counts as well
        if (versus_auto && (tu.cont_panel || r[0x601f] == 2 || (r[0x601f] == 1 && r[0x6873] == 57376) || (r[0x601f] == 0 && vs_fight_seen))) {   // no continue screen in VERSUS: the game is restarted straight into the character select
            // never the ladder / continue: start VERSUS again exactly as the menu does (game reset: the character select comes back and the
            // sound chip is reset too, so the music is there again)
            restart_versus();
            return;
        }
        if (r[0x601f] != 2 && !(r[0x601f] == 1 && versus_hold)) return;   // CONTINUE screen (1P lost) or the "PRESS START TO KONTINUE" screen after a 2P match
        if (!(tu.in1 & 0x0004) || !(tu.in1 & 0x0020)) { tu.in1 &= ~0x0027; hold_off = true; }   // someone decided: let the countdown be the game's again   // either START -> both STARTs (and both coins)
    }
    // Character select: START (instead of a normal button) chooses the fighter with the custom colors. The arcade ignores START there,
    // so it is turned into HIGH PUNCH for a few frames; a normal button chooses the original colors.
    void select_hook(TUnit &tu)
    {
        const uint16_t *r = tu.ram_data();
        int mode = sel_mode(r);
        bool sm = mode == 3;
        // a fresh selection (coming from attract / the continue screen) forgets the previous picks; the screens between ladder fights
        // (which may also report mode 3, arriving from a fight) must not
        if (sm && !prev_sel_mode && last_mode != 1 && last_mode != 4) { custom[0] = custom[1] = false; pv_plain[0] = pv_plain[1] = false; pv_fresh = true; }
        if (!sm && mode != 4 && mode != 1) pv_fresh = false;
        prev_sel_mode = sm;
        if (mode != 3) last_mode = mode;
        for (int p = 0; p < 2; p++) {
            bool st = (tu.in1 & (p ? 0x0020 : 0x0004)) == 0;
            bool edge = st && !prev_st[p]; prev_st[p] = st;
            if (!sm || inject > 0 || r[RAM_ST[p]] != 3) { force_hp[p] = 0; continue; }
            uint16_t hp = p ? 0x1000 : 0x0010, btn0 = p ? 0x7000 : 0x0070, btn2 = p ? 0x0030 : 0x0003;
            bool normal = ((tu.in0 & btn0) != btn0) || ((tu.in2 & btn2) != btn2);
            if (edge) { force_hp[p] = 4; custom[p] = true; pv_plain[p] = false; }
            else if (normal && force_hp[p] == 0) { custom[p] = false; pv_plain[p] = true; }
            if (force_hp[p] > 0) { tu.in1 |= (p ? 0x0020 : 0x0004); tu.in0 &= ~hp; force_hp[p]--; }
        }
    }
    // Color Edit on the screen. The arcade does not keep a fighter in a fixed palette block (it moves with the stage, the round and the kind of match) and the
    // same blocks are reused by the scenery, the Battle Plan, the portraits, hit effects... So nothing is remembered from one frame to the next: every
    // frame, every block is compared entry by entry with the two palettes that each fighter has in the ROM (the normal one and the one for a fighter
    // that is on both sides), and it is coloured only while it holds one of them. The rest (electrocuted, frozen, burnt, faded...) stays as in the arcade.
    std::vector<uint16_t> ce_put = std::vector<uint16_t>(128 * 64);   // colours written by us (bit 15 set), to undo exactly those
    static int ce_holds(const uint16_t *g, const FighterColors::F &fx)   // 0 no, 1 the normal palette, 2 the alternative one
    {
        const int n = (int)fx.list.size(); if (n < 8) return 0;
        int best = 0, lim = n / 5;                                             // up to a fifth may differ (effects on part of the palette); the closest of the two
        for (int k = 0; k < (fx.have_alt ? 2 : 1); k++) {                      // wins: those of Cage, Jax and Baraka differ in very few entries
            const uint16_t *t = k ? fx.alt : fx.base; int bad = 0;
            for (int i : fx.list) if (g[i] != t[i] && ++bad > lim) break;
            if (bad <= lim) { best = k + 1; if (!bad) break; lim = bad - 1; }
        }
        return best;
    }
    bool pv_plain[2] = {false, false}, pv_fresh = false;
    bool ce_wanted(const uint16_t *r, int mode, int id, int kind) const
    {
        const bool m0 = r[0x6028] == id, m1 = r[0x60e5] == id;
        // character select: the edited colours are shown until a normal button is pressed
        auto shown = [&](int p) { return custom[p] || (mode == 3 && pv_fresh && !pv_plain[p]); };
        if (m0 && m1) return shown(kind == 2 ? 1 : 0);                         // the same fighter on both sides: player 2 wears the alternative palette
        if (mode == 3 && !m0 && !m1) return shown(0) && shown(1);
        return (m0 && shown(0)) || (m1 && shown(1));
    }
    // CHARACTER RANKING: matches and match wins per fighter, human players only (P1 always, P2 when the arcade flags it as a person: word 0x60dc).
    // A match is counted when the health bars fill up after the intro; a round is won when the other fighter's bar reaches 0 while ours is
    // not; two round wins = match win. PRACTICE is not counted.
    bool st_active = false, st_saw0 = false, st_prev_ok = false; int st_rw[2] = {0, 0}, st_id[2] = {-1, -1}; bool st_human[2] = {true, false}; int st_lastmode = -1;
    void track_stats(TUnit &tu)
    {
        if (!opt_) return;
        const uint16_t *r = tu.ram_data(); int mode = r[0x601f];
        if (mode != 1) { st_active = false; st_saw0 = false; st_prev_ok = false; st_lastmode = mode; return; }
        if (st_lastmode != 1) { st_active = false; st_saw0 = false; st_prev_ok = false; }
        st_lastmode = 1;
        int h1 = r[0x5e50], h2 = r[0x5e44];
        if (practice || practice_pending) { st_active = false; return; }
        if (h1 == 0 && h2 == 0) { st_saw0 = true; st_prev_ok = false; if (!st_active) return; }
        if (!st_active) {
            if (st_saw0 && h1 > 0 && h2 > 0 && h1 <= 161 && h2 <= 161) {
                st_active = true; st_rw[0] = st_rw[1] = 0; st_prev_ok = true;
                st_id[0] = r[0x6028]; st_id[1] = r[0x60e5];
                st_human[0] = true; st_human[1] = versus || r[0x60dc] != 0;
                bool ch = false;
                for (int p = 0; p < 2; p++) if (st_human[p] && st_id[p] >= 0 && st_id[p] < 12) { opt_->rank_f[st_id[p]]++; ch = true; }
                if (ch && autosave) autosave();
            }
            return;
        }
        bool ok = h1 > 0 && h2 > 0;
        if (st_prev_ok && !ok) {
            int w = (h1 > 0 && h2 == 0) ? 0 : (h2 > 0 && h1 == 0) ? 1 : -1;
            if (w >= 0 && ++st_rw[w] >= 2) {
                if (st_human[w] && st_id[w] >= 0 && st_id[w] < 12) { opt_->rank_w[st_id[w]]++; if (autosave) autosave(); }
                st_active = false; st_saw0 = false;
            }
        }
        st_prev_ok = ok;
    }
    bool rk_confirm = false;
    void draw_rank(uint32_t *px)
    {
        menu_text_big(px, 24, 8, "CHARACTER RANKING", 1, MENU_TITLE, 1);
        if (!opt_) return;
        std::vector<int> ord(12); for (int i = 0; i < 12; i++) ord[i] = i;
        std::stable_sort(ord.begin(), ord.end(), [this](int a, int b) { return opt_->rank_f[a] != opt_->rank_f[b] ? opt_->rank_f[a] > opt_->rank_f[b] : opt_->rank_w[a] > opt_->rank_w[b]; });
        int mx = 1; for (int i = 0; i < 12; i++) mx = std::max(mx, opt_->rank_f[i]);
        auto putp = [&](int x, int y, uint32_t c) { if (x >= 0 && x < Menu::W && y >= 0 && y < Menu::H) px[y * Menu::W + x] = c; };
        int totf = 0, totw = 0; for (int i = 0; i < 12; i++) { totf += opt_->rank_f[i]; totw += opt_->rank_w[i]; }
        menu_text(px, 12, 34, "FIGHTER", 0x969696u); menu_text(px, 150, 34, "USAGE", 0x969696u); menu_text(px, 300, 34, "FIGHTS", 0x969696u); menu_text(px, 350, 34, "WINS", 0x969696u);
        for (int n = 0; n < 12; n++) {
            int id = ord[n], y = 46 + n * 19, g = -1;
            if (fc.have) for (int k = 0; k < (int)fc.f.size(); k++) if (fc.f[k].id == id) g = k;
            int f = opt_->rank_f[id], w = opt_->rank_w[id];
            menu_fill(px, 10, y, 380, 18, n % 2 ? 0x30000000u : 0x50000000u);
            char b[8]; snprintf(b, sizeof b, "%d", n + 1); menu_text(px, 13 - (n >= 9 ? 3 : 0), y + 5, b, 0xb4b4b4u);
            if (g >= 0) {   // portrait thumbnail 14x16
                const auto &fg = fc.f[g];
                for (int yy = 0; yy < 16; yy++) for (int xx = 0; xx < 14; xx++) {
                    int sx0 = xx * FighterColors::F::PW / 14, sx1 = std::max(sx0 + 1, (xx + 1) * FighterColors::F::PW / 14);
                    int sy0 = yy * FighterColors::F::PH / 16, sy1 = std::max(sy0 + 1, (yy + 1) * FighterColors::F::PH / 16);
                    int rr = 0, gg = 0, bb = 0, nn = 0;
                    for (int y2 = sy0; y2 < sy1; y2++) for (int x2 = sx0; x2 < sx1; x2++) { uint16_t v = fg.port[(size_t)y2 * FighterColors::F::PW + x2]; rr += (v >> 10) & 31; gg += (v >> 5) & 31; bb += v & 31; nn++; }
                    putp(26 + xx, y + 1 + yy, rgb555_abgr((uint16_t)(((rr / nn) << 10) | ((gg / nn) << 5) | (bb / nn))));
                }
                menu_text_big(px, 46, y + 4, FighterColors::name(g), 1, MENU_TEXT);
            }
            int bx = 150, bw = 140;
            menu_fill(px, bx, y + 5, bw, 8, 0x80000000u);
            int lf = f * bw / mx, lw = f ? w * bw / mx : 0;
            if (f && lf < 1) lf = 1;
            // fights = blue bar; the wins part (yellow) fades into the blue with a gradient around the win mark
            const int GW = 10;
            for (int xx = 0; xx < lf; xx++) {
                double t = lw <= 0 ? 1.0 : lw >= lf ? 0.0 : std::min(1.0, std::max(0.0, (xx - (lw - GW) + 0.5) / (2.0 * GW)));
                int cr = (int)(0xff + (0x40 - 0xff) * t), cg = (int)(0xe0 + (0x90 - 0xe0) * t), cb = (int)(0x60 + (0xc8 - 0x60) * t);
                menu_fill(px, bx + xx, y + 5, 1, 8, 0xff000000u | (uint32_t)cb << 16 | (uint32_t)cg << 8 | (uint32_t)cr);
            }
            snprintf(b, sizeof b, "%d", f); menu_text(px, 300, y + 5, b, f ? 0xffffffu : 0x707070u);
            snprintf(b, sizeof b, "%d", w); menu_text(px, 350, y + 5, b, w ? 0xffffffu : 0x707070u);
        }
        char tb[64]; snprintf(tb, sizeof tb, "TOTAL %d FIGHTS  %d WINS", totf, totw);
        menu_text(px, 12, 276, tb, 0xb4b4b4u);
        hint(px, rk_confirm ? "OK AGAIN: ERASE ALL   OTHER KEY: CANCEL" : "OK RESET   B BACK", rk_confirm ? 0x60e0ffu : 0x969696u);
    }
    bool key_rank(MenuKey k)
    {
        if (!opt_) return false;
        if (k == MenuKey::Ok) {
            if (!rk_confirm) { rk_confirm = true; if (sfx) sfx(0); }
            else { for (int i = 0; i < 12; i++) opt_->rank_f[i] = opt_->rank_w[i] = 0; rk_confirm = false; if (autosave) autosave(); if (sfx) sfx(1); }
            return true;
        }
        if (rk_confirm) { rk_confirm = false; if (k == MenuKey::Back) { if (sfx) sfx(2); } return k == MenuKey::Back; }
        return false;
    }
    // Fades to black: the game takes every palette down in steps, so none is the fighter's any more. A block that was coloured and now holds the same palette evenly
    // darker keeps the edited colours, just as dark.
    struct CeSrc { int f = -1, kind = 0; }; CeSrc ce_src[128];
    static int ce_faded(const uint16_t *g, const uint16_t *t, const std::vector<int> &list)      // level of light, 0..256; -1 = it is something else
    {
        long a = 0, b = 0; for (int i : list) for (int sh = 0; sh <= 10; sh += 5) { a += g[i] >> sh & 31; b += t[i] >> sh & 31; }
        if (!b || a >= b) return -1;
        const int k = (int)(a * 256 / b); int bad = 0; const int lim = (int)list.size() / 6;
        for (int i : list) for (int sh = 0; sh <= 10; sh += 5) if (abs((int)(g[i] >> sh & 31) * 256 - (int)(t[i] >> sh & 31) * k) > 640 && ++bad > lim) return -1;
        return k;
    }
    void apply_colors(TUnit &tu)
    {
        const uint16_t *r = tu.ram_data(), *gm = tu.pal_game_data(); uint16_t *pal = tu.pal_data(); const int mode = sel_mode(r);
        const bool on = opt_ && fc.have && mode >= 1 && mode <= 4;
        for (int b = 0; b < 128; b++) {
            const uint16_t *g = gm + b * 256; uint16_t *o = pal + b * 256, *put = &ce_put[(size_t)b * 64];
            const FighterColors::F *fx = nullptr; int kind = 0, light = 256; bool want = false;
            if (on) for (const auto &q : fc.f) if ((kind = ce_holds(g, q))) { fx = &q; break; }
            if (fx) { want = ce_wanted(r, mode, fx->id, kind); ce_src[b].f = want ? (int)(fx - fc.f.data()) : -1; ce_src[b].kind = kind; }
            else if (ce_src[b].f >= 0 && opt_) {
                fx = &fc.f[ce_src[b].f]; kind = ce_src[b].kind;
                light = ce_faded(g, kind == 2 ? fx->alt : fx->base, fx->list); want = light >= 0;
                if (!want) { ce_src[b].f = -1; fx = nullptr; }
            }
            const uint16_t *t = kind == 2 ? (fx ? fx->alt : nullptr) : (fx ? fx->base : nullptr);
            for (int i = 1; i < 64; i++) {
                uint16_t c = want && fx->used[i] && (light < 256 || g[i] == t[i]) ? opt_->cedit[fx->id][i] : 0;
                if (c && light < 256) c = (uint16_t)(0x8000 | ((c >> 10 & 31) * light >> 8) << 10 | ((c >> 5 & 31) * light >> 8) << 5 | ((c & 31) * light >> 8));
                if (c) { o[i] = c & 0x7fff; put[i] = c | 0x8000; }
                else if (put[i]) { if (o[i] == (put[i] & 0x7fff)) o[i] = g[i]; put[i] = 0; }
            }
        }
    }
    void skip_battle_plan(TUnit &tu)
    {
        if (!bp_skip) { bp_n = 0; return; }
        if ((bp_n++ % 10) < 3) { tu.in1 &= ~0x0004; tu.in0 &= ~0x0070; }
    }

    // Per emulated frame: round timer limit / infinite time, and practice mode (infinite health, frozen timer).
    void per_frame(TUnit &tu, const Options &o)
    {
        uint16_t *r = tu.ram_data();
        int mode = r[0x601f];
        tu.set_credit_text(mode == 0 ? 1 : 2);   // credit line: blank on the attract screens, PRESS START elsewhere (continue)
        if (versus && inject <= 0 && (tu.cont_panel || mode == 2)) vs_cover = true;   // the frame that already holds a piece of the continue screen is never shown
        for (int p = 0; p < 2; p++) { const int id = r[p ? 0x60e5 : 0x6028]; tu.death_custom[p] = opt_ && custom[p] && id < 12 ? opt_->cedit[id] : nullptr; }
        if (fc.have && !fc.f.empty() && !fc.f[0].have_alt)
            for (auto &q : fc.f) if (const uint16_t *b = q.id < 12 ? tu.rom_pal(0x20f66, q.id) : nullptr) { memcpy(q.alt, q.base, sizeof q.alt); memcpy(q.alt + 1, b + 1, 126); q.have_alt = true; }
        apply_colors(tu);
        tu.death_colors();                     // after apply_colors: the sprites of the victims have palettes of their own
        track_stats(tu);
        bool entered1 = mode == 1 && last_pm != 1; last_pm = mode;   // the fight scene (Battle Plan first) has just begun
        // Mode 0 is the attract mode, but it can also show up for a few frames between screens: only a sustained stretch of it
        // (the game really ended) clears PRACTICE / VERSUS.
        if (mode == 0) {
            cover = false; show_inf = false; tu.hide_timer = false;
            if (++mode0_n > 120 && inject <= 0 && !practice_pending && !versus_pending) { practice = false; versus = false; }
            return;
        }
        mode0_n = 0;
        if (versus_pending && inject <= 0) { versus = true; versus_pending = false; }
        if (versus && vs_stage >= 0 && sg_put > 0) { sg_put--; r[0x61ac] = (uint16_t)vs_stage; }
        // The loser's CONTINUE countdown (0x6b1b, 9..0) is shown either as its own game mode (2) or, after a 2-player match, inside the fight
        // scene (mode 1) by a state whose handler address sits in word 0x6873 (57376 = the "PRESS START TO KONTINUE" screen; 0x6b1b is also the
        // round timer's tens digit, so the word alone cannot tell them apart). Either way it is held until somebody presses START.
        bool cont = versus && (mode == 2 || (mode == 1 && r[0x6873] == 57376));
        if (cont) {
            int c = r[0x6b1b];
            if (!versus_hold) {
                if (mode == 2) { if (c >= 0 && c <= 8 && prev_count == c + 1) { versus_hold = true; hold_val = prev_count; } }
                else if (c == 9) { versus_hold = true; hold_val = 9; }
            }
            if (versus_hold && !hold_off) r[0x6b1b] = (uint16_t)hold_val;
            prev_count = c <= 9 ? c : -1;
        }
        if (!cont) { versus_hold = false; hold_off = false; }
        if (practice_pending) { practice = true; practice_pending = false; }
        // The round clock lives in two places depending on the round: 0x6b1b/0x6b1d and 0x69ce/0x69d0 (digits 0..9 when valid)
        bool okA = r[TENS] <= 9 && r[ONES] <= 9, okB = r[T2] <= 9 && r[O2] <= 9;
        bool timer_ok = okA || okB;
        tu.hide_timer = show_inf = practice && mode == 1 && (r[0x5e50] > 0 || r[0x5e44] > 0);
        // PRACTICE: the Battle Plan lasts from the start of the scene until both health bars show up full. The health words are not reliable
        // before that (they keep the values of the previous match), so this is timed from the scene start instead.
        if (mode != 1) bp_phase = false;
        if (practice && entered1) { bp_phase = true; bp_n2 = 0; saw0 = false; full1 = full2 = low1 = low2 = false; }
        if (bp_phase) {
            bp_n2++;
            if (r[0x5e50] == 0 && r[0x5e44] == 0) saw0 = true;
            if (r[0x5e50] >= 161 && r[0x5e44] >= 161 && (saw0 || bp_n2 >= 150)) bp_phase = false;
            if (bp_n2 > 4000) bp_phase = false;
        }
        bp_skip = cover = practice && mode == 1 && bp_phase;
        if (vs_cover) { cover = true; vs_cover = false; }
        if (r[0x5e50] == 0 && r[0x5e44] == 0) full1 = full2 = low1 = low2 = false;
        auto set_timer = [&](int v) {
            if (okA) { r[TENS] = (uint16_t)(v / 10); r[ONES] = (uint16_t)(v % 10); }
            if (okB) { r[T2] = (uint16_t)(v / 10); r[O2] = (uint16_t)(v % 10); }
        };
        if (practice && mode == 1) {   // from the moment both health bars have been full once (the round intro must run untouched)
            // The words keep the previous match's 161 when the scene starts and the bars then refill from 0: only a 161 reached after the
            // bar was seen below it is a real "full" (otherwise the refill animation would be cut and the bars would slide in oddly).
            if (r[0x5e50] > 0 && r[0x5e50] < 161) low1 = true;
            if (r[0x5e44] > 0 && r[0x5e44] < 161) low2 = true;
            if (low1 && r[0x5e50] >= 161) full1 = true;
            if (low2 && r[0x5e44] >= 161) full2 = true;
            if (full1 && full2) {
                if (r[0x5e50] > 0) r[0x5e50] = r[0x602f] = 161;
                if (r[0x5e44] > 0) r[0x5e44] = r[0x60ec] = 161;
                if (timer_ok) set_timer(99);
            }
            return;
        }
        // only the round clock: the same words hold the CONTINUE countdown (mode 2, or state 57376 inside mode 1), which would never end if it were rewritten
        if (!timer_ok || mode != 1 || r[0x6873] == 57376) return;
        int v = okB ? r[T2] * 10 + r[O2] : r[TENS] * 10 + r[ONES];
        int lim = o.time_limit == 0 ? 99 : o.time_limit;
        if (v > lim || o.time_limit == 0) set_timer(lim);
    }

    // Red infinity sign (same look as the timer digits: red body, dark shadow) over the timer spot of a 400x254 frame scaled by S.
    void overlay_infinity(uint32_t *px, int S) const
    {
        if (!show_inf) return;
        const int W = TUnit::W * S, cx = 198, cy = 18;
        auto put = [&](int x, int y, uint32_t c) { for (int j = 0; j < S; j++) for (int i = 0; i < S; i++) { int X = x * S + i, Y = y * S + j; if (X >= 0 && X < W && Y >= 0 && Y < TUnit::H * S) px[Y * W + X] = c; } };
        bool pix[2][40][20] = {};   // [0] body, [1] shadow
        for (int k = 0; k < 720; k++) {
            double a = k * 3.14159265358979 / 360.0, d = 1.0 + sin(a) * sin(a);
            double x = 11.0 * cos(a) / d, y = 11.0 * sin(a) * cos(a) / d * 1.5;
            for (int t = -1; t <= 1; t++) for (int u = -1; u <= 1; u++) {
                int X = (int)lround(x) + 20 + t, Y = (int)lround(y) + 9 + u;
                if (X >= 0 && X < 40 && Y >= 0 && Y < 20 && (t * t + u * u) <= 1) pix[0][X][Y] = true;
            }
        }
        for (int X = 0; X < 40; X++) for (int Y = 0; Y < 20; Y++) if (pix[0][X][Y]) pix[1][X < 39 ? X + 1 : X][Y < 19 ? Y + 1 : Y] = true;
        for (int pass = 1; pass >= 0; pass--)
            for (int X = 0; X < 40; X++) for (int Y = 0; Y < 20; Y++) {
                if (!pix[pass][X][Y]) continue;
                if (pass == 0) put(cx - 20 + X, cy - 9 + Y, Y < 8 ? 0xff2828ffu : 0xff0000c8u);
                else if (!pix[0][X][Y]) put(cx - 20 + X, cy - 9 + Y, 0xff000000u);
            }
    }

    // Platform pieces the shared pages need.
    struct Hooks {
        std::function<void(MenuPage &)> screen_extra;         // extra rows for the screen page (PC: window size, fullscreen)
        std::function<void()> keyboard;                       // PC: open the keyboard page from the button page
        std::function<int()> pads_connected;                  // number of game controllers present (VERSUS needs 2); null = do not check
        std::function<bool(int, bool)> rumble_test;           // short pulse on the controller of player 0 / 1 (true) or stop it (false); returns whether it could
        std::function<int(int)> pad_style;                    // 0 = letters (A B X Y), 1 = PlayStation symbols, for the controller of player 0 / 1; null = letters
        std::function<void(MenuPage &)> buttons_extra;        // extra rows for the button page (PC: keyboard)
        std::function<void()> quit;                           // PC: leave the program (EXIT row of the main menu); null = no row
    };
    enum { P_MAIN, P_OPTION, P_SCREEN, P_BUTTONS, P_AUDIO, P_PAUSE, P_CMD, P_SOUND, P_COLOR, P_RANK, P_INTRO, P_STAGE, P_FIRST_EXTRA };

    void build(Options &o, std::function<void()> changed, Hooks hk)
    {
        auto yn = [](bool b) { return std::string(b ? "YES" : "NO"); };
        auto back = [this](MenuPage &pg) { pg.e.push_back({"BACK", nullptr, [this](int) { menu.back(); }, true}); };
        auto go = [this](int pg) { return [this, pg](int) { menu.goto_page(pg); }; };
        MenuPage mp; mp.big = true;
        mp.e.push_back({"ARCADE", nullptr, [this](int) { practice = practice_pending = false; versus = versus_pending = false; from_attract = false; menu.hide(); fresh_start(); inject = 170; }, true});
        mp.e.push_back({"VERSUS", nullptr, [this](int) { practice = practice_pending = false; versus = false; versus_pending = true; from_attract = false; menu.hide(); fresh_start(); inject = 170; }, true});
        mp.e.push_back({"PRACTICE", nullptr, [this](int) { versus = versus_pending = false; practice = false; practice_pending = true; from_attract = false; menu.hide(); fresh_start(); inject = 170; }, true});
        mp.e.push_back({"COLOR EDIT", nullptr, [this](int) { ce_focus = 0; ce_dirty = false; menu.goto_page(P_COLOR); }, true});
        mp.e.push_back({"OPTION", nullptr, go(P_OPTION), true});
        if (hk.quit) mp.e.push_back({"EXIT", nullptr, [this, hk](int) { leave(hk.quit); }, true});
        opt_ = &o;

        MenuPage op; op.title = "OPTION"; op.saturn = true;
        op.e.push_back({"DIFFICULTY", [&o] { return std::string("#") + char('0' + o.difficulty) + '5'; },
                        [&o, changed](int d) { o.difficulty = Options::clampi(o.difficulty + d, 1, 5); changed(); }});
        op.e.push_back({"TIME LIMIT", [&o] { return o.time_limit == 0 ? std::string("INFINITE") : std::to_string(o.time_limit); },
                        [&o, changed](int d) { static const int v[4] = {30, 60, 99, 0}; int i = 2; for (int k = 0; k < 4; k++) if (v[k] == o.time_limit) i = k; o.time_limit = v[(i + d + 4) % 4]; changed(); }});
        op.e.push_back({"GAME SPEED", [&o] { static const char *n[] = {"SLOW", "NORMAL", "FAST", "TURBO"}; return std::string(n[Options::clampi(o.speed, 0, 3)]); },
                        [&o, changed](int d) { o.speed = Options::clampi(o.speed + d, 0, 3); changed(); }});
        op.e.push_back({"SCREEN CONFIG", nullptr, go(P_SCREEN), true});
        op.e.push_back({"BUTTON CONFIG", nullptr, go(P_BUTTONS), true});
        op.e.push_back({"AUDIO", nullptr, go(P_AUDIO), true});
        op.e.push_back({"SOUND TEST", nullptr, go(P_SOUND), true});
        op.e.push_back({"RANKING", nullptr, [this](int) { rk_confirm = false; menu.goto_page(P_RANK); }, true});
        op.e.push_back({"VIBRATION", [&o, yn] { return yn(o.rumble); }, [this, &o, changed, hk](int) {
            o.rumble = !o.rumble; changed();                    // switched on: the controller itself confirms it
            if (hk.rumble_test) menu.footer = hk.rumble_test(menu.player ? 1 : 0, o.rumble) || !o.rumble ? "" : "NO CONTROLLER WITH VIBRATION FOUND"; }});
        back(op);

        MenuPage sc; sc.title = "SCREEN CONFIG";
        sc.e.push_back({"ASPECT", [&o] { return std::string(o.aspect43 ? "4:3" : "ORIGINAL"); }, [&o, changed](int) { o.aspect43 = !o.aspect43; changed(); }});
        sc.e.push_back({"VSYNC", [&o, yn] { return yn(o.vsync); }, [&o, changed](int) { o.vsync = !o.vsync; changed(); }});
        sc.e.push_back({"SMOOTHING", [&o, yn] { return yn(o.smooth); }, [&o, changed](int) { o.smooth = !o.smooth; changed(); }});
        if (hk.screen_extra) hk.screen_extra(sc);
        back(sc);

        MenuPage bt; bt.title = "BUTTON CONFIG";
        bt_kbd = hk.keyboard; bt_pads = hk.pads_connected; bt_style = hk.pad_style; bt_opt = &o; bt_changed = changed;
        bt.custom_draw = [this](uint32_t *px) { draw_buttons(px); };
        bt.custom_key = [this](MenuKey k) { return key_buttons(k); };
        MenuPage au; au.title = "AUDIO";
        au.e.push_back({"VOLUME", [&o] { return std::to_string(o.volume_gain) + " / 16"; }, [&o, changed](int d) { o.volume_gain = Options::clampi(o.volume_gain + d, 1, 16); changed(); }});
        back(au);

        // pause menu (START in a fight): over the frozen picture
        MenuPage pa; pa.title = "PAUSE"; pa.big = true;
        pa.e.push_back({"RESUME", nullptr, [this](int) { menu.hide(); }, true});
        pa.e.push_back({"COMMAND LIST", nullptr, [this](int) { cl_scroll = 0; menu.goto_page(P_CMD); }, true});
        pa.e.push_back({"OPTION", nullptr, go(P_OPTION), true});
        pa.e.push_back({"EXIT TO MENU", nullptr, [this](int) { leave([this] {
            menu.hide(); restart_attract(); pause_open = false; set_ingame(false); from_attract = true; menu.show(); }); }, true});

        // command list (custom page)
        MenuPage cl; cl.title = "COMMAND LIST";
        cl.custom_draw = [this](uint32_t *px) { draw_commands(px); };
        cl.custom_key = [this](MenuKey k) {
            int n = (int)cmd_lines(cl_f).size();
            if (k == MenuKey::Left || k == MenuKey::Right) { cl_f = (cl_f + (k == MenuKey::Left ? 12 : 1)) % 13; cl_scroll = 0; if (sfx) sfx(0); return true; }
            if (k == MenuKey::Up) { cl_scroll = std::max(0, cl_scroll - 2); return true; }
            if (k == MenuKey::Down) { cl_scroll = std::min(std::max(0, n - CL_ROWS), cl_scroll + 2); return true; }
            return false;
        };

        // sound test: music only (DCS commands 00,xx)
        static const int ids[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x17, 0x18, 0x19, 0x1a, 0x1b, 0x1c, 0x32, 0x36, 0x38, 0x39, 0x3c, 0x3d, 0x41, 0x42, 0x63};
        MenuPage st; st.title = "SOUND TEST";
        const int nids = (int)(sizeof ids / sizeof ids[0]);
        auto play = [this]() { if (music) { music(0); music(ids[st_i]); } };
        st.e.push_back({"TRACK", [this] { char b[16]; snprintf(b, sizeof b, "< %02d >", st_i + 1); return std::string(b); },
                        [this, nids, play](int d) { st_i = (st_i + d + nids) % nids; play(); }});
        st.e.push_back({"PLAY", nullptr, [play](int) { play(); }, true});
        st.e.push_back({"STOP", nullptr, [this](int) { if (music) music(0); }, true});
        back(st);
        st.e.back().act = [this](int) { if (music) music(0); menu.back(); };
        st.custom_key = [this](MenuKey k) { if (k == MenuKey::Back && music) music(0); return false; };

        MenuPage ce; ce.title = "COLOR EDIT";
        ce.custom_draw = [this](uint32_t *px) { draw_color(px); };
        ce.custom_key = [this](MenuKey k) { return key_color(k); };

        MenuPage rk; rk.title = "RANKING";
        rk.custom_draw = [this](uint32_t *px) { draw_rank(px); };
        rk.custom_key = [this](MenuKey k) { return key_rank(k); };

        MenuPage in; in.title = "";
        in.nodim = true;
        in.custom_draw = [this](uint32_t *px) {
            (void)px;   // nothing is drawn over the title screen
        };
        in.custom_key = [this](MenuKey k) {
            if (k == MenuKey::Ok) { if (sfx) sfx(1); menu.show_page(P_MAIN); return true; }
            if (k == MenuKey::Back) { if (music) music(0); return false; }
            return k == MenuKey::Up || k == MenuKey::Down || k == MenuKey::Left || k == MenuKey::Right;
        };
        MenuPage sg; sg.title = "SELECT STAGE"; sg.nodim = false;
        sg.custom_draw = [this](uint32_t *px) { draw_stage(px); };
        sg.custom_key = [this](MenuKey k) { return key_stage(k); };
        menu.pages = {mp, op, sc, bt, au, pa, cl, st, ce, rk, in, sg};
        menu.fancy = true;
        menu.footer = "";
        menu.sfx = [this](int id) { if (sfx) sfx(id); };
        for (auto &pg : menu.pages) for (auto &en : pg.e) en.leaves = en.label == "BACK" || en.label == "EXIT" || en.label == "EXIT TO MENU";
        menu.pages[P_MAIN].custom_key = [this](MenuKey k) {            // back from the main menu to the attract: the game is reset
            if (k != MenuKey::Back || !from_attract) return false;
            if (sfx) sfx(2);
            leave([this] { menu.hide(); }); return true;
        };
    }

    // Help line at the bottom: parts separated by three spaces. With a PlayStation controller the leading "B" / "OK" of a part is drawn as its circle / cross
    // (of the controller that pressed last).
    void hint(uint32_t *px, const std::string &s, uint32_t col = 0x969696u)
    {
        const bool ps = bt_style && bt_style(menu.player ? 1 : 0) == 1; int x = 12; const int y = 286;
        for (size_t p = 0; p < s.size();) {
            size_t e = s.find("   ", p); if (e == std::string::npos) e = s.size();
            std::string t = s.substr(p, e - p); int w = -1;
            if (ps && t.compare(0, 2, "B ") == 0) { w = 1; t.erase(0, 2); } else if (ps && t.compare(0, 3, "OK ") == 0) { w = 0; t.erase(0, 3); }
            if (w >= 0) { menu_ps_button(px, x + 6, y + 5, 6, w, true); x += 15; }
            menu_text(px, x, y, t, col); x += menu_text_width(t) + 15; p = e + 3;
        }
    }
    // ---- BUTTON CONFIG: both players side by side; each controller edits only its own column ----
    std::function<void()> bt_kbd; std::function<int()> bt_pads; std::function<int(int)> bt_style; Options *bt_opt = nullptr; std::function<void()> bt_changed;
    int bt_row[2] = {0, 0};       // cursor of each player: 0..4 actions, 5 = DEFAULT, 6 = KEYBOARD (player 1 only, PC)
    bool key_buttons(MenuKey k)
    {
        if (!bt_opt) return false;
        int p = menu.player ? 1 : 0, rows = (p == 0 && bt_kbd) ? 7 : 6;
        int *pad = p ? bt_opt->pad2 : bt_opt->pad, &r = bt_row[p];
        auto snd = [this](int i) { if (sfx) sfx(i); };
        switch (k) {
        case MenuKey::Up: r = (r + rows - 1) % rows; snd(0); break;
        case MenuKey::Down: r = (r + 1) % rows; snd(0); break;
        case MenuKey::Left: case MenuKey::Right:
            if (r < 5) { pad[r] = (pad[r] + (k == MenuKey::Left ? 5 : 1)) % 6; snd(0); if (bt_changed) bt_changed(); }
            break;
        case MenuKey::Ok:
            if (r < 5) { pad[r] = (pad[r] + 1) % 6; snd(0); }
            else if (r == 5) { static const int def[5] = {3, 5, 2, 0, 1}; for (int i = 0; i < 5; i++) pad[i] = def[i]; snd(1); }
            else if (bt_kbd) { snd(1); bt_kbd(); }
            if (bt_changed) bt_changed();
            break;
        case MenuKey::Back: snd(2); menu.back(); break;
        }
        return true;
    }
    void draw_buttons(uint32_t *px)
    {
        static const char *act[5] = {"HIGH PUNCH", "BLOCK", "LOW PUNCH", "LOW KICK", "HIGH KICK"};
        static const char *pn[6] = {"A", "B", "X", "Y", "L", "R"};
        menu_text_big(px, 24, 8, "BUTTON CONFIG", 1, MENU_TITLE, 1);
        bool have2 = !bt_pads || bt_pads() >= 2;       // an absent controller 2 is shown at half brightness
        auto half = [](uint32_t c) { return (c >> 1) & 0x7f7f7fu; };
        const int CX[2] = {70, 330}, Y0 = 44, PITCH = 26;
        for (int p = 0; p < 2; p++) {
            bool on = p == 0 || have2;
            const uint32_t t = on ? MENU_TEXT : half(MENU_TEXT);
            std::string h = p ? "PLAYER 2" : "PLAYER 1";
            menu_text_big(px, CX[p] - menu_text_width_f(h, 1) / 2, Y0 - 8, h, 1, t, 1);
            const int *pad = p ? bt_opt->pad2 : bt_opt->pad;
            for (int r = 0; r < 6; r++) {
                int y = Y0 + 18 + r * PITCH; bool s = bt_row[p] == r;
                std::string v = r < 5 ? std::string(pn[pad[r] % 6]) : "DEFAULT";
                const bool ps = r < 5 && bt_style && bt_style(p) == 1;     // PlayStation controller: its own symbols; L / R are L1 / R1
                if (ps && pad[r] % 6 >= 4) v += "1";
                int w = menu_text_width_f(v, 1);
                if (s) { menu_fill(px, CX[p] - 52, y - 3, 104, 21, on ? 0x6000a0ffu : 0x30008080u); }
                if (ps && pad[r] % 6 < 4) menu_ps_button(px, CX[p], y + 7, 10, pad[r] % 6, on);
                else menu_text_big(px, CX[p] - w / 2, y, v, 1, s ? (on ? MENU_SEL : half(MENU_SEL)) : t, 1);
            }
        }
        for (int r = 0; r < 5; r++) {
            int y = Y0 + 18 + r * PITCH; std::string l = act[r];
            menu_text_big(px, 200 - menu_text_width_f(l, 1) / 2, y, l, 1, MENU_TEXT, 1);
        }
        if (bt_kbd) { bool s = bt_row[0] == 6; std::string l = "KEYBOARD"; int y = Y0 + 18 + 6 * PITCH;
            menu_text_big(px, 200 - menu_text_width_f(l, 1) / 2, y, l, 1, s ? MENU_SEL : MENU_TEXT, 1); }
        hint(px, have2 ? "EACH CONTROLLER CHANGES ITS OWN SIDE   B BACK" : "PLAYER 2 NEEDS A SECOND CONTROLLER   B BACK");
    }
    // ---- Color Edit ----
    uint16_t ce_color(int g, int i) const { const auto &q = fc.f[g]; uint16_t c = opt_ ? opt_->cedit[q.id][i] : 0; return c ? (c & 0x7fff) : q.base[i]; }
    static uint32_t rgb555_abgr(uint16_t c) { int r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31; return 0xff000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2); }
    void ce_save() { if (ce_dirty) { ce_dirty = false; if (autosave) autosave(); } }
    bool key_color(MenuKey k)
    {
        if (!fc.have || !opt_) return false;   // no data file: only BACK works
        const auto &q = fc.f[ce_g]; int np = (int)q.list.size();
        auto snd = [this](int i) { if (sfx) sfx(i); };
        if (ce_focus == 0) {
            int c = ce_g % 4, r = ce_g / 4;
            switch (k) {
            case MenuKey::Left: c = (c + 3) % 4; break;
            case MenuKey::Right: c = (c + 1) % 4; break;
            case MenuKey::Up: r = (r + 2) % 3; break;
            case MenuKey::Down: r = (r + 1) % 3; break;
            case MenuKey::Ok: ce_focus = 1; ce_p = std::min(ce_p, np - 1); snd(1); return true;
            case MenuKey::Back: ce_save(); snd(2); menu.back(); return true;
            }
            if (r * 4 + c != ce_g) { ce_g = r * 4 + c; ce_p = 0; snd(0); }
            return true;
        }
        if (ce_focus == 1) {
            const int COLS = 21;
            switch (k) {
            case MenuKey::Left: ce_p = (ce_p + np - 1) % np; snd(0); break;
            case MenuKey::Right: ce_p = (ce_p + 1) % np; snd(0); break;
            case MenuKey::Up: ce_p = ce_p >= COLS ? ce_p - COLS : std::min(np - 1, ce_p + ((np - 1) / COLS) * COLS); snd(0); break;
            case MenuKey::Down: ce_p = ce_p + COLS < np ? ce_p + COLS : ce_p % COLS; snd(0); break;
            case MenuKey::Ok: ce_focus = 2; ce_ch = 0; snd(1); break;
            case MenuKey::Back: ce_focus = 0; snd(2); break;
            }
            return true;
        }
        // bars: R, G, B, RESET COLOR, RESET ALL
        int idx = q.list[ce_p]; uint16_t &slot = opt_->cedit[q.id][idx];
        uint16_t cur = ce_color(ce_g, idx);
        switch (k) {
        case MenuKey::Up: ce_ch = (ce_ch + 4) % 5; snd(0); break;
        case MenuKey::Down: ce_ch = (ce_ch + 1) % 5; snd(0); break;
        case MenuKey::Left: case MenuKey::Right: {
            if (ce_ch < 3) {
                int sh = ce_ch == 0 ? 10 : ce_ch == 1 ? 5 : 0, v = (cur >> sh) & 31;
                v = Options::clampi(v + (k == MenuKey::Left ? -1 : 1), 0, 31);
                uint16_t n = (uint16_t)((cur & ~(31 << sh)) | (v << sh));
                slot = n == q.base[idx] ? 0 : (uint16_t)(n | 0x8000); ce_dirty = true; snd(0);
            }
            break; }
        case MenuKey::Ok:
            if (ce_ch == 3) { slot = 0; ce_dirty = true; ce_save(); snd(1); }
            else if (ce_ch == 4) { for (int i = 0; i < 256; i++) opt_->cedit[q.id][i] = 0; ce_dirty = true; ce_save(); snd(1); }
            else { ce_save(); ce_focus = 1; snd(1); }   // confirm: autosave
            break;
        case MenuKey::Back: ce_save(); ce_focus = 1; snd(2); break;
        }
        return true;
    }
    void draw_color(uint32_t *px)
    {
        menu_text_big(px, 24, 8, "COLOR EDIT", 1, MENU_TITLE, 1);
        if (!fc.have || !opt_) { menu_text(px, 24, 120, "fighter_colors.bin NOT FOUND", 0xffffffu); hint(px, "B BACK"); return; }
        ce_blink++;
        const auto &q = fc.f[ce_g];
        auto putp = [&](int x, int y, uint32_t c) { if (x >= 0 && x < Menu::W && y >= 0 && y < Menu::H) px[y * Menu::W + x] = c; };
        // character grid: 4 x 3 select-screen portraits
        for (int g = 0; g < 12; g++) {
            int cx = 14 + (g % 4) * 46, cy = 38 + (g / 4) * 56;
            bool s = g == ce_g;
            menu_fill(px, cx, cy, 44, 54, s ? 0x70a05000u : 0x50000000u);
            uint32_t bc = s ? (ce_focus == 0 ? 0xff60e0ffu : 0xffc89040u) : 0x60ffffffu;
            menu_fill(px, cx, cy, 44, 1, bc); menu_fill(px, cx, cy + 53, 44, 1, bc); menu_fill(px, cx, cy, 1, 54, bc); menu_fill(px, cx + 43, cy, 1, 54, bc);
            // select-screen portrait (55x70) shrunk to the cell with a box filter
            const auto &f = fc.f[g];
            for (int y = 0; y < 52; y++) for (int x = 0; x < 42; x++) {
                int sx0 = x * FighterColors::F::PW / 42, sx1 = std::max(sx0 + 1, (x + 1) * FighterColors::F::PW / 42);
                int sy0 = y * FighterColors::F::PH / 52, sy1 = std::max(sy0 + 1, (y + 1) * FighterColors::F::PH / 52);
                int r = 0, gg = 0, b = 0, n = 0;
                for (int yy = sy0; yy < sy1; yy++) for (int xx = sx0; xx < sx1; xx++) { uint16_t v = f.port[(size_t)yy * FighterColors::F::PW + xx]; r += (v >> 10) & 31; gg += (v >> 5) & 31; b += v & 31; n++; }
                uint16_t c = (uint16_t)(((r / n) << 10) | ((gg / n) << 5) | (b / n));
                uint32_t col = rgb555_abgr(c);
                if (!s) col = (col & 0xff000000u) | (((col & 255) * 3 / 4) | (((col >> 8) & 255) * 3 / 4) << 8 | (((col >> 16) & 255) * 3 / 4) << 16);   // unselected: slightly dimmed
                putp(cx + 1 + x, cy + 1 + y, col);
            }
        }
        std::string nm = FighterColors::name(ce_g);
        menu_text_big(px, 14 + (184 - menu_text_width_f(nm, 1)) / 2, 208, nm, 1, MENU_TEXT, 1);
        // preview of the selected fighter (1x), recoloured live
        int PX = 244, PY = 36, bw = 144, bh = 158;
        menu_fill(px, PX, PY, bw, bh, 0x50000000u);
        menu_fill(px, PX, PY, bw, 1, 0x60ffffffu); menu_fill(px, PX, PY + bh - 1, bw, 1, 0x60ffffffu); menu_fill(px, PX, PY, 1, bh, 0x60ffffffu); menu_fill(px, PX + bw - 1, PY, 1, bh, 0x60ffffffu);
        int sel_idx = ce_focus >= 1 ? q.list[ce_p] : -1;
        bool flash = ce_focus == 2 && (ce_blink / 12) % 2 == 0;
        // idle animation: frames keep their absolute position so the fighter does not jump around
        int tt = ce_blink % q.total; size_t fi = 0;
        while (fi + 1 < q.anim.size() && tt >= q.anim[fi].dur) { tt -= q.anim[fi].dur; fi++; }
        const auto &fr = q.anim[fi];
        int ox = PX + (bw - q.w) / 2 + (fr.x - q.x), oy = PY + bh - 2 - q.h + (fr.y - q.y);
        for (int y = 0; y < fr.h; y++) for (int x = 0; x < fr.w; x++) {
            uint16_t v = fr.pv[(size_t)y * fr.w + x]; if (!v) continue;
            uint32_t c = rgb555_abgr(ce_color(ce_g, v - 1));
            if (flash && v - 1 == sel_idx) c = 0xffffffffu;
            putp(ox + x, oy + y, c);
        }
        // palette strip
        const int COLS = 21, SW = 9, SH = 9;
        int np = (int)q.list.size(), sx0 = 14, sy0 = 232;
        for (int n = 0; n < np; n++) {
            int x = sx0 + (n % COLS) * (SW + 1), y = sy0 + (n / COLS) * (SH + 1), i = q.list[n];
            menu_fill(px, x, y, SW, SH, 0xff000000u | rgb555_abgr(ce_color(ce_g, i)));
            if (opt_->cedit[q.id][i]) menu_fill(px, x + SW - 3, y, 3, 3, 0xff60e0ffu);   // edited marker
            if (ce_focus >= 1 && n == ce_p) {
                uint32_t bc = 0xffffffffu;
                menu_fill(px, x - 1, y - 1, SW + 2, 1, bc); menu_fill(px, x - 1, y + SH, SW + 2, 1, bc); menu_fill(px, x - 1, y, 1, SH, bc); menu_fill(px, x + SW, y, 1, SH, bc);
            }
        }
        // RGB bars + reset rows (only active while adjusting a color)
        {
            uint16_t c = ce_color(ce_g, q.list[ce_p]);
            static const char *lab[3] = {"R", "G", "B"}; static const int sh[3] = {10, 5, 0}; static const uint32_t col[3] = {0x3030ffu, 0x30c030u, 0xff5030u};
            bool act = ce_focus == 2;
            int bx = 240;
            for (int k = 0; k < 5; k++) {
                int y = 196 + k * 15; bool s = act && ce_ch == k;
                if (k < 3) {
                    int v = (c >> sh[k]) & 31;
                    menu_text_big(px, bx, y, lab[k], 1, s ? MENU_SEL : MENU_TEXT);
                    menu_fill(px, bx + 12, y + 1, 96, 8, 0x80000000u);
                    menu_fill(px, bx + 12, y + 1, v * 96 / 31, 8, 0xff000000u | col[k]);
                    if (s) { menu_fill(px, bx + 12 + v * 96 / 31 - 1, y - 1, 3, 12, 0xffffffffu); }
                    char b[8]; snprintf(b, sizeof b, "%2d", v); menu_text(px, bx + 114, y, b, s ? 0xffffffu : 0xb4b4b4u);
                } else {
                    menu_text_big(px, bx, y, k == 3 ? "RESET COLOR" : "RESET ALL", 1, s ? MENU_SEL : MENU_TEXT);
                }
            }
            if (act) menu_fill(px, bx + 132, 196, 12, 40, 0xff000000u | rgb555_abgr(c));
        }
        const char *help = ce_focus == 0 ? "ARROWS FIGHTER   OK EDIT   B BACK" : ce_focus == 1 ? "ARROWS COLOR   OK ADJUST   B BACK" : "UP/DOWN ROW   LEFT/RIGHT CHANGE   B DONE";
        hint(px, help);
    }

    static constexpr int CL_ROWS = 16;
    struct CLine { int kind; const CmdMove *m; const char *head; };   // kind 0 header, 1 name, 2 input
    static std::vector<CLine> cmd_lines(int f)
    {
        std::vector<CLine> v; const CmdFighter &c = CMD_FIGHTERS[f];
        v.push_back({0, nullptr, "SPECIAL MOVES"});
        for (int i = 0; i < c.nspecial; i++) { v.push_back({1, &c.special[i], nullptr}); v.push_back({2, &c.special[i], nullptr}); }
        v.push_back({0, nullptr, "FINISHERS"});
        for (int i = 0; i < c.nfinish; i++) { v.push_back({1, &c.finish[i], nullptr}); v.push_back({2, &c.finish[i], nullptr}); }
        return v;
    }
    void draw_commands(uint32_t *px)
    {
        menu_text_big(px, 24, 8, "COMMAND LIST", 1, MENU_TITLE, 1);
        std::string nm = std::string("<  ") + CMD_FIGHTERS[cl_f].name + "  >";
        menu_text_big(px, (Menu::W - menu_text_width_f(nm, 1)) / 2, 30, nm, 1, MENU_TEXT, 1);
        auto L = cmd_lines(cl_f);
        int y = 66;
        for (int i = cl_scroll; i < (int)L.size() && i < cl_scroll + CL_ROWS; i++, y += 13) {
            const CLine &l = L[i];
            if (l.kind == 0) { menu_fill(px, 12, y - 1, 376, 12, 0x5000a0ffu); menu_text_big(px, 16, y, l.head, 1, MENU_SEL); }
            else if (l.kind == 1) {
                menu_text(px, 16, y, l.m->name, 0xffffffu);
                std::string d = l.m->dist; if (!d.empty()) menu_draw_note(px, 384, y, d, 0x78b4ffu);
            } else menu_draw_input(px, 30, y, l.m->input);
        }
        if (cl_scroll > 0) menu_text(px, 190, 56, "^", 0xffffffu);
        hint(px, "< > FIGHTER   UP/DOWN SCROLL   B BACK");
    }
};
