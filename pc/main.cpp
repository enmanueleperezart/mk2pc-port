// MK2 PC - front-end (SDL2) for an arcade T-Unit emulation core. macOS / Windows / Linux.
// Emulation core: ../src (TMS34010 + blitter + DCS sound). This file: window, audio, input, menu, save data.
#include <SDL.h>
#include <algorithm>
#include <filesystem>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "../src/menu.h"
#include "../src/frontmenu.h"
#include "../src/options.h"
#include "../src/png.h"
#include "../src/icon.h"
#include "../src/rumble.h"
#include "../src/tunit.h"
#include "../src/romfont.h"
#include "../src/romdata.h"
#include "../src/romset.h"
#include "../src/techmenu.h"
#ifdef MK2_MAC_ICON
extern "C" void mk2_set_dock_icon(void);
extern "C" void mk2_set_dock_icon_rgba(const unsigned char *rgba, int w, int h);
#endif
#if defined(MK2_MAC_ICON) || defined(MK2_WIN)
#define MK2_ROM_UI 1
extern "C" int mk2_choose_folder(char *out, int n);   // NSOpenPanel (macOS) / SHBrowseForFolder (Windows); 1 = chosen
#endif

namespace fs = std::filesystem;

// ---------- input tables ----------
struct Bind { const char *name; const char *def; int port; uint16_t mask; };
// port: 0=IN0 1=IN1 2=IN2 (active low). Verified headlessly on the real ROM: IN0 b0..3 stick, b4..6 buttons,
// IN2 b0/b1 buttons (P1); P2 = IN0 b8..14, IN2 b4/b5. Names checked by looking at each attack: IN0 b4 high punch, b5 block, b6 HIGH KICK; IN2 b0 LOW PUNCH, b1 LOW KICK. IN1: b0 coin1, b1 coin2, b2 start1, b5 start2, b4 test.
static const Bind BINDS[] = {
    {"p1.up", "Up", 0, 0x0001}, {"p1.down", "Down", 0, 0x0002}, {"p1.left", "Left", 0, 0x0004}, {"p1.right", "Right", 0, 0x0008},
    {"p1.hp", "Z", 0, 0x0010}, {"p1.block", "C", 0, 0x0020}, {"p1.lp", "X", 2, 0x0001}, {"p1.lk", "V", 2, 0x0002}, {"p1.hk", "B", 0, 0x0040},
    {"p2.up", "I", 0, 0x0100}, {"p2.down", "K", 0, 0x0200}, {"p2.left", "J", 0, 0x0400}, {"p2.right", "L", 0, 0x0800},
    {"p2.hp", "7", 0, 0x1000}, {"p2.block", "8", 0, 0x2000}, {"p2.lp", "9", 2, 0x0010}, {"p2.lk", "0", 2, 0x0020}, {"p2.hk", "-", 0, 0x4000},
    {"coin1", "5", 1, 0x0001}, {"coin2", "6", 1, 0x0002}, {"start1", "1", 1, 0x0004}, {"start2", "2", 1, 0x0020}, {"test", "F2", 1, 0x0010},
};
static const int NBIND = sizeof(BINDS) / sizeof(BINDS[0]);

// ---------- globals ----------
static SDL_Window *win; static SDL_Renderer *ren;
static SDL_Texture *tex_game, *tex_font;
static int tex_scale = 0;
static TUnit tu;
static Options opt;
static std::string prefdir, basedir, optpath, cmospath;
static SDL_AudioDeviceID adev;
static SDL_Scancode keycode[NBIND];
static SDL_GameController *pads[2];


static void apply_options()
{
    tu.dsw = opt.dip();       // coinage = Free Play, coinage source = DIP switches, comic-book advert page
    tu.set_difficulty(opt.difficulty);
    tu.shadow_alpha = opt.shadow_pct;
    tu.hide_junk = opt.hide_junk;
    if (opt.debug_log && !tu.evlog) tu.evlog = fopen((prefdir + "transiciones.log").c_str(), "w");
}

static SDL_Scancode start1_key() { for (int i = 0; i < NBIND; i++) if (!strcmp(BINDS[i].name, "start1")) return keycode[i]; return SDL_SCANCODE_UNKNOWN; }
static void load_keys()
{
    for (int i = 0; i < NBIND; i++) {
        auto it = opt.keys.find(BINDS[i].name);
        std::string n = it != opt.keys.end() ? it->second : BINDS[i].def;
        SDL_Keycode k = SDL_GetKeyFromName(n.c_str());
        if (k == SDLK_UNKNOWN) k = SDL_GetKeyFromName(BINDS[i].def);
        keycode[i] = SDL_GetScancodeFromKey(k);
        opt.keys[BINDS[i].name] = n;
    }
}

// ---------- text ----------
static void make_font_texture()
{
    const int CW = 16, FH = g_font_body.H;
    std::vector<uint32_t> px((size_t)95 * CW * FH, 0);
    for (int g = 0; g < 95; g++)
        for (int y = 0; y < FH; y++)
            for (int x = 0; x < CW; x++)
                if (g_font_body.rows[g][y] & (0x80000000u >> x)) px[(size_t)y * 95 * CW + g * CW + x] = 0xffffffffu;
    tex_font = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, 95 * CW, FH);
    SDL_UpdateTexture(tex_font, nullptr, px.data(), 95 * CW * 4);
    SDL_SetTextureBlendMode(tex_font, SDL_BLENDMODE_BLEND);
}
static void text(int x, int y, const std::string &s, Uint8 r = 255, Uint8 g = 255, Uint8 b = 255)
{
    SDL_SetTextureColorMod(tex_font, r, g, b);
    for (char c : s) {
        if (c >= 32 && c < 127) {
            SDL_Rect sr{(c - 32) * 16, 0, 16, g_font_body.H}, dr{x, y, 16, g_font_body.H};
            SDL_RenderCopy(ren, tex_font, &sr, &dr);
            x += g_font_body.adv[c - 32];
        } else x += 4;
    }
}

// Fixed crop of the arcade picture (400x254): CROP_X pixels are cut from the left AND from the right (nothing from the top or bottom). Some scenes leave a strip of
// a few pixels at the sides that the game never draws (the arcade monitor hid it). The crop is part of the picture: ASPECT = ORIGINAL uses the cropped size as its
// proportion, ASPECT = 4:3 stretches the cropped picture to 4:3, and screenshots are cropped the same way.
static const int CROP_X = 12;
static const int PIC_W = TUnit::W - 2 * CROP_X;

// ---------- menu ----------
static TechMenu tech;      // technical menu (ESC)
static FrontMenu fm;       // everything else
// Window / Dock icon made from the player's own ROM (rom_icon.png of the per-user folder, captured on the first start; nothing of it is stored in the project).
static void set_rom_icon(const std::string &path)
{
    Image art; std::string e; if (!png_load(path, art, e)) return;
    const Image full = icon_compose(art); Image ic = icon_resize(full, 512); tech.icon = icon_resize(full, TechMenu::ICON);
#ifdef MK2_MAC_ICON
    mk2_set_dock_icon_rgba((const unsigned char *)ic.px.data(), ic.w, ic.h);
#else
    ic = icon_resize(ic, 256);
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormatFrom(ic.px.data(), ic.w, ic.h, 32, ic.w * 4, SDL_PIXELFORMAT_ABGR8888);
    if (su) { SDL_SetWindowIcon(win, su); SDL_FreeSurface(su); }
#endif
}

static SDL_Texture *tex_title;
static Uint32 title_t0; static long title_shown;
static SDL_Texture *tex_menu;
static bool tex_game_reset = false;
static std::string toast; static Uint32 toast_until = 0;
static bool want_quit = false, want_reset = false, want_full = false, paused = false, want_shot = false;
// Screenshot keys: F12, Print Screen, or Cmd+S / Ctrl+S. A Mac keyboard sends F12 only with Fn held (alone it is the volume key and never reaches the program).
#ifdef __APPLE__
#define SHOT_KEYS "FN+F12 OR CMD+S"
#else
#define SHOT_KEYS "F12 OR CTRL+S"
#endif
static bool shot_key(const SDL_Keysym &k)
{
    return k.sym == SDLK_F12 || k.sym == SDLK_PRINTSCREEN || (k.sym == SDLK_s && (k.mod & (KMOD_GUI | KMOD_CTRL)));
}
static int rebind = -1;   // index in BINDS waiting for a key press, or -1

static void say(const std::string &s) { toast = s; toast_until = SDL_GetTicks() + 2500; }

// Autosave: whatever has changed since the last time (options, buttons, colours, ranking; scores and settings of the arcade) is written by itself: every second
// (see the main loop), when a menu closes and on the way out.
static void save_all()
{
    static std::string last_opt; static std::vector<uint16_t> last_cmos;
    const std::string t = opt.text(); const auto &c = tu.cmos_words();
    if (t != last_opt && opt.save(optpath)) last_opt = t;
    if (!std::equal(c.begin(), c.end(), last_cmos.begin(), last_cmos.end()) && tu.save_cmos(cmospath)) last_cmos.assign(c.begin(), c.end());
}

static bool any_menu() { return tech.open || fm.menu.open; }

static bool ps_pad(int p)                            // PS3 / PS4 / PS5 controller: its own symbols instead of letters
{
    SDL_GameController *c = p >= 0 && p < 2 ? pads[p] : nullptr; if (!c) return false;
#if SDL_VERSION_ATLEAST(2, 0, 12)
    const int ty = (int)SDL_GameControllerGetType(c);
    if (ty == SDL_CONTROLLER_TYPE_PS3 || ty == SDL_CONTROLLER_TYPE_PS4) return true;
#endif
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (ty == SDL_CONTROLLER_TYPE_PS5) return true;
#endif
#if SDL_VERSION_ATLEAST(2, 0, 6)
    if (SDL_GameControllerGetVendor(c) == 0x054c) return true;      // Sony
#endif
    return false;
}

// Technical options: what has to do with the board and with this program. The options of the game itself are in the OPTION page of the main menu.
static void build_tech(std::function<void()> changed)
{
    auto toggle = [&](const char *l, bool *v, bool def, const char *help) { TechItem e; e.kind = TechItem::Toggle; e.label = l; e.help = help; e.def = def; e.get = [v] { return (int)*v; }; e.set = [v, changed](int n) { *v = n != 0; changed(); }; return e; };
    auto action = [](const char *l, std::function<void()> f, const char *help) { TechItem e; e.label = l; e.help = help; e.act = f; return e; };
    auto section = [](const char *l) { TechItem e; e.kind = TechItem::Section; e.label = l; return e; };
    const Options d;
    TechTab g{"GAME"}, s{"DISPLAY"}, k{"CONTROLS"};
    g.items.push_back(section("ARCADE BOARD"));
    g.items.push_back(toggle("FREE PLAY", &opt.freeplay, d.freeplay, "START WORKS WITHOUT A COIN."));
    g.items.push_back(toggle("COMIC BOOK AD", &opt.comic_ad, d.comic_ad, "THE PAGE OF THE DEMO THAT SELLS THE COMIC BOOK AND THE COMPACT DISC."));
    g.items.push_back(section("ALL THE OPTIONS"));
    g.items.push_back(action("RESET ALL OPTIONS", [changed] {
        Options n; n.keys = opt.keys; n.romdir = opt.romdir; n.mods = opt.mods; n.debug_log = opt.debug_log; n.window_scale = opt.window_scale;
        memcpy(n.cedit, opt.cedit, sizeof n.cedit); memcpy(n.rank_f, opt.rank_f, sizeof n.rank_f); memcpy(n.rank_w, opt.rank_w, sizeof n.rank_w); memcpy(n.pad, opt.pad, sizeof n.pad); memcpy(n.pad2, opt.pad2, sizeof n.pad2);
        if (n.fullscreen != opt.fullscreen) want_full = true;
        opt = n; changed(); }, "PUTS EVERY OPTION BACK AS IT FIRST WAS. THE CONTROLS, YOUR COLORS AND THE RANKING STAY AS THEY ARE."));
    g.items.back().danger = g.items.back().ask = true;
    s.items.push_back(section("PICTURE"));
    { TechItem e; e.kind = TechItem::List; e.label = "SHADOWS"; e.help = "HOW SOLID THE SHADOWS UNDER THE FIGHTERS ARE. THE ARCADE DRAWS THEM FULLY BLACK.";
      for (int i = 0; i <= 10; i++) e.values.push_back(i == 10 ? "ORIGINAL" : std::to_string(i * 10) + "%");
      e.def = d.shadow_pct / 10; e.get = [] { return Options::clampi(opt.shadow_pct / 10, 0, 10); }; e.set = [changed](int n) { opt.shadow_pct = n * 10; changed(); }; s.items.push_back(e); }
    s.items.push_back(toggle("HIDE TRANSITION JUNK", &opt.hide_junk, d.hide_junk, "COVERS THE BROKEN FRAMES THAT THE ARCADE SHOWS FOR AN INSTANT BETWEEN TWO SCREENS."));
    s.items.push_back(action("SAVE SCREENSHOT", [] { want_shot = true; tech.close(); }, "SAVES THE PICTURE OF THE GAME IN THE SCREENSHOTS FOLDER, LIKE " SHOT_KEYS "."));
    static const char *NAMES[] = {"UP", "DOWN", "LEFT", "RIGHT", "HIGH PUNCH", "BLOCK", "LOW PUNCH", "LOW KICK", "HIGH KICK"};
    auto key_row = [](int i, const std::string &l) {
        TechItem e; e.kind = TechItem::Key; e.label = l; e.help = "CHOOSE, THEN PRESS THE NEW KEY. THE BUTTONS OF THE CONTROLLERS ARE IN OPTION, BUTTON CONFIG.";
        e.act = [i] { rebind = i; }; e.waiting = [i] { return rebind == i; };
        e.text = [i] { std::string t = opt.keys[BINDS[i].name]; for (char &c : t) if (c >= 'a' && c <= 'z') c -= 32; return t; };
        e.is_default = [i] { return opt.keys[BINDS[i].name] == BINDS[i].def; }; e.to_default = [i] { opt.keys[BINDS[i].name] = BINDS[i].def; load_keys(); };
        return e; };
    for (int p = 0; p < 2; p++) {
        k.items.push_back(section(p ? "PLAYER 2 KEYS" : "PLAYER 1 KEYS"));
        for (int i = 0; i < 9; i++) k.items.push_back(key_row(p * 9 + i, NAMES[i]));
        k.items.push_back(key_row(20 + p, "START")); k.items.push_back(key_row(18 + p, "COIN"));
    }
    k.items.push_back(section("ARCADE BOARD")); k.items.push_back(key_row(22, "TEST SWITCH"));
    k.items.push_back(action("USUAL KEYS", [] { for (int i = 0; i < NBIND; i++) opt.keys[BINDS[i].name] = BINDS[i].def; load_keys(); }, "PUTS ALL THE KEYS OF BOTH PLAYERS BACK AS THEY FIRST WERE.")); k.items.back().danger = k.items.back().ask = true;
    tech.tabs = {g, s, k};
    tech.on_reset = [] { want_reset = true; }; tech.on_quit = [] { want_quit = true; }; tech.on_close = [] { rebind = -1; save_all(); };
}

static void build_menu()
{
    auto changed = [] { apply_options(); tex_scale = 0; };
    auto yn = [](bool b) { return std::string(b ? "YES" : "NO"); };
    build_tech(changed);

    // new front menu (START in attract): reference-style options
    FrontMenu::Hooks hk;
    hk.quit = [] { want_quit = true; };
    hk.screen_extra = [yn](MenuPage &pg) {
        pg.e.push_back({"WINDOW SIZE", [] { return "x" + std::to_string(opt.window_scale); },
                        [](int d) { opt.window_scale = Options::clampi(opt.window_scale + d, 1, 8); SDL_SetWindowSize(win, 400 * opt.window_scale, 300 * opt.window_scale); }});
        pg.e.push_back({"FULLSCREEN", [yn] { return yn(opt.fullscreen); }, [](int) { opt.fullscreen = !opt.fullscreen; want_full = true; }});
    };
    hk.pads_connected = [] { int n = 0; for (auto *c : pads) if (c) n++; return n; };   // keyboard does not count
    hk.rumble_test = [](int p, bool on) {
        SDL_GameController *c = pads[p] ? pads[p] : pads[0] ? pads[0] : pads[1]; if (!c) return false;
        return SDL_GameControllerRumble(c, on ? 0xC000 : 0, on ? 0xC000 : 0, on ? 350 : 0) == 0;
    };
    hk.pad_style = [](int p) { return ps_pad(p) ? 1 : 0; };
    hk.keyboard = [] { fm.menu.goto_page(FrontMenu::P_FIRST_EXTRA); };
    fm.build(opt, changed, hk);
    fm.sfx = [](int id) { tu.ui_sound(id); };
    fm.music = [](int id) { tu.ui_music(id); };
    fm.sfxcmd = [](int a, int b) { tu.ui_cmd(a, b); };
    fm.reset_game = [] { tu.reset(); apply_options(); };
    fm.menu.on_close = [] { save_all(); fm.menu_closed(); };
    fm.autosave = [] { save_all(); };
    MenuPage kp; kp.title = "KEYBOARD";
    kp.e.push_back({"BACK", nullptr, [](int) { fm.menu.back(); }, true});
    for (int i = 0; i < NBIND; i++)
        kp.e.push_back({BINDS[i].name, [i] { return rebind == i ? std::string("PRESS A KEY...") : opt.keys[BINDS[i].name]; }, [i](int) { rebind = i; }, true});
    fm.menu.pages.push_back(kp);
}

// ---------- audio ----------
static void audio_pump(bool muted)
{
    if (!tu.audio_on) return;
    auto &pcm = tu.dcs.pcm();
    if (!adev) { pcm.clear(); return; }
    if (!muted && !pcm.empty()) {
        std::vector<int16_t> out(pcm.size());
        for (size_t i = 0; i < pcm.size(); i++) out[i] = (int16_t)std::max(-32768, std::min(32767, (int)pcm[i] * opt.volume_gain));
        // keep latency bounded (~150 ms): drop the backlog if the device stalls
        if (SDL_GetQueuedAudioSize(adev) < 44100 * 2 * 15 / 100)
            SDL_QueueAudio(adev, out.data(), (Uint32)(out.size() * 2));
    }
    pcm.clear();
}

// ---------- gamepads ----------
static void open_pads()
{
    int n = 0;
    for (int i = 0; i < SDL_NumJoysticks() && n < 2; i++)
        if (SDL_IsGameController(i) && !pads[n]) pads[n++] = SDL_GameControllerOpen(i);
}

static void read_inputs()
{
    const Uint8 *ks = SDL_GetKeyboardState(nullptr);
    uint16_t w[3] = {0xffff, 0xffff, 0xffff};
    for (int i = 0; i < NBIND; i++)
        if (ks[keycode[i]]) w[BINDS[i].port] &= ~BINDS[i].mask;
    for (int p = 0; p < 2; p++) {
        SDL_GameController *c = pads[p];
        if (!c) continue;
        auto B = [&](SDL_GameControllerButton b) { return SDL_GameControllerGetButton(c, b) != 0; };
        auto A = [&](SDL_GameControllerAxis a) { return (int)SDL_GameControllerGetAxis(c, a); };
        int sh = p ? 8 : 0;
        const int *pm = p ? opt.pad2 : opt.pad;   // button mapping of this controller
        if (B(SDL_CONTROLLER_BUTTON_DPAD_UP) || A(SDL_CONTROLLER_AXIS_LEFTY) < -16000) w[0] &= ~(0x0001 << sh);
        if (B(SDL_CONTROLLER_BUTTON_DPAD_DOWN) || A(SDL_CONTROLLER_AXIS_LEFTY) > 16000) w[0] &= ~(0x0002 << sh);
        if (B(SDL_CONTROLLER_BUTTON_DPAD_LEFT) || A(SDL_CONTROLLER_AXIS_LEFTX) < -16000) w[0] &= ~(0x0004 << sh);
        if (B(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || A(SDL_CONTROLLER_AXIS_LEFTX) > 16000) w[0] &= ~(0x0008 << sh);
        auto PB = [&](int id) {
            switch (id) {
            case 0: return B(SDL_CONTROLLER_BUTTON_A); case 1: return B(SDL_CONTROLLER_BUTTON_B);
            case 2: return B(SDL_CONTROLLER_BUTTON_X); case 3: return B(SDL_CONTROLLER_BUTTON_Y);
            case 4: return B(SDL_CONTROLLER_BUTTON_LEFTSHOULDER) || A(SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000;
            default: return B(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) || A(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000;
            }
        };
        if (PB(pm[0])) w[0] &= ~(0x0010 << sh);                    // high punch
        if (PB(pm[1])) w[0] &= ~(0x0020 << sh);                    // block
        if (PB(pm[2])) w[2] &= ~(p ? 0x0010 : 0x0001);             // low punch
        if (PB(pm[3])) w[2] &= ~(p ? 0x0020 : 0x0002);             // low kick
        if (PB(pm[4])) w[0] &= ~(0x0040 << sh);                    // high kick
        if (B(SDL_CONTROLLER_BUTTON_START)) w[1] &= ~(p ? 0x0020 : 0x0004);
        if (B(SDL_CONTROLLER_BUTTON_BACK)) w[1] &= ~(p ? 0x0002 : 0x0001);           // coin
    }
    tu.in0 = w[0]; tu.in1 = w[1]; tu.in2 = w[2];
}

// ---------- main ----------
static void fatal(const std::string &m)
{
    fprintf(stderr, "%s\n", m.c_str());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MK2 PC", m.c_str(), win);
}

static void make_game_texture()
{
    const int S = tu.render_scale();
    if (tex_game) SDL_DestroyTexture(tex_game);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, opt.smooth ? "1" : "0");
    tex_game = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, TUnit::W * S, TUnit::H * S);
    tex_scale = S;
}

// ---------- technical menu: size, drawing and events ----------
static SDL_Rect tech_dst; static int tech_w = 896;         // where it is on the window and how many pixels wide it is drawn (always TechMenu::H high)
static void draw_tech(int ow, int oh)
{
    static SDL_Texture *t = nullptr; static int tw = 0; static std::vector<uint32_t> buf;
    const int w = std::max(896, std::min(1400, (int)((long)ow * TechMenu::H / std::max(1, oh))));
    int dw = ow, dh = (int)((long)ow * TechMenu::H / w); if (dh > oh) { dh = oh; dw = (int)((long)oh * w / TechMenu::H); }
    tech_dst.x = (ow - dw) / 2; tech_dst.y = (oh - dh) / 2; tech_dst.w = dw; tech_dst.h = dh; tech_w = w;
    if (!t || tw != w) {
        if (t) SDL_DestroyTexture(t);
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1"); t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, w, TechMenu::H); SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, opt.smooth ? "1" : "0");
        if (!t) return;
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); tw = w; buf.resize((size_t)w * TechMenu::H);
    }
    tech.ps = ps_pad(0) || (!pads[0] && ps_pad(1));
    tech.draw(buf.data(), w); SDL_UpdateTexture(t, nullptr, buf.data(), w * 4); SDL_RenderCopy(ren, t, nullptr, &tech_dst);
}
static void tech_at(int x, int y, int &bx, int &by)          // window -> pixels of the menu
{
    int ww = 0, wh = 0, ow = 0, oh = 0; SDL_GetWindowSize(win, &ww, &wh); SDL_GetRendererOutputSize(ren, &ow, &oh);
    if (!ww || !wh || !tech_dst.w || !tech_dst.h) { bx = by = -1; return; }
    bx = (int)((long)(x * ow / ww - tech_dst.x) * tech_w / tech_dst.w); by = (int)((long)(y * oh / wh - tech_dst.y) * TechMenu::H / tech_dst.h);
}
static bool tech_event(const SDL_Event &e)                   // true = the technical menu has used it
{
    int x = -1, y = -1;
    if (e.type == SDL_KEYDOWN) {
        const SDL_Keycode k = e.key.keysym.sym;
        if (k == SDLK_UP) tech.key(TechKey::Up); else if (k == SDLK_DOWN) tech.key(TechKey::Down);           // these repeat while held
        else if (k == SDLK_LEFT) tech.key(TechKey::Left); else if (k == SDLK_RIGHT) tech.key(TechKey::Right);
        else if (e.key.repeat) return true;
        else if (k == SDLK_ESCAPE || k == SDLK_F1) tech.key(TechKey::Close);
        else if (k == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT)) return false;                            // full screen
        else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) tech.key(TechKey::Ok);
        else if (k == SDLK_BACKSPACE) tech.key(TechKey::Back); else if (k == SDLK_DELETE) tech.key(TechKey::Default);
        else if (k == SDLK_q) tech.key(TechKey::PrevTab); else if (k == SDLK_e) tech.key(TechKey::NextTab);
        else return false;
        return true;
    }
    if (e.type == SDL_CONTROLLERBUTTONDOWN) {
        switch (e.cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: tech.key(TechKey::Up); break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: tech.key(TechKey::Down); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: tech.key(TechKey::Left); break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: tech.key(TechKey::Right); break;
        case SDL_CONTROLLER_BUTTON_A: tech.key(TechKey::Ok); break;
        case SDL_CONTROLLER_BUTTON_B: tech.key(TechKey::Back); break;
        case SDL_CONTROLLER_BUTTON_X: tech.key(TechKey::Default); break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: tech.key(TechKey::PrevTab); break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: tech.key(TechKey::NextTab); break;
        case SDL_CONTROLLER_BUTTON_GUIDE: tech.key(TechKey::Close); break;
        default: break;
        }
        return true;
    }
    if (e.type == SDL_MOUSEMOTION) { tech_at(e.motion.x, e.motion.y, x, y); tech.mouse_move(x, y); return true; }
    if (e.type == SDL_MOUSEBUTTONDOWN) { tech_at(e.button.x, e.button.y, x, y); if (e.button.button == SDL_BUTTON_LEFT) tech.mouse_click(x, y, 1); else if (e.button.button == SDL_BUTTON_RIGHT) tech.mouse_click(x, y, 2); return true; }
    if (e.type == SDL_MOUSEWHEEL) { if (e.wheel.y) tech.wheel(e.wheel.y); return true; }
    return false;
}

static std::string rom_needs()
{
    return "MK2 PC needs the arcade ROM of Mortal Kombat II, version L3.1\n(T-Unit, \"mk2\" in MAME; the game itself says REVISION 3.1).\nThe ROMs are NOT included and other versions do not work.\n\n"
           "Do not use mk2.zip as it is: UNZIP it. These are the files that go in:\n"
           "   Program:  ug12.l31  uj12.l31\n   Graphics:  ug14-vid ug16-vid ug17-vid ug19-vid ug20-vid ug22-vid\n                    uj14-vid uj16-vid uj17-vid uj19-vid uj20-vid uj22-vid\n   Sound:  su2.l1 su3.l1 su4.l1 su5.l1 su6.l1 su7.l1\n";
}
int main(int argc, char **argv)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    char *bp = SDL_GetBasePath(); basedir = bp ? bp : "./"; if (bp) SDL_free(bp);
    char *pp = SDL_GetPrefPath("mk2pc", "mk2pc"); prefdir = pp ? pp : "./"; if (pp) SDL_free(pp);
        optpath = prefdir + "mk2pc.ini"; cmospath = prefdir + "cmos.bin";
    opt.load(optpath);
    std::string romdir;   // resolved below, once the window exists (so a folder chooser / error box can be shown)
    load_keys();

    win = SDL_CreateWindow("MK2 PC", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                           400 * opt.window_scale, 300 * opt.window_scale, SDL_WINDOW_RESIZABLE | (opt.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | (opt.vsync ? SDL_RENDERER_PRESENTVSYNC : 0));   // vsync (VSYNC in SCREEN CONFIG): no tearing
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!win || !ren) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
#ifdef MK2_MAC_ICON
    if (fs::exists(prefdir + "rom_icon.png")) set_rom_icon(prefdir + "rom_icon.png"); else mk2_set_dock_icon();
#endif

    std::string err;
    {
        // ROM folder search: command line, saved choice, per-user folder, next to the program (or inside the .app), ./roms
        std::vector<std::string> cand;
        if (argc > 1) cand.push_back(argv[1]);
        if (!opt.romdir.empty()) cand.push_back(opt.romdir);
        cand.push_back(prefdir + "roms"); cand.push_back(basedir + "roms"); cand.push_back("roms");
        bool ok = false;
        for (const std::string &c : cand) { std::string e; if (fs::exists(c) && tu.load_roms(c, e)) { romdir = c; ok = true; break; } if (err.empty()) err = e; }
#ifdef MK2_ROM_UI
        // macOS / Windows app: no console, so ask for the folder with ROMs (mk2.zip unzipped) and remember it
        bool tried = false;
        while (!ok) {
            char buf[2048];
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "MK2 PC", (std::string(tried ? "That folder does not have the ROMs that are needed.\n\n" + err + "\n" : "") + rom_needs() +
                "\nChoose now the folder that holds those files.\n(You can also copy them to " + prefdir + "roms)").c_str(), win);
            tried = true;
            if (!mk2_choose_folder(buf, sizeof buf)) break;
            std::string e; if (tu.load_roms(buf, e)) { romdir = buf; ok = true; } else err = e;
        }
#endif
#ifdef MK2_ROM_UI
        {   // the per-user ROM folder always exists; offer (once) to copy ROMs found elsewhere into it
            std::error_code ec; const std::string home = prefdir + "roms";
            fs::create_directories(home, ec);
            std::string marker = prefdir + "roms_asked";
            if (ok && argc <= 1 && !fs::exists(marker) && fs::weakly_canonical(romdir, ec) != fs::weakly_canonical(home, ec)) {
                { FILE *mf = fopen(marker.c_str(), "w"); if (mf) { fputs("1\n", mf); fclose(mf); } }
                std::string msg = "Your ROMs are in:\n" + romdir + "\n\nCopy them to the app's own ROM folder?\n" + home + "\n\n(The originals are not deleted.)";
                const SDL_MessageBoxButtonData bt[] = { {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "Copy"}, {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Keep where they are"} };
                SDL_MessageBoxData md = {SDL_MESSAGEBOX_INFORMATION, win, "MK2 PC", msg.c_str(), 2, bt, nullptr};
                int pick = 0; SDL_ShowMessageBox(&md, &pick);
                if (pick == 1) {
                    for (auto &de : fs::directory_iterator(romdir, ec)) if (de.is_regular_file(ec)) fs::copy_file(de.path(), fs::path(home) / de.path().filename(), fs::copy_options::overwrite_existing, ec);
                    std::string e2; if (tu.load_roms(home, e2)) romdir = home;
                }
            }
        }
#endif
        if (!ok) {
            fatal("Could not load the ROMs.\n" + err + "\n" + rom_needs() + "\nPut them in " + prefdir + "roms\nor pass the folder as an argument.");
            return 1;
        }
        opt.romdir = romdir;
    }
    tu.reset();
    tu.load_cmos(cmospath);
    if (!romfont_build(*tu.gfx_store())) {
        fatal(("These ROM files are not the expected ones.\n" + rom_report(romdir) + "\n" + rom_needs()).c_str());
        return 1;
    }
    make_font_texture();
    {   // made from the player's own ROM the first time (kept in the per-user folder): title loop and Color Edit data
        const std::string lp = prefdir + "title_loop.bin", cp = prefdir + "fighter_colors.bin", gp = prefdir + "gen_cmos.bin", ip = prefdir + "rom_icon.png", sp = prefdir + "stages.bin";
        bool have_l = fm.title.load_loop(lp), have_c = fm.fc.load(cp), have_s = fm.load_stages(sp);
        auto status = [&](const char *l1, const char *l2) {
            SDL_PumpEvents();
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren);
            int ww, hh; SDL_GetRendererOutputSize(ren, &ww, &hh);
            float sc = (float)std::max(1, std::min(ww / 400, hh / 254)); SDL_RenderSetScale(ren, sc, sc);
            text(20, 90, "PREPARING DATA FROM YOUR ROM", 255, 255, 255);
            text(20, 112, l1, 200, 200, 200); text(20, 130, l2, 200, 200, 200);
            SDL_RenderPresent(ren); SDL_RenderSetScale(ren, 1, 1);
        };
        auto save = [&](const std::string &path, const std::vector<uint8_t> &d) { FILE *f = fopen(path.c_str(), "wb"); if (f) { fwrite(d.data(), 1, d.size(), f); fclose(f); } };
        const char *once = "THIS ONLY HAPPENS THE FIRST TIME";
        const bool have_i = fs::exists(ip);
        if (!have_l || !have_c || !have_i || !have_s) {
            if (!fs::exists(gp)) { status("SETTINGS MEMORY...", once); make_cmos(romdir, gp); }
        }
        if (!have_i) { status("ICON...", once); Image art; if (icon_capture_art(romdir, gp, art)) png_save(ip, art); }
        if (!have_s) {
            std::vector<uint8_t> d;
            if (make_stage_pictures(romdir, gp, d, [&](int g, int n) { char b[64]; snprintf(b, sizeof b, "STAGE %d OF %d", g + 1, n); status(b, once); })) { save(sp, d); fm.load_stages(sp); }
        }
        if (!have_l) {
            status("TITLE SCREEN...", once);
            std::vector<uint8_t> d; if (make_title_loop_file(romdir, gp, d)) { save(lp, d); fm.title.load_loop(lp); }
        }
        if (!have_c) {
            std::vector<uint8_t> d;
            if (make_fighter_colors(romdir, gp, d, [&](int g, int n) { char b[64]; snprintf(b, sizeof b, "FIGHTER %d OF %d", g + 1, n); status(b, once); })) { save(cp, d); fm.fc.load(cp); }
        }
    }
    for (const std::string &sd : {std::string("fills"), basedir + "fills"})   // text rules (fatality dim, white flash, stage edges)
        if (fs::exists(sd)) { tu.fills.load(sd); break; }
    set_rom_icon(prefdir + "rom_icon.png");
    apply_options();
    build_menu();

    if (tu.audio_on) {
        SDL_AudioSpec want{}, have{};
        want.freq = 44100; want.format = AUDIO_S16SYS; want.channels = 1; want.samples = 1024;
        adev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (adev) { tu.dcs.set_output_rate(have.freq); SDL_PauseAudioDevice(adev, 0); }
        else fprintf(stderr, "Audio: %s\n", SDL_GetError());
    } else fprintf(stderr, "Warning: the sound ROMs (su2..su7) are missing; the game runs without sound.\n");
    open_pads();

    const double frame_s = 1.0 / 54.706;
    Uint64 freq = SDL_GetPerformanceFrequency(), last_t = SDL_GetPerformanceCounter();
    double acc = 0;                       // emulated time owed (seconds)
    bool dirty = true;
    SDL_RendererInfo rinfo{}; SDL_GetRendererInfo(ren, &rinfo);
    bool vsync = (rinfo.flags & SDL_RENDERER_PRESENTVSYNC) != 0;
    bool vsync_opt = opt.vsync, smooth_opt = opt.smooth;
    std::vector<uint32_t> pix;
    Uint32 last_save = SDL_GetTicks();
    bool ff = false;

    while (!want_quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) want_quit = true;
            else if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED) {
                for (auto &p : pads) if (p) { SDL_GameControllerClose(p); p = nullptr; }
                open_pads();
            }
            else if (tech.open && rebind < 0 && tech_event(e)) {}
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                SDL_Keycode k = e.key.keysym.sym;
                if (rebind >= 0) {
                    if (k != SDLK_ESCAPE) {
                        opt.keys[BINDS[rebind].name] = SDL_GetKeyName(k);
                        keycode[rebind] = SDL_GetScancodeFromKey(k);
                    }
                    rebind = -1;
                    continue;
                }
                if (fm.menu.open) fm.menu.player = 0;      // keyboard = player 1
                if (!any_menu() && k == SDLK_p) { paused = !paused; say(paused ? "PAUSED (P)" : "Resumed"); }
                else if (shot_key(e.key.keysym)) { want_shot = true; tech.close(); }      // in every screen; the technical menu closes to show the notice
                else if (k == SDLK_ESCAPE || k == SDLK_F1) { if (!fm.menu.open) tech.show(); else if (k == SDLK_ESCAPE) fm.menu.key(MenuKey::Back); }
                else if (k == SDLK_F11 || ((e.key.keysym.mod & KMOD_ALT) && k == SDLK_RETURN)) { opt.fullscreen = !opt.fullscreen; want_full = true; }
                else if (fm.menu.open) {
                    if (k == SDLK_UP) fm.menu.key(MenuKey::Up);
                    else if (k == SDLK_DOWN) fm.menu.key(MenuKey::Down);
                    else if (k == SDLK_LEFT) fm.menu.key(MenuKey::Left);
                    else if (k == SDLK_RIGHT) fm.menu.key(MenuKey::Right);
                    else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) fm.menu.key(MenuKey::Ok);
                    else if (e.key.keysym.scancode == start1_key()) fm.menu.key(MenuKey::Ok);   // the START key works in the menus like START on a controller
                }
            }
            else if (e.type == SDL_CONTROLLERBUTTONDOWN && fm.menu.open) {
                fm.menu.player = 0;
                for (int pi = 0; pi < 2; pi++) if (pads[pi] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[pi])) == e.cbutton.which) fm.menu.player = pi;   // which controller pressed
                switch (e.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_DPAD_UP: fm.menu.key(MenuKey::Up); break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN: fm.menu.key(MenuKey::Down); break;
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT: fm.menu.key(MenuKey::Left); break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: fm.menu.key(MenuKey::Right); break;
                case SDL_CONTROLLER_BUTTON_A: fm.menu.key(MenuKey::Ok); break;
                case SDL_CONTROLLER_BUTTON_B: fm.menu.key(MenuKey::Back); break;
                case SDL_CONTROLLER_BUTTON_START: fm.menu.key(MenuKey::Ok); break;
                default: break;
                }
            }
            else if (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE) tech.show();
        }
        if (want_full) { SDL_SetWindowFullscreen(win, opt.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); want_full = false; }
        if (want_reset) { fm.restart_attract(); want_reset = false; }

        ff = SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_TAB] != 0 && !any_menu();
        {
            Uint64 now = SDL_GetPerformanceCounter();
            acc += (double)(now - last_t) / freq; last_t = now;
            if (acc > 0.1) acc = 0.1;
        }
        if (!any_menu() && paused) { acc = 0; if (adev) SDL_ClearQueuedAudio(adev); }
        else if (!any_menu()) {
            // emulate whole arcade frames (54.7 Hz) against the real clock; the display repeats a picture when no new frame is due
            // ARCADE / PRACTICE: the automatic coin + START run in one burst, so the attract screens in between are never shown
            while (fm.inject > 0) { tu.in0 = tu.in1 = tu.in2 = 0xffff; fm.apply_inject(tu); tu.run_frame(); fm.per_frame(tu, opt); audio_pump(true); dirty = true; acc = 0; }
            // PRACTICE: the Battle Plan screen is fast-forwarded out of sight
            for (int g = 0; g < 1500 && fm.bp_skip; g++) { tu.in0 = tu.in1 = tu.in2 = 0xffff; fm.skip_battle_plan(tu); tu.run_frame(); fm.per_frame(tu, opt); audio_pump(true); dirty = true; acc = 0; }
            const double step = ff ? frame_s / 4 : frame_s / opt.speed_mul();
            int n = 0;
            while (acc >= step && n < 8) {
                read_inputs();
                fm.filter_inputs(tu);
                fm.apply_inject(tu); fm.versus_inputs(tu); fm.select_hook(tu); fm.skip_battle_plan(tu);
                if (fm.poll_start(tu)) break;
                tu.run_frame();
                fm.per_frame(tu, opt);
                {   // vibration: a fighter took a hit (health bar words in RAM)
                    static Rumble rb; RumbleEvent *e = rb.ev; int ne = rb.update(tu.ram_data());
                    if (opt.rumble) for (int i = 0; i < ne; i++) if (e[i].player >= 0 && e[i].player < 2 && pads[e[i].player]) {
                        Uint16 lo = (Uint16)(e[i].strength * 655), hi = (Uint16)(e[i].strength * 400);
                        SDL_GameControllerRumble(pads[e[i].player], lo, hi, (Uint32)e[i].ms);
                    }
                }
                audio_pump(ff);
                acc -= step; n++; dirty = true;
            }
        } else {   // a menu is open: emulation paused, only the sound CPU runs (menu sounds / title music)
            int k = 0;
            while (acc >= frame_s && k < 8) { tu.ui_tick(); fm.menu_tick(); audio_pump(false); acc -= frame_s; k++; }
            dirty = true;
        }

        if (vsync_opt != opt.vsync) {   // VSYNC toggled in SCREEN CONFIG
            vsync_opt = opt.vsync;
#if SDL_VERSION_ATLEAST(2, 0, 18)
            vsync = SDL_RenderSetVSync(ren, opt.vsync ? 1 : 0) == 0 && opt.vsync;
#else
            say("VSYNC takes effect on the next start");
#endif
        }
        if (smooth_opt != opt.smooth) {   // SMOOTHING toggled: the game, title and menu textures all follow it
            smooth_opt = opt.smooth;
            SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, opt.smooth ? "1" : "0");
#if SDL_VERSION_ATLEAST(2, 0, 12)
            for (SDL_Texture *t : {tex_game, tex_title, tex_menu}) if (t) SDL_SetTextureScaleMode(t, opt.smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
#else
            if (tex_menu) { SDL_DestroyTexture(tex_menu); tex_menu = nullptr; }
            if (tex_title) { SDL_DestroyTexture(tex_title); tex_title = nullptr; }
            tex_game_reset = true;
#endif
        }
        if (tex_game_reset) { tex_game_reset = false; make_game_texture(); dirty = true; }
        if (tex_scale != tu.render_scale() || !tex_game) { make_game_texture(); dirty = true; }
        const int S = tex_scale;
        if (dirty) {
            pix.resize((size_t)TUnit::W * S * TUnit::H * S);
            tu.render_rgba(pix.data());
            if (!any_menu() || fm.pause_open) fm.overlay_infinity(pix.data(), S);
            SDL_UpdateTexture(tex_game, nullptr, pix.data(), TUnit::W * S * 4);
            dirty = false;
        }

        int ow, oh; SDL_GetRendererOutputSize(ren, &ow, &oh);
        double ar = opt.aspect43 ? 4.0 / 3.0 : (double)PIC_W / TUnit::H;
        int dw = ow, dh = (int)(ow / ar);
        if (dh > oh) { dh = oh; dw = (int)(oh * ar); }
        SDL_Rect dst{(ow - dw) / 2, (oh - dh) / 2, dw, dh};
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        if (fm.use_title() && fm.title.have) {   // the main menu is always drawn over the title screen
            if (!tex_title) {
                SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, opt.smooth ? "1" : "0");
                tex_title = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, fm.title.w, fm.title.h);
                fm.title.restart();
                SDL_UpdateTexture(tex_title, nullptr, fm.title.img.data(), fm.title.w * 4);
                title_t0 = SDL_GetTicks(); title_shown = 0;
            }
            // advance the animation in real time (the arcade ran at 54.7 fps)
            while (fm.title.animated && (double)(SDL_GetTicks() - title_t0) * 54.7 / 1000.0 > title_shown + 1) {
                fm.title.tick(); title_shown++; if (title_shown > 100000) { title_t0 = SDL_GetTicks(); title_shown = 0; }
                SDL_UpdateTexture(tex_title, nullptr, fm.title.img.data(), fm.title.w * 4);
            }
            SDL_Rect tsrc{CROP_X * fm.title.w / TUnit::W, 0, fm.title.w - 2 * (CROP_X * fm.title.w / TUnit::W), fm.title.h};
            SDL_RenderCopy(ren, tex_title, &tsrc, &dst);
        } else { SDL_Rect gsrc{CROP_X * S, 0, PIC_W * S, TUnit::H * S}; if (!fm.cover) SDL_RenderCopy(ren, tex_game, &gsrc, &dst); if (tex_title) { SDL_DestroyTexture(tex_title); tex_title = nullptr; } }
        // overlay drawn in a 400x300 virtual space mapped onto the picture
        int mw = ow, mh = ow * 3 / 4;
        if (mh > oh) { mh = oh; mw = oh * 4 / 3; }
        SDL_Rect ov{(ow - mw) / 2, (oh - mh) / 2, mw, mh};
        SDL_RenderSetViewport(ren, &ov);
        SDL_RenderSetScale(ren, mw / 400.0f, mh / 300.0f);
        if (fm.menu.open) {
            static uint32_t mbuf[Menu::W * 2 * Menu::H * 2]; static int tex_menu_k = 0;
            const int K = fm.menu.scale();             // 2 = the main menu
            fm.menu.draw(mbuf);
            if (tex_menu && tex_menu_k != K) { SDL_DestroyTexture(tex_menu); tex_menu = nullptr; }
            if (!tex_menu) { tex_menu_k = K; SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, opt.smooth ? "1" : "0"); tex_menu = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, Menu::W * K, Menu::H * K); SDL_SetTextureBlendMode(tex_menu, SDL_BLENDMODE_BLEND); }
            SDL_UpdateTexture(tex_menu, nullptr, mbuf, Menu::W * K * 4);
            SDL_Rect full{0, 0, 400, 300};
            SDL_RenderCopy(ren, tex_menu, nullptr, &full);
        }
        if (!tech.open && SDL_GetTicks() < toast_until) text(6, 288, toast, 255, 255, 120);
        SDL_RenderSetScale(ren, 1.0f, 1.0f);
        SDL_RenderSetViewport(ren, nullptr);
        if (tech.open) draw_tech(ow, oh);
        if (paused && !any_menu()) text(6, 288, "PAUSED", 255, 255, 120);
        if (want_shot) {
            want_shot = false;
            Image im; im.w = PIC_W * S; im.h = TUnit::H * S; im.px.resize((size_t)im.w * im.h);
            for (int yy = 0; yy < im.h; yy++) memcpy(&im.px[(size_t)yy * im.w], &pix[(size_t)yy * TUnit::W * S + CROP_X * S], (size_t)im.w * 4);
            std::error_code ec; fs::create_directories(prefdir + "screenshots", ec);
            std::string stamp = std::to_string(SDL_GetTicks());
            std::string f = prefdir + "screenshots/mk2_" + stamp + ".png";
            // the palette of that same instant goes next to the picture (mk2_<n>.pal) for fade/dimming analysis
            if (FILE *pf = fopen((prefdir + "screenshots/mk2_" + stamp + ".pal").c_str(), "wb")) { fwrite(tu.pal_data(), 2, 32768, pf); fclose(pf); }
            if (tu.evlog) { fprintf(tu.evlog, "SHOT mk2_%s.png frame=%u\n", stamp.c_str(), tu.frame); fflush(tu.evlog); }
            say(png_save(f, im) ? "SCREENSHOT SAVED: MK2_" + stamp + ".PNG" : "COULD NOT SAVE THE SCREENSHOT");
        }
        SDL_RenderPresent(ren);

        if (SDL_GetTicks() - last_save > 1000) { save_all(); last_save = SDL_GetTicks(); }

        if (!vsync) SDL_Delay(2);   // no vsync available: avoid spinning
    }
    save_all();
    if (adev) SDL_CloseAudioDevice(adev);
    SDL_Quit();
    return 0;
}
