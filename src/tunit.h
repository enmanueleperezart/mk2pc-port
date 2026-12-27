// Midway T-Unit board (MK2 L3.1): memory map, DMA blitter registers, video timing.
// Memory map and register semantics follow MAME's midtunit driver (BSD-3-Clause).
#pragma once
#include <stdio.h>
#include "mods.h"
#include "fills.h"
#include <stdint.h>
#include <string>
#include <vector>
#include "tms34010.h"
#include "blitter.h"
#include "gfxstore.h"
#include "dcs.h"
#include <memory>
#include <set>

class TUnit {
public:
    uint16_t *ram_data() { return ram.data(); }   // debug/cheat access (16-bit words, base = CPU bit address 0x01000000)
    size_t ram_size() const { return ram.size(); }
    const uint8_t *prog_data() const { return prog.data(); } size_t prog_size() const { return prog.size(); }
    uint16_t *pal_data() { return palette.data(); }
    const uint16_t *pal_game_data() const { return pal_game.data(); }   // last value the GAME wrote per entry (Color Edit overrides `palette`, not this)   // debug access (32768 x555 entries)
    TUnit();
    bool load_roms(const std::string &dir, std::string &err);
    void reset();
    void run_frame();                 // one video frame (289 scanlines)
    // inputs (active low words)
    uint16_t in0 = 0xffff, in1 = 0xffff, in2 = 0xffff, dsw = 0xfc7d;
    // video
    static const int W = 400, H = 254;
    int shadow_alpha = 100;              // % opacity of cast shadows (100 = original, drawn opaque)
    Fills fills;                         // fatality-dim / white-flash / stage-edge rules (see fills.h)
    Mods mods;                           // active sprite replacements (fill with mods.load_pack)
    void mods_changed();                 // call after changing `mods`
    int export_from_frame = 0;           // only export sprites once the frame counter reaches this
    std::string export_dir;              // when set, every distinct sprite drawn is written here as PNG + pack.txt
    int render_scale() const { return mods.max_k > 0 ? mods.max_k : 1; }
    void render_rgba(uint32_t *out);     // (W*S)x(H*S) 0xAABBGGRR, shadows blended, mods composited
    void render(uint16_t *rgb555_out);   // 400x254, palette applied
    void render_indices(uint16_t *out);  // 15-bit palette indices
    // diagnostics
    tms34010_device cpu;
    Dcs dcs;
    // Sound-command tap: every byte the game writes to the DCS latch (bit 8 = run line) is also passed here (used by tools that log the game's sound commands).
    void ui_sound(int id);               // menu sounds replayed from the game's own sound commands (0 move, 1 accept, 2 back)
    void set_credit_text(int style);     // 0 original "FREE  PLAY", 1 blank, 2 "PRESS START" (same 12-byte slot of the program ROM image)
    int credit_style = 0;
    uint32_t bp_seen = ~0u;             // last frame in which the Battle Plan background was drawn
    uint16_t sky_ref = 0, sky_last = 0; long sky_sum = 0, sky_win = 0; int sky_n = 0, sky_twin = 0;   // see flat_sky()
    void flat_sky();
    const uint16_t *death_custom[2] = {nullptr, nullptr};   // COLOR EDIT colours (256 entries, 0 = original) of a player who picked them
    int death_slot[2] = {0, 0}; bool death_on = false;
    const uint16_t *rom_pal(uint32_t table, int n);
    void death_colors();
    void reptile_portrait(); int rep_blk[2] = {-1, -1}; uint16_t rep_put[2][128] = {};
    void keep_sky();
    int ke_t = 0, ke_whites = 0, ke_drawn = 0; long ke_sum = 0; uint16_t ke_sky = 0; bool ke_new = true, ke_dark = false, ke_flash = false, ke_black = false, ke_armed = false; int ke_page = 0, ke_left = 0;   // Shao Kahn's end (see kahn_ending)
    std::vector<std::pair<uint16_t, int>> ke_ix;             // colours of the arena on screen and how many pixels each has
    std::vector<uint16_t> ke_fb, ke_pal;                     // the page of the story on screen, and its colours
    void ending_pages();
    bool ke_grey = false, ke_going = false;
    std::vector<uint16_t> fs_prev; uint32_t fs_portal = 0; int fs_marks = 0, fs_quiet = 0, fs_t = 0, fs_gone = 0, fs_ref = 0, fs_new = 0; uint16_t fs_sky = 0; bool fs_white = false, fs_empty = false;   // flashes in a fight (see fight_flash)
    int junk_draw = 0, junk_n = 0;                           // hidden until the new picture is complete
    void fight_flash();
    void kahn_ending();
    void raiden_ending(uint32_t *out) const;
    void battle_plan_ground(uint32_t *out) const;
    bool cont_panel = false;            // the continue panels of a finished 2-player match have begun to be drawn (cleared by reset)
    void ui_cmd(int a, int b);           // any two-byte sound command (a,b) of the sound CPU, e.g. (02,1b) = a voice, (00,id) = music
    void ui_music(int id);               // sound test: play music command (00,id); id 0 = silence
    void ui_tick();                      // advance the sound CPU by one display frame while the emulation is paused (menus)
    void (*snd_hook)(void *ctx, uint16_t v) = nullptr; void *snd_ctx = nullptr;
    bool audio_on = false;          // set by load_roms when su2..su7 are found
    uint32_t dma_count = 0, frame = 0;
    // Transition-garbage hider: between a global palette wipe (screen change begins) and the next bulk palette load
    // (new screen ready) the arcade shows stale VRAM with wrong palettes. While `junk_active`, output is black.
    bool cmos_trace = false;
    bool hide_junk = true;
    FILE *evlog = nullptr;               // optional: palette-event log (frame, entries changed, blocks, brightness delta, screen brightness)
    struct FrRec { uint32_t frame, pal_ch, dmas; int nb, d; uint64_t bl0, bl1; uint32_t fbh; };
    FrRec ring[120]; int ring_n = 0; uint32_t dma_cnt = 0;      // last frames, dumped to the event log when a white flash starts
    uint16_t wfx_last63 = 0; bool wfx_active = false; int wfx_timer = 0; bool wfx_ended = false; int wfx_after = 0;   // white page-clear flash (Pit II fatality) handling
    uint32_t junk_color = 0xff000000u;   // colour shown while hiding (black; white for specific cases)
    bool junk_active = false;
    std::vector<uint16_t> shown_pal, game_pal, hold_pal;
    uint32_t prev_pal_ch = 0, pal_ch = 0; int pal_d = 0; uint64_t pal_bl[2] = {0, 0}; int junk_timer = 0, junk_quiet = 0; bool junk_armed = false; int junk_hold = 0, junk_wait = 0; long last_lum = 0; uint32_t last_fbh = 0, cur_fbh = 0;
    int disp_row0 = 0;                   // first VRAM row (mod 512) of the page being displayed this frame
    int tear_acc = 0, tear_last = 0;     // pixels drawn into the displayed page during a frame / in the last finished frame
    uint32_t last_pc_bad = 0;
    int fighter_block = 2;         // the palette block drawn when fighter_only is set
    bool fighter_only = false;     // draw only palette block 2 (player 1) and page-clear fills: a fighter on an empty background, with nothing in front of it
    std::set<int> only_pals;   // debug/export: if not empty, draw only DMAs using these palette blocks (pal>>8)
    bool hide_timer = false;      // PRACTICE: the round-timer digits are not drawn (the front menu draws an infinity sign instead)
    std::set<uint32_t> skip_offs; // sprites (by graphics ROM offset) that are not drawn at all (e.g. the round timer digits in PRACTICE)
    std::vector<uint32_t> seen_offs, seen_wh; bool log_offs = false;   // debug: record the offsets drawn this frame
    std::set<uint64_t> only_keys; // debug/export: if not empty, draw only these (off,w,h) sprites
    int dbg_skip_pal=-1, dbg_skip_mode=-1;   // debug: skip DMAs matching palette / mode
    bool trace_dma = false;
    uint16_t dmareg[18] = {};
    GfxStore *gfx_store() { return gfx_.get(); }
    // Computer difficulty (1..5), stored in the CMOS like the arcade's Test Menu does (value + its checksum byte). Applies from the next game started.
    int get_difficulty() const;
    void set_difficulty(int level);
    bool load_cmos(const std::string &path);
    bool save_cmos(const std::string &path) const;
    const std::vector<uint16_t> &cmos_words() const { return cmos; }
    uint16_t read16(uint32_t bitaddr);
    void write16(uint32_t bitaddr, uint16_t v);
private:
    std::vector<uint8_t> prog;      // 1 MB, mapped at bit address 0xff800000 (and mirror 0x1f800000)
    std::unique_ptr<GfxStore> gfx_;   // 12 MB, ROM_LOAD32_BYTE layout
    std::vector<uint8_t> scratch;     // sprite span buffer
    std::vector<uint16_t> ext_vram;   // scratch page for mirrored sprite extensions (see Fills::SprExt)
    struct ChainPiece { uint32_t frame; int x0, x1; bool flip, tile; DmaState s; int bpp, command, zero, nonz; };
    std::vector<ChainPiece> chain_pg[2];      // the pieces of the rail (Fills::Chain) on each of the two display pages
    void complete_chain(int row0, int col0);
    void extend_sprite(const struct DmaState &s, int bpp, int command, int zero, int nonz, bool scale);
    std::vector<uint32_t> ovl, ofb;   // mod overlay in vram space (K x), and as scanned out
    std::vector<uint16_t> ownv;       // vram value a mod pixel was drawn over (valid while vram still equals it)
    std::set<uint64_t> exp_keys_;
    void draw_mod(const ModSprite &m, const DmaState &s, int command);
    void export_sprite(const DmaState &s, int bpp, int command, uint32_t off);
    std::vector<uint8_t> sfb;       // per-pixel shadow flag of the last scanned-out frame
    int mode1_n = 0, edge_nf = 0;
    uint32_t sr_row = ~0u;           // shift register kept lazily: the row it was loaded from (no 2 KB copies per transfer)
    std::vector<uint16_t> vram;     // 0x80000 entries: low byte pixel, high byte palette
    std::vector<uint16_t> ram;      // 0x1000000..0x13fffff (bits) = 512 KB
    std::vector<uint16_t> cmos;     // 16 KB
    std::vector<uint16_t> palette;  // 32768 entries
    std::vector<uint16_t> pal_game; // same, as last written by the game itself
    uint16_t control = 0;
    uint32_t gfxbank[2] = {0, 0x400000};
    uint8_t videobank = 0;
    uint16_t mk2_prot = 0;
    long long dma_end_cycle = -1;
    int cycle_frac = 0;
    void dma_write(int offset, uint16_t data);
    void dma_start();
    static uint16_t rd(void *c, uint32_t a) { return ((TUnit *)c)->read16(a); }
    static void wr(void *c, uint32_t a, uint16_t v) { ((TUnit *)c)->write16(a, v); }
    static void to_sr(void *c, uint32_t a, uint16_t *sr);
    static void from_sr(void *c, uint32_t a, uint16_t *sr);
    uint16_t vram_r(uint32_t off);
    void vram_w(uint32_t off, uint16_t data);
    void scanline_out(int vcount);
    std::vector<uint16_t> fb;       // 400 x 254 palette indices of the last frame
    void run_cycles(int n);
    long long dcs_synced_ = 0;
    void dcs_sync();
};
