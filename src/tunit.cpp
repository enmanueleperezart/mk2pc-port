#include <cmath>
#include "deathmap.h"
#include "tunit.h"
#include "romset.h"
#include "options.h"
#include <stdio.h>
#include <string.h>
#include <algorithm>
#define ENVON(n) ([]{ static const bool v_ = getenv(n) != nullptr; return v_; }())   // environment debug switches: looked up once per call site (not every frame / DMA)

TUnit::TUnit() : vram(0x80000, 0), ram(0x40000, 0), cmos(0x2000, 0), palette(0x8000, 0), pal_game(0x8000, 0), fb(W * H, 0), sfb(W * H, 0), scratch(0x100000 + 64, 0)
{
    tms_bus b; b.read16 = rd; b.write16 = wr; b.ioreg_write = nullptr; b.ctx = this;
    cpu.set_bus(b);
    cpu.to_shiftreg = to_sr; cpu.from_shiftreg = from_sr;
}

static bool slurp(const std::string &path, std::vector<uint8_t> &out)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    out.resize(n);
    size_t r = fread(out.data(), 1, n, f); fclose(f);
    return r == (size_t)n;
}

bool TUnit::load_roms(const std::string &dir, std::string &err)
{
    std::vector<uint8_t> a, b;
    prog.assign(0x100000, 0);
    if (!slurp(rom_find(dir, "uj12.l31"), a) || !slurp(rom_find(dir, "ug12.l31"), b)) { err = rom_report(dir); return false; }
    if (a.size() != 0x80000 || b.size() != 0x80000) { err = rom_report(dir); return false; }
    for (size_t i = 0; i < 0x80000; i++) { prog[2 * i] = a[i]; prog[2 * i + 1] = b[i]; }   // uj12 = even, ug12 = odd
    // Goro's Lair (stage 9) has no name on the "BATTLE" screen, because the arcade never shows it there ("NO NAME"): the pointer of the table is sent to a text of ours,
    // written in the unused end of the program.
    if (memcmp(&prog[0x1463c], "NO NAME", 8) == 0 && prog[0x145ca] == 0xe0 && prog[0xc0000] == 0xff) {
        memcpy(&prog[0xc0000], "GORO'S LAIR", 12);
        const uint32_t p = 0xff800000u + 0xc0000u * 8; for (int i = 0; i < 4; i++) prog[0x145ca + i] = (uint8_t)(p >> (8 * i));
    }
    // prog holds little-endian 16-bit words (even byte = uj12, odd = ug12): the CPU core reads it directly as words (no second copy)
    cpu.rom16 = reinterpret_cast<const uint16_t *>(prog.data()); cpu.rom_words = (uint32_t)(prog.size() / 2);
    { std::string e2; audio_on = dcs.load_roms(dir, e2); }   // sound ROMs (su2..su7) are optional: without them the game runs silent
    auto ram = std::make_unique<RamGfx>();
    ram->data.assign(0xc00000, 0);
    std::vector<uint8_t> &gfxrom = ram->data;
    // ROM_LOAD32_BYTE: group g (0..2) at 0x400000*g: ug=+0, uj=+1, ug(next)=+2, uj(next)=+3
    static const char *names[3][4] = {
        {"ug14-vid", "uj14-vid", "ug19-vid", "uj19-vid"},
        {"ug16-vid", "uj16-vid", "ug20-vid", "uj20-vid"},
        {"ug17-vid", "uj17-vid", "ug22-vid", "uj22-vid"},
    };
    for (int g = 0; g < 3; g++)
        for (int k = 0; k < 4; k++) {
            std::vector<uint8_t> d;
            if (!slurp(rom_find(dir, names[g][k]), d) || d.size() != 0x100000) { err = rom_report(dir); return false; }
            for (size_t i = 0; i < 0x100000; i++) gfxrom[(size_t)g * 0x400000 + i * 4 + k] = d[i];
        }
    gfx_ = std::move(ram);
    return true;
}

void TUnit::reset()
{
    // The attract page "LONGEST WINNING STREAKS" queues its text through a display-list routine (0xFF80A7D0) that leaves its
    // queue flag (RAM word 0x1F72) set when it returns early for a blank character. The frame interrupt then never flushes the
    // list and the rows are not drawn. Releasing the flag at the routine exit (0xFF80A7A0) lets the list drain.
    cpu.fix_pc = 0xff80a7a0u; cpu.fix_ram = ram.data(); cpu.fix_idx = 0x1f72;
    std::fill(vram.begin(), vram.end(), 0);
    std::fill(ram.begin(), ram.end(), 0);
    std::fill(palette.begin(), palette.end(), 0);
    memset(dmareg, 0, sizeof(dmareg));
    control = 0; gfxbank[0] = 0; videobank = 0; mk2_prot = 0; dma_end_cycle = -1; cycle_frac = 0; frame = 0; dma_count = 0; cont_panel = false; bp_seen = ~0u; sky_ref = 0; sky_n = 0;
    cpu.reset(); dcs_synced_ = 0; sr_row = ~0u;
    if (audio_on) {
        // Left alone after a reset, the sound board tests its ROMs for 2.4 s (deaf to every command) and then plays its power-up "bong". In a menu the main CPU is
        // paused and nobody talks to it, so it was heard there. The game's own first command (00,00 = silence) skips the test and leaves the board ready.
        dcs.reset_line(false); dcs.reset_line(true);
        const size_t have = dcs.pcm().size();
        auto wait = [this](int n) { while (n-- > 0) dcs.advance_host_cycles(2500); };   // n x 0.4 ms
        wait(50); dcs.host_write(0x100); wait(2); dcs.host_write(0x100); wait(500);   // (for a tenth of a second it still mixes up the next command)
        dcs.pcm().resize(std::min(have, dcs.pcm().size()));                              // that time is not played
    }
}

// ---------------- VRAM ----------------
uint16_t TUnit::vram_r(uint32_t offset)
{
    offset *= 2;
    if (videobank) return (vram[offset] & 0x00ff) | ((vram[offset + 1] & 0x7fff) << 8);
    return ((vram[offset] & 0x7fff) >> 8) | (vram[offset + 1] & 0x7f00);
}
void TUnit::vram_w(uint32_t offset, uint16_t data)
{
    offset *= 2;
    if (videobank) {
        vram[offset]     = (data & 0xff) | ((dmareg[8] & 0xff) << 8);
        vram[offset + 1] = ((data >> 8) & 0xff) | (dmareg[8] & 0xff00);
    } else {
        vram[offset]     = (vram[offset] & 0xff) | ((data & 0xff) << 8);
        vram[offset + 1] = (vram[offset + 1] & 0xff) | (data & 0xff00);
    }
}
#ifdef SRCHECK
long sr_bad = 0, sr_n = 0;
#endif
void TUnit::to_sr(void *c, uint32_t a, uint16_t *sr)
{
    TUnit *t = (TUnit *)c;
    t->sr_row = a >> 3;
    sr[0] = t->vram[a >> 3];
#ifdef SRCHECK
    memcpy(sr, &t->vram[a >> 3], 2 * 512 * sizeof(uint16_t));
#endif
}
void TUnit::from_sr(void *c, uint32_t a, uint16_t *sr)
{
    TUnit *t = (TUnit *)c;
    uint32_t d = a >> 3;
    if (t->sr_row == ~0u) { memcpy(&t->vram[d], sr, 2 * 512 * sizeof(uint16_t)); return; }
#ifdef SRCHECK
    sr_n++; if (memcmp(&t->vram[t->sr_row], sr, 2 * 512 * sizeof(uint16_t))) sr_bad++;
    memcpy(&t->vram[d], sr, 2 * 512 * sizeof(uint16_t));
#else
    if (d != t->sr_row) memmove(&t->vram[d], &t->vram[t->sr_row], 2 * 512 * sizeof(uint16_t));
#endif
}

// ---------------- bus ----------------
uint16_t TUnit::read16(uint32_t a)
{
    a &= ~15u;
    if (a < 0x00400000) return vram_r(a >> 4);
    if (a >= 0xff800000) return prog[(a - 0xff800000) >> 3] | (prog[((a - 0xff800000) >> 3) + 1] << 8);
    if (a >= 0xc0000000 && a < 0xc0000200) return cpu.io_register_r((a - 0xc0000000) >> 4);
    if (a >= 0x01000000 && a < 0x01400000) return ram[(a - 0x01000000) >> 4];
    if (a >= 0x01400000 && a < 0x01420000) { if (cmos_trace && (((a - 0x01400000) >> 4) >= 0xC00 || getenv("CMOSALL"))) fprintf(stderr, "CR %u %05x pc=%08x\n", frame, (unsigned)((a - 0x01400000) >> 3), cpu.ppc()); return cmos[(a - 0x01400000) >> 4]; }
    if (a >= 0x01600000 && a < 0x01600010) return in0;
    if (a >= 0x01600010 && a < 0x01600020) return in1;
    if (a >= 0x01600020 && a < 0x01600030) return in2;
    if (a >= 0x01600030 && a < 0x01600040) return dsw;
    if (a >= 0x01800000 && a < 0x01880000) return palette[(a - 0x01800000) >> 4];
    if (a >= 0x01a80000 && a < 0x01a80100) { int o = (a - 0x01a80000) >> 4; if (cpu.pc_log && getenv("DMAR")) fprintf(stderr, "DMAR reg=%d v=%04x pc=%08x\n", o, dmareg[o == 0 ? 1 : o], cpu.ppc()); return dmareg[o == 0 ? 1 : o]; }
    if (a >= 0x01d00000 && a < 0x01d00020 && audio_on) dcs_sync();
    if (a >= 0x01d01020 && a < 0x01d01040 && audio_on) dcs_sync();
    if (a >= 0x01d00000 && a < 0x01d00020) return audio_on ? dcs.host_status() : 0x00c0;
    if (a >= 0x01d01020 && a < 0x01d01040) return audio_on ? (dcs.host_read() & 0xff) : 0;
    if (a >= 0x02000000 && a < 0x08000000) {
        uint32_t off = (a - 0x02000000) >> 4;
        uint32_t base = gfxbank[(off >> 21) & 1];
        off = (off & 0x1fffff) * 2;
        uint8_t b[2];
        gfx_->read(base + off, b, 2);
        return b[0] | (b[1] << 8);
    }
    if (a >= 0x1f800000 && a < 0x20000000) return prog[(a - 0x1f800000) >> 3] | (prog[((a - 0x1f800000) >> 3) + 1] << 8);
    // MK2 protection reads
    if ((a >= 0x01a190e0 && a < 0x01a19100) || (a >= 0x01a3d0c0 && a < 0x01a3d100)) return mk2_prot;
    if (a >= 0x01a191c0 && a < 0x01a191e0) return mk2_prot >> 1;
    if ((a >= 0x01d9d1e0 && a < 0x01d9d200) || (a >= 0x01def920 && a < 0x01def940)) return 2;
    return 0xffff;
}

void TUnit::write16(uint32_t a, uint16_t v)
{
    a &= ~15u;
    if (a < 0x00400000) { vram_w(a >> 4, v); return; }
    if (a >= 0xc0000000 && a < 0xc0000200) { if (cpu.pc_log && getenv("IOW")) fprintf(stderr, "IOW reg=%x v=%04x pc=%08x\n", (a - 0xc0000000) >> 4, v, cpu.ppc()); cpu.io_register_w((a - 0xc0000000) >> 4, v); return; }
    if (a >= 0x01000000 && a < 0x01400000) { if (cpu.pc_log && getenv("RAMW")) fprintf(stderr, "W %05x %04x pc=%08x\n", (a - 0x01000000) >> 4, v, cpu.ppc()); ram[(a - 0x01000000) >> 4] = v; return; }
    if (a >= 0x01400000 && a < 0x01420000) { cmos[(a - 0x01400000) >> 4] = v; return; }
    if (a >= 0x01800000 && a < 0x01880000) { uint32_t pi = (a - 0x01800000) >> 4; if (fills.nodim_any && fills.nodim_skip(palette.data(), pi, v)) return; if (palette[pi] != v) { pal_ch++; { uint16_t o = palette[pi]; pal_d += (v >> 10 & 31) + (v >> 5 & 31) + (v & 31) - (o >> 10 & 31) - (o >> 5 & 31) - (o & 31); } pal_bl[(pi >> 14) & 1] |= 1ull << ((pi >> 8) & 63); } palette[pi] = v; pal_game[pi] = v; return; }
    if (a >= 0x01a80000 && a < 0x01a80100) { dma_write((a - 0x01a80000) >> 4, v); return; }
    if ((a >= 0x01b00000 && a < 0x01b00020) || (a >= 0x01f00000 && a < 0x01f00020)) {
        control = v;
        gfxbank[0] = (control & 0x0080) ? 0x800000 : 0x000000;   // MK2 has a large ROM set
        videobank = (control >> 5) & 1;
        return;
    }
    if ((a >= 0x00f20c60 && a < 0x00f20c80) || (a >= 0x00f42820 && a < 0x00f42840)) { mk2_prot = v; return; }
    if (a >= 0x01d01020 && a < 0x01d01040) { if (snd_hook) snd_hook(snd_ctx, v); if (audio_on) { dcs_sync(); dcs.host_write(v); } return; }
    // watchdog, cmos enable: ignored
}

// ---------------- DMA ----------------
void TUnit::dma_write(int offset, uint16_t data)
{
    static const uint8_t register_map[2][16] = {
        { 0,1,2,3,4,5,6,7,8,9,10,11,16,17,14,15 },
        { 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15 } };
    int regbank = (dmareg[15] >> 5) & 1;
    int regnum = register_map[regbank][offset & 15];
    dmareg[regnum] = data;
    if (regnum == 1 && ENVON("DMAW") && frame >= 6853 && frame <= 6858) fprintf(stderr, "DMAW f=%u cmd=%04x x=%d y=%d w=%d h=%d off=%x\n", frame, data, dmareg[4], dmareg[5], dmareg[6], dmareg[7], dmareg[2] | (dmareg[3] << 16));
    if (regnum != 1) return;
    cpu.set_irq(0, 0);                 // clear INT1
    if (!(data & 0x8000)) return;
    dma_start();
}

// The sprite is drawn again as its own mirror image next to the edge the rule names. It is drawn into a scratch page first and only the pixels that nothing has drawn yet
// (VRAM 0 or the page-clear colour 0x3f) are copied over, so whatever the game puts there itself is never covered.
void TUnit::extend_sprite(const DmaState &s0, int bpp, int command, int zero, int nonz, bool scale)
{
    const bool xf = (command & 0x10) != 0;
    if (ext_vram.size() != 512 * 512) ext_vram.assign(512 * 512, 0);
    for (const Fills::SprExt &e : fills.sprext) {
        if (e.off != s0.offset || e.w != s0.width || e.h != s0.height) continue;
        // an unflipped sprite covers [x, x+w), a flipped one (x-w, x]; the copy is the mirror image about the edge the rule names
        DmaState s = s0;
        if (e.vert) {   // tiled column: the same sprite repeated one height above/below itself (the game stacks these pieces itself), kept inside the page it is drawn on
            s.ypos = (s0.ypos + e.vert * s0.height) & 0x1ff;
            for (int r = 0; r < s.height; r++) { int y = (s.ypos + (s.yflip ? -r : r)) & 0x1ff; memset(&ext_vram[(size_t)y * 512], 0, 512 * 2); }
            dma_draw(s, ext_vram.data(), bpp, xf, (command & 0x80) != 0, scale, zero, nonz);
            // the two display pages sit 256 rows apart (page A starts at row 505, page B at row 249, 254 visible rows each): only the page of the original sprite is touched
            const int base = (((s0.ypos - 505) & 511) < 254) ? 505 : 249;
            for (int r = 0; r < s.height; r++) {
                int y = (s.ypos + (s.yflip ? -r : r)) & 0x1ff;
                if (((y - base) & 511) >= 254) continue;
                uint16_t *dst = &vram[(size_t)y * 512], *src = &ext_vram[(size_t)y * 512];
                for (int xx = 0; xx < 512; xx++) { if (!src[xx]) continue; uint16_t v = dst[xx] & 0x7fff; if (v == 0 || v == 0x3f) dst[xx] = src[xx]; }
            }
            continue;
        }
        const int x = s0.xpos, w = s0.width;
        int nx;
        if (!xf) nx = e.left ? x - 1 + e.shift : x + 2 * w - 1 - e.shift;    // mirrored copy is drawn flipped
        else     nx = e.left ? x - 2 * w + 1 + e.shift : x + 1 - e.shift;    // mirrored copy is drawn unflipped
        s.xpos = nx & 0x3ff;
        for (int r = 0; r < s.height; r++) { int y = (s.ypos + (s.yflip ? -r : r)) & 0x1ff; memset(&ext_vram[(size_t)y * 512], 0, 512 * 2); }
        dma_draw(s, ext_vram.data(), bpp, !xf, (command & 0x80) != 0, scale, zero, nonz);
        for (int r = 0; r < s.height; r++) {
            int y = (s.ypos + (s.yflip ? -r : r)) & 0x1ff;
            uint16_t *dst = &vram[(size_t)y * 512], *src = &ext_vram[(size_t)y * 512];
            for (int xx = 0; xx < 512; xx++) { if (!src[xx]) continue; uint16_t v = dst[xx] & 0x7fff; if (v == 0 || v == 0x3f) dst[xx] = src[xx]; }
        }
    }
}

void TUnit::dma_start()
{
    dma_cnt++;
    if (fills.edges_have_spr) fills.note_dma(dmareg[2] | (dmareg[3] << 16));
    if (cpu.pc_log) cpu.pc_log->push_back(0xD0000000u);
    if (ENVON("DMATR")) fprintf(stderr, "DMA f=%u cmd=%04x x=%d y=%d w=%d h=%d off=%x pal=%04x\n", frame, dmareg[1], dmareg[4]&0x3ff, dmareg[5]&0x1ff, dmareg[6]&0x3ff, dmareg[7]&0x3ff, dmareg[2]|(dmareg[3]<<16), dmareg[8]&0x7f00);
    int command = dmareg[1];
    int bpp = (command >> 12) & 7;
    DmaState s;
    s.xpos = dmareg[4] & 0x3ff;
    s.ypos = dmareg[5] & 0x1ff;
    s.width = dmareg[6] & 0x3ff;
    s.height = dmareg[7] & 0x3ff;
    s.palette = dmareg[8] & 0x7f00;
    s.color = dmareg[9] & 0xff;
    s.yflip = (command & 0x20) >> 5;
    s.preskip = (command >> 8) & 3;
    s.postskip = (command >> 10) & 3;
    s.xstep = dmareg[10] ? dmareg[10] : 0x100;
    s.ystep = dmareg[11] ? dmareg[11] : 0x100;
    s.topclip = dmareg[12] & 0x1ff;
    s.botclip = dmareg[13] & 0x1ff;
    s.leftclip = dmareg[16] & 0x3ff;
    s.rightclip = dmareg[17] & 0x3ff;
    uint32_t off = dmareg[2] | ((uint32_t)dmareg[3] << 16);
    if ((command & 0x0f) == 0x0c) off = 0;
    if (off >= 0xf8000000u) off -= 0xf8000000u;
    int pixels = 0;
    if (off < 0x10000000u && (off >> 3) < gfx_->size()) {
        s.offset = off;
        // fetch the source bytes this sprite can touch into a contiguous buffer
        {
            int bpe = bpp ? bpp : 8;
            uint32_t rows = (dmareg[10] == 0 && dmareg[11] == 0) ? (uint32_t)s.height : (((uint32_t)s.height * (uint32_t)s.ystep) >> 8) + 2;
            uint64_t bits = (uint64_t)rows * ((uint64_t)s.width * bpe + 8) + 32;
            uint32_t start = off >> 3;
            uint64_t len = bits / 8 + 8;
            if (len > scratch.size() - 64) len = scratch.size() - 64;
            gfx_->read(start, scratch.data(), (uint32_t)len);
            memset(scratch.data() + len, 0, 64);
            s.gfxrom = scratch.data() - start;
        }
        if (command & 0x40) { s.startskip = dmareg[0] & 0xff; s.endskip = dmareg[0] >> 8; }
        else                { s.startskip = 0; s.endskip = dmareg[0]; }
        int zero = (command & 4) ? PIXEL_COLOR : ((command & 1) ? PIXEL_COPY : PIXEL_SKIP);
        int nonz = (command & 8) ? PIXEL_COLOR : ((command & 2) ? PIXEL_COPY : PIXEL_SKIP);
        if (log_offs) { seen_offs.push_back(off); seen_wh.push_back(s.width << 16 | s.height); }
        if (!skip_offs.empty() && skip_offs.count(off)) goto done_dma;
        // timer digits: 14x17 (or 10x17 for a 1/2) sprites of the digit strip in graphics ROM, drawn at the top centre
        if (hide_timer && s.height == 17 && (s.width == 14 || s.width == 10) && off >= 0x4126000 && off < 0x412b000 && s.xpos >= 225 && s.xpos <= 285) goto done_dma;
        if (!only_pals.empty() && !only_pals.count(s.palette >> 8)) goto done_dma;
        if (fighter_only && (int)(s.palette >> 8) != fighter_block && !(zero == PIXEL_COLOR && nonz == PIXEL_COLOR)) goto done_dma;
        if (!only_keys.empty() && !only_keys.count(Mods::key(off, s.width, s.height))) goto done_dma;
        if ((dbg_skip_pal>=0 && (int)(s.palette>>8)==dbg_skip_pal) || (dbg_skip_mode>=0 && (command&0xf)==dbg_skip_mode)) goto done_dma;
        s.shadow = shadow_alpha < 100 && (command & 0xf) == 8 && s.palette == 0 && s.color == 0x0f;
        bool scale = !(s.xstep == 0x100 && s.ystep == 0x100);
        // Life bars: the green fill stops one pixel short of the right end of the bar. P1 grows from x=78 (full = 161 wide), so only a full bar shows it;
        // P2 is anchored to the right (x + w == 432 whatever the health), so it shows at any health.
        if (command == 0xa00c && s.height == 10 && ((s.xpos == 78 && s.width == 161) || (s.width > 0 && s.width <= 161 && s.xpos + s.width == 432))) s.width += 1;
        // first piece of the "PRESS START TO KONTINUE" panels sliding in after a 2-player match (see FrontMenu::versus_inputs)
        if (off == 0x5c943c3 || off == 0x5c95803 || off == 0x5c92953 || off == 0x5c7d07e || off == 0x5c8eda2) cont_panel = true;
        if (off == 0x5b0bbc0 && s.width == 172 && s.height == 114) bp_seen = frame;   // the sea of clouds of the Battle Plan (drawn again every frame)
        if (ENVON("HPDBG") && command == 0xa00c && off == 0x2000000) fprintf(stderr, "HP f=%u x=%d w=%d h=%d cmd=%x\n", frame, s.xpos, s.width, s.height, command);
        // The "TM" mark of the MORTAL KOMBAT II logo sits in the last 13 columns of the logo's right half, which the fixed side crop would cut: it is redrawn smaller, further left
        const bool tm_fix = !scale && off == 0x4702e4b && s.width == 199 && s.height == 54 && !(command & 0x10);
        uint16_t tm_save[8][24];
        if (tm_fix) for (int r = 0; r < 8; r++) for (int c = 0; c < 24; c++) tm_save[r][c] = vram[(size_t)((s.ypos + r) & 0x1ff) * 512 + ((s.xpos + 182 + c) & 511)];
        dma_draw(s, vram.data(), bpp, (command & 0x10) != 0, (command & 0x80) != 0, scale, zero, nonz);
        if (tm_fix) {
            int bx0 = 99, bx1 = -1, by0 = 99, by1 = -1;
            for (int r = 0; r < 8; r++) for (int c = 0; c < 24; c++)
                if (vram[(size_t)((s.ypos + r) & 0x1ff) * 512 + ((s.xpos + 182 + c) & 511)] != tm_save[r][c]) { bx0 = std::min(bx0, c); bx1 = std::max(bx1, c); by0 = std::min(by0, r); by1 = std::max(by1, r); }
            if (bx1 >= bx0 && by1 >= by0 && (bx1 - bx0) < 20) {
                const int bw = bx1 - bx0 + 1, bh = by1 - by0 + 1, nw = std::max(1, std::min(7, (bw * 3 + 4) / 5)), nh = std::max(1, (bh * 3 + 4) / 5);
                uint16_t cur[8][24]; for (int r = 0; r < 8; r++) for (int c = 0; c < 24; c++) cur[r][c] = vram[(size_t)((s.ypos + r) & 0x1ff) * 512 + ((s.xpos + 182 + c) & 511)];
                for (int r = 0; r < 8; r++) for (int c = 0; c < 24; c++) vram[(size_t)((s.ypos + r) & 0x1ff) * 512 + ((s.xpos + 182 + c) & 511)] = tm_save[r][c];   // erase the big mark
                const int dx0 = s.xpos + 189 - nw + 1;   // the small mark ends at screen column 387 (VRAM 443 in this scene): the last column that survives the fixed side crop
                for (int j = 0; j < nh; j++) for (int i = 0; i < nw; i++) {
                    int sx0 = i * bw / nw, sx1 = std::max(sx0 + 1, (i + 1) * bw / nw), sy0 = j * bh / nh, sy1 = std::max(sy0 + 1, (j + 1) * bh / nh);
                    for (int yy = sy0; yy < sy1; yy++) { bool put = false;
                        for (int xx = sx0; xx < sx1; xx++) {
                            int r = by0 + yy, c = bx0 + xx;
                            if (cur[r][c] != tm_save[r][c]) { vram[(size_t)((s.ypos + by0 + j) & 0x1ff) * 512 + ((dx0 + i) & 511)] = cur[r][c]; put = true; break; }
                        }
                        if (put) break; }
                }
            }
        }
        if (!scale && !fills.sprext.empty() && fills.has_sprext(off, s.width, s.height)) extend_sprite(s, bpp, command, zero, nonz, scale);
        {   // pixels this DMA put into the page that is on screen right now ("drawing on the visible page" = transition garbage)
            int y0 = (s.ypos - disp_row0) & 0x1ff, h = s.height;
            if (y0 < H + 0) { int vis = (y0 + h > H) ? H - y0 : h; if (vis > 0) tear_acc += vis * (s.width < 400 ? s.width : 400); }
            else if (y0 + h > 512) tear_acc += (y0 + h - 512) * (s.width < 400 ? s.width : 400);
        }
        if (!mods.empty()) { const ModSprite *m = mods.find(off, s.width, s.height); if (m) draw_mod(*m, s, command); }
        if (!export_dir.empty()) export_sprite(s, bpp, command, off);
        if (!scale) pixels = s.width * s.height;
        else pixels = ((s.width << 8) / s.xstep) * ((s.height << 8) / s.ystep);
        if (trace_dma)
            fprintf(stderr, "DMA cmd=%04X off=%08X pos=(%d,%d) wh=(%d,%d) pal=%04X col=%02X\n", command, off, s.xpos, s.ypos, s.width, s.height, s.palette, s.color);
    }
    done_dma:
    dma_count++;
    // completion: 41 ns per pixel at 6.25 MHz (160 ns / cycle)
    dma_end_cycle = cpu.now_cycles() + (long long)pixels * 41 / 160 + 1;
    cpu.yield();   // let run_cycles() re-slice so completion is seen at the right cycle
}

// ---------------- timing / video ----------------
void TUnit::dcs_sync()
{
    long long t = cpu.now_cycles();
    if (t > dcs_synced_) { dcs.advance_host_cycles((int)(t - dcs_synced_)); dcs_synced_ = t; }
}

void TUnit::ui_sound(int id)
{
    // command pairs captured from the character select screen: cursor move (02,0c), selection of player 1 (02,12); back / exit / not available = selection of
    // player 2 (02,15), the same sound but lower
    static const uint16_t cmd[3][2] = {{0xff02, 0xff0c}, {0xff02, 0xff12}, {0xff02, 0xff15}};
    if (id < 0 || id > 2) return;
    for (int k = 0; k < 2; k++) {
        if (snd_hook) snd_hook(snd_ctx, cmd[id][k]);
        if (audio_on) { dcs.host_write(cmd[id][k]); dcs.advance_host_cycles(2000); }
    }
}
// The credit line of the game ("FREE  PLAY", a 12-byte slot in the program ROM image): style 0 = original, 1 = blank, 2 = "PRESS START".
void TUnit::set_credit_text(int style)
{
    static const size_t OFF = 0x4a23e;
    if (prog.size() < OFF + 12 || style == credit_style) return;
    const char *txt = style == 1 ? "          " : style == 2 ? "PRESS START" : "FREE  PLAY";
    for (int i = 0; i < 12; i++) prog[OFF + i] = i < (int)strlen(txt) ? (uint8_t)txt[i] : 0;
    credit_style = style;
}
// Victims of the fatalities keep the colours they were wearing: player 1's, the alternative ones or those of COLOR EDIT (death_custom). See deathmap.h.
// The palettes are found in the program ROM through the game's own tables: by fighter id, living (normal / alternative) and death (normal, alternative) ones.
const uint16_t *TUnit::rom_pal(uint32_t table, int n)
{
    if (prog.size() < table + 4u * n + 4) return nullptr;
    uint32_t p = 0; for (int i = 3; i >= 0; i--) p = p << 8 | prog[table + 4 * n + i];
    if (p < 0xff800000u) return nullptr;
    p = (p - 0xff800000u) / 8; if (p + 130 > prog.size() || (p & 1)) return nullptr;
    return (const uint16_t *)&prog[p] + 1;                                     // after the count: entries 0-63, little endian like every host of this program
}
void TUnit::death_colors()
{
    const int mode = ram[0x601f]; const int h[2] = {(int16_t)ram[0x5e50], (int16_t)ram[0x5e44]}, id[2] = {ram[0x6028], ram[0x60e5]};
    if (mode != 1 && mode != 2) { death_slot[0] = 0; death_slot[1] = id[0] == id[1]; death_on = false; return; }
    if (h[0] > 0 && h[1] > 0) {                                                // alive: which of its two palettes is each one wearing
        death_on = false;
        if (frame % 16) return;
        int taken = -1;
        for (int p = 0; p < 2; p++) {
            if (id[p] > 11) continue;
            const uint16_t *a = rom_pal(0x20f22, id[p]), *b = rom_pal(0x20f66, id[p]); if (!a || !b) return;
            for (int k = 2; k < 0x19; k++) {
                if (k == taken) continue;
                const uint16_t *g = &pal_game[(size_t)k * 256];
                const bool ia = !memcmp(g + 1, a + 1, 126), ib = !memcmp(g + 1, b + 1, 126);
                if (ia || ib) { death_slot[p] = ib; if (id[0] == id[1]) taken = k; break; }
            }
        }
        return;
    }
    const int v = h[0] <= 0 ? 0 : 1; if (h[0] <= 0 && h[1] <= 0) return;       // the loser
    // {palette of the ROM, set of DEATH_MAP, palette of that set the map was made for, player it belongs to}
    static const uint32_t BABY[12] = {0x639a6, 0x6393a, 0, 0, 0x63994, 0x63982, 0x63916, 0x63928, 0, 0, 0, 0};   // the others have no coloured clothes or use the living palette
    const int lf = id[v], wf = id[1 - v]; if (lf > 11 || wf > 11) return;
    struct Cand { const uint16_t *pal; int set; const uint16_t *ref; int p; };
    const uint16_t *d0 = rom_pal(0x21920, 2 * lf), *d2 = rom_pal(0x3d948, lf), *d3 = rom_pal(0x3d986, lf), *bb = BABY[lf] ? rom_pal(BABY[lf], 0) : nullptr;
    const uint16_t *kd = wf == 7 ? rom_pal(0x6461c, 0) : nullptr;              // Raiden's friendship: Kidd Thunder dresses like his Raiden, the winner
    const Cand cand[6] = {{d0, 0, d0, v}, {rom_pal(0x21920, 2 * lf + 1), 0, d0, v}, {d2, 1, d2, v}, {d3, 2, d3, v}, {bb, 3, bb, v}, {kd, 4, kd, 1 - v}};
    for (int k = 2; k < 0x19; k++) {
        const uint16_t *g = &pal_game[(size_t)k * 256]; const Cand *c0 = nullptr;
        for (const Cand &q : cand) if (q.pal && !memcmp(g + 1, q.pal + 1, 80)) { c0 = &q; break; }
        if (!c0) continue;
        const int t = c0->set, f = id[c0->p]; const uint16_t *cu = death_custom[c0->p], *live = rom_pal(death_slot[c0->p] ? 0x20f66 : 0x20f22, f); if (!live) return;
        uint16_t *o = &palette[(size_t)k * 256];
        const uint16_t *lp1 = rom_pal(0x20f22, f), *dt = c0->ref; if (!lp1 || !dt) return;
        auto lum = [](uint16_t c) { return .3f * (c >> 10 & 31) + .59f * (c >> 5 & 31) + .11f * (c & 31); };
        for (int i = 1; i < 64; i++) {
            const DeathEntry &m = DEATH_MAP[t][f][i];
            if (m.kind == 1) {      // average of the living clothes around the same brightness: a smooth ramp, and black stays black
                const float l = lum(dt[i]) * DEATH_GAIN[t][f] / 16; float near = 99, w = 0, wl = 0, c[3] = {0, 0, 0};
                for (int j = 1; j < 64; j++) if (LIVE_CLOTHES[f] >> j & 1) near = std::min(near, std::fabs(lum(lp1[j]) - l));
                for (int j = 1; j < 64; j++) if (LIVE_CLOTHES[f] >> j & 1) {
                    const float e = (std::fabs(lum(lp1[j]) - l) - near) / 1.2f, q = std::exp(-e * e); const uint16_t v2 = cu && cu[j] ? cu[j] : live[j];
                    w += q; wl += q * lum(lp1[j]); for (int z = 0; z < 3; z++) c[z] += q * (v2 >> (10 - 5 * z) & 31);
                }
                const float r = w > 0 ? std::min(1.15f, wl > .01f ? l / (wl / w) : 1.f) / w : 0; uint16_t v2 = 0;
                for (int z = 0; z < 3; z++) v2 = (uint16_t)(v2 << 5 | std::min(31, (int)(c[z] * r + .5f)));
                o[i] = v2;
            } else o[i] = m.kind == 2 && cu && cu[m.a] ? cu[m.a] & 0x7fff : g[i];
        }
        death_on = true;
    }
}
// Character select: the portrait of a chosen fighter is darkened by taking 11 from red and 10 from green and leaving blue as it is. The dark greens of Reptile's shoulders
// come out as a grey hole (0,11,1 -> 0,1,1) next to greens that survive. Those entries keep a third of their green. The darkened copy is recognised because every
// entry follows that rule; it is compared with the portrait's palette in the ROM and looked for in every block, because once both players have chosen the game may
// reuse the block of the normal portrait and puts the copy wherever it finds room.
void TUnit::reptile_portrait()
{
    static const size_t ROM = 0x5dab4;                                           // entries 1-125 of the palette
    const int mode = ram[0x601f]; int found[2] = {-1, -1}, nf = 0;
    if (prog.size() < ROM + 260) return;
    const uint16_t *n = (const uint16_t *)&prog[ROM] - 1;
    if (n[1] != 0x0081 || n[2] != 0x0101 || n[3] != 0x01a2) return;
    if (mode == 3 || mode == 4) for (int b = 0; b < 128 && nf < 2; b++) {
        const uint16_t *g = &pal_game[(size_t)b * 256]; int bad = 0;
        for (int i = 1; i < 126 && bad <= 6; i++) {
            const int R = n[i] >> 10 & 31, G = n[i] >> 5 & 31, B = n[i] & 31;
            if ((g[i] & 0x7fff) != (std::max(0, R - 11) << 10 | std::max(0, G - 10) << 5 | B)) bad++;
        }
        if (bad <= 6) found[nf++] = b;
    }
    for (int k = 0; k < 2; k++) {
        const int old = rep_blk[k]; uint16_t *put = rep_put[k];
        if (old >= 0 && old != found[k]) for (int i = 1; i < 126; i++) if (put[i]) { uint16_t &o = palette[(size_t)old * 256 + i]; if (o == (put[i] & 0x7fff)) o = pal_game[(size_t)old * 256 + i]; put[i] = 0; }
    }
    for (int k = 0; k < 2; k++) {
        rep_blk[k] = found[k]; if (found[k] < 0) continue;
        for (int i = 1; i < 126; i++) {
            const int R = n[i] >> 10 & 31, G = n[i] >> 5 & 31, B = n[i] & 31; rep_put[k][i] = 0;
            if (G < 4 || G < 2 * R || G < 3 * B || G > 16) continue;            // the dark greens only
            const uint16_t v = (uint16_t)(std::max(G - 10, (G + 1) / 3) << 5 | std::min(B, 1)); rep_put[k][i] = v | 0x8000; palette[(size_t)found[k] * 256 + i] = v;
        }
    }
}
// Sky pieces of The Tower, The Pit II and Kahn's Arena (the blocks of fills/nodim.txt): once a fighter has lost, every entry that the game darkens is shown with
// the colour it had during the fight, so the sky is exactly the same before and during a fatality. (nodim_frame_end alone works step by step and lets the
// darkest entries go, which raises the contrast of the clouds.) When the life bars fade too it is a normal fade out: nothing is kept.
void TUnit::keep_sky()
{
    auto L = [](uint16_t v) { return (int)(v >> 10 & 31) + (int)(v >> 5 & 31) + (int)(v & 31); };
    const int h1 = (int16_t)ram[0x5e50], h2 = (int16_t)ram[0x5e44], stage = ram[0x61ac];
    const bool fight = ram[0x601f] == 1 && (h1 > 0 || h2 > 0) && (stage == 3 || stage == 6 || stage == 8);
    int hud = 0; for (int i = 0x100; i < 0x200; i++) hud += L(pal_game[i]);
    for (auto &d : fills.nodim) {
        const uint16_t *g = &pal_game[(size_t)d.block * 256];
        if (!fight) { d.ref.clear(); continue; }
        if (h1 > 0 && h2 > 0) {
            bool sig = !d.sig.empty(); for (auto &q : d.sig) if (g[q.first & 255] != q.second) sig = false;
            if (sig) { d.ref.assign(g, g + 256); d.hud = hud; }
            continue;
        }
        if (d.ref.empty() || hud * 100 < d.hud * 97) continue;
        for (int i = 0; i < 256; i++) if (L(g[i]) < L(d.ref[i])) palette[(size_t)d.block * 256 + i] = d.ref[i];
    }
}
// Flat background colour (palette entry 3f: the sky between the clouds of The Tower, The Pit II, Kahn's Arena...). When a fatality darkens the scene the game
// takes the artwork down to about 30% but this entry only to 50-68%, and the holes between the pieces show. In The Tower, The Pit II and Kahn's Arena it is
// kept as it was, like the sky pieces around it (fills/nodim.txt); in The Dead Pool it is darkened as much as the rest of the stage.
void TUnit::flat_sky()
{
    auto L = [](uint16_t v) { return (int)(v >> 10 & 31) + (int)(v >> 5 & 31) + (int)(v & 31); };
    const uint16_t g = pal_game[0x3f]; palette[0x3f] = g;
    const int h1 = ram[0x5e50], h2 = ram[0x5e44];
    const int stage = ram[0x61ac];                                 // 0 The Dead Pool, 3 The Tower, 6 The Pit II, 8 Kahn's Arena; the others stay as in the arcade
    if (ram[0x601f] != 1 || (h1 == 0 && h2 == 0) || (stage != 0 && stage != 3 && stage != 6 && stage != 8)) { sky_ref = 0; sky_n = 0; return; }          // no fight on screen
    long s = 0; for (int i = 0x1900; i < 0x2200; i++) s += L(pal_game[i]);
    if (g != sky_last || s * 100 < sky_win * 96 || s * 100 > sky_win * 104) { sky_last = g; sky_win = s; sky_n = 0; }
    else if (++sky_n >= 60 && h1 > 0 && h2 > 0 && h1 <= 161 && h2 <= 161 && (sky_ref == 0 || s * 10 >= sky_sum * 9)) {   // the lighting of the fight
        sky_ref = g; sky_sum = s; sky_twin = 0;
        for (int i = 0x1900; i < 0x2200 && !sky_twin; i++) if (pal_game[i] == g) sky_twin = i;   // the same colour inside the artwork, if there is one
    }
    if (!sky_ref || sky_sum <= 0 || g == sky_ref || L(g) * 100 < L(sky_ref) * 40) return;
    for (int sh = 0; sh <= 10; sh += 5) if ((g >> sh & 31) > (sky_ref >> sh & 31)) return;    // not a darker version of it (white flash, another scene)
    bool held = false;
    for (auto &d : fills.nodim) {
        bool on = !d.sig.empty(); for (auto &q : d.sig) if (palette[d.block * 256 + q.first] != q.second) on = false;   // its clouds are on screen with their full colours
        if (on) held = true;
    }
    if (held) { palette[0x3f] = sky_ref; return; }
    if (stage != 0) return;
    if (sky_twin) { palette[0x3f] = pal_game[sky_twin]; return; }
    if (s * 100 >= sky_sum * 97) return;
    uint16_t o = 0; for (int sh = 0; sh <= 10; sh += 5) o |= (uint16_t)(((sky_ref >> sh & 31) * s + sky_sum * 35 / 100) / sky_sum) << sh;   // rounded a little down, like the game does
    palette[0x3f] = o;
}
// Battle Plan: what the game does not draw shows one flat colour. Over the horizon that is right (it is the body of the black clouds), but the valley under
// it ends in another dark tone, so the picture was cut in a straight line at the bottom. Under the horizon the flat colour is the dark tone the
// artwork itself has along the edges of the valley (palette entry 1b:32, so it follows the fades); nothing the game draws is touched.
void TUnit::battle_plan_ground(uint32_t *out) const
{
    if (bp_seen == ~0u || frame - bp_seen > 2) return;
    const uint16_t c = palette[0x1b32]; const int r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31;
    const uint32_t v = 0xff000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2);
    for (int i = 140 * W; i < W * H; i++) { const uint16_t p = fb[i] & 0x7fff; if (p == 0 || p == 0x3f) out[i] = v; }   // rows 120-174 have no gaps: 140 is inside the horizon
}
void TUnit::ui_cmd(int a, int b)
{
    const uint16_t v[2] = {(uint16_t)(0xff00 | (a & 255)), (uint16_t)(0xff00 | (b & 255))};
    for (int k = 0; k < 2; k++) {
        if (snd_hook) snd_hook(snd_ctx, v[k]);
        if (audio_on) { dcs.host_write(v[k]); dcs.advance_host_cycles(3000); }
    }
}
void TUnit::ui_music(int id)
{
    for (int k = 0; k < 2; k++) {
        uint16_t v = (uint16_t)(0xff00 | (k ? id : 0));
        if (snd_hook) snd_hook(snd_ctx, v);
        if (audio_on) { dcs.host_write(v); dcs.advance_host_cycles(3000); }
    }
}
void TUnit::ui_tick()
{
    if (!audio_on) return;
    dcs.advance_host_cycles(114243);
}

void TUnit::run_cycles(int n)
{
    // run in small slices so that DMA completion lands at the right time
    while (n > 0) {
        int slice = n;
        if (dma_end_cycle >= 0) {
            long long left = dma_end_cycle - cpu.total_cycles();
            if (left <= 0) {
                dmareg[1] &= ~0x8000;
                if (cpu.pc_log) cpu.pc_log->push_back(0xC2000000u);
                cpu.set_irq(0, 1);
                dma_end_cycle = -1;
                continue;
            }
            if (left < slice) slice = (int)left;
        }
        long long before = cpu.total_cycles();
        cpu.run(slice);
        if (audio_on) dcs_sync();
        long long used = cpu.total_cycles() - before;   // may be shorter (DMA yield) or slightly longer than requested
        n -= (int)(used > 0 ? used : 1);
    }
}

void TUnit::scanline_out(int vcount)
{
    int veblnk = cpu.ioreg(REG_VEBLNK), vsblnk = cpu.ioreg(REG_VSBLNK);
    if (vcount < veblnk || vcount >= vsblnk) return;
    uint16_t dpyadr = cpu.ioreg(REG_DPYADR);
    if (!(cpu.ioreg(REG_DPYCTL) & 0x0400)) dpyadr ^= 0xfffc;
    uint32_t rowaddr = dpyadr >> 4;
    uint32_t coladdr = ((dpyadr & 0x007c) << 4) | (cpu.ioreg(REG_DPYTAP) & 0x3fff);
    const uint16_t *src = &vram[(rowaddr << 9) & 0x3fe00];
    int y = vcount - 20;
    if (y < 0 || y >= H) return;
    if (y == 0) disp_row0 = rowaddr & 0x1ff;
    int heblnk = cpu.ioreg(REG_HEBLNK) * 2, hsblnk = cpu.ioreg(REG_HSBLNK) * 2;
    coladdr <<= 1;
    const int K = mods.max_k;
    if (!K) {   // fast path (no mods): straight copy of the visible pixels
        int n = hsblnk - heblnk; if (n > W) n = W;
        uint16_t *fo = &fb[y * W]; auto *so = &sfb[y * W];
        uint32_t c0 = coladdr;
        for (int px = 0; px < n; px++) { uint16_t raw = src[(c0 + px) & 0x1ff]; fo[px] = raw & 0x7fff; so[px] = raw >> 15; }
        return;
    }
    const uint32_t rowbase = (rowaddr << 9) & 0x3fe00;
    for (int x = heblnk; x < hsblnk; x++) {
        int px = x - heblnk;   // first visible pixel is column HEBLNK
        uint32_t ci = coladdr++ & 0x1ff;
        uint16_t raw = src[ci];
        if (px >= 0 && px < W) { fb[y * W + px] = raw & 0x7fff; sfb[y * W + px] = raw >> 15; }
        if (K && px >= 0 && px < W) {
            bool own = ownv[rowbase + ci] == raw;
            for (int ky = 0; ky < K; ky++) {
                uint32_t *dst = &ofb[((size_t)(y * K + ky)) * W * K + (size_t)px * K];
                const uint32_t *srcp = &ovl[((size_t)((rowbase >> 9) * K + ky)) * 512 * K + (size_t)ci * K];
                for (int kx = 0; kx < K; kx++) dst[kx] = own ? srcp[kx] : 0;
            }
        }
    }
}

// CMOS layout (verified with the Test Menu): word 2107 low byte = Computer Difficulty (1..5), word 2217 low byte = checksum of the adjustments block (sum is constant)
int TUnit::get_difficulty() const { return cmos.size() > 2217 ? std::min(5, std::max(1, (int)(cmos[2107] & 0xff))) : 3; }
void TUnit::set_difficulty(int level)
{
    if (cmos.size() <= 2217) return;
    level = std::min(5, std::max(1, level));
    int old = cmos[2107] & 0xff; if (old == level) return;
    cmos[2107] = (cmos[2107] & 0xff00) | level;
    cmos[2217] = (cmos[2217] & 0xff00) | ((cmos[2217] + old - level) & 0xff);
}

void TUnit::run_frame()
{
    shown_pal = palette; game_pal = pal_game;       // colours of the picture that is on screen now (with Color Edit and everything else), and as the game wrote them
    const int VTOTAL = 289;
    const int cycles_per_frame = 114243;
    for (int line = 0; line < VTOTAL; line++) {
        cpu.set_vcount(line);
        if ((cpu.ioreg(REG_DPYCTL) & 0x8000) && line == cpu.ioreg(REG_DPYINT)) cpu.raise_internal(TMS34010_DI);
        // DPYADR update at start of vblank / increment in visible area (as MAME's scanline_callback)
        int vsblnk = cpu.ioreg(REG_VSBLNK), veblnk = cpu.ioreg(REG_VEBLNK);
        if (line == vsblnk) cpu.load_dpyadr();
        scanline_out(line);
        if (line >= veblnk && line < vsblnk) cpu.step_dpyadr();
        cycle_frac += cycles_per_frame;
        int n = cycle_frac / VTOTAL; cycle_frac -= n * VTOTAL;
        run_cycles(n);
    }
    tear_last = tear_acc; tear_acc = 0;
    if (fills.nodim_any) pal_d += (int)fills.nodim_frame_end(palette.data());
    keep_sky();
    flat_sky();
    death_colors();
    reptile_portrait();
    {   // screen-change detection (see junk_active)
        auto pop64 = [](unsigned long long v) { int c = 0; while (v) { v &= v - 1; c++; } return c; };
        int nb = pop64(pal_bl[0]) + pop64(pal_bl[1]);
        if (ENVON("JUNK_DEBUG2") && pal_ch >= 150) fprintf(stderr, "EV %u n=%u nb=%d d=%d lum=%ld\n", frame, pal_ch, nb, pal_d, last_lum / 600);
        if (evlog && pal_ch >= 100) { fprintf(evlog, "frame=%u n=%u blocks=%d d=%d lum=%ld hold=%d active=%d\n", frame, pal_ch, nb, pal_d, last_lum / 600, junk_hold, (int)junk_active); fflush(evlog); }
        { uint32_t h = 2166136261u; for (int k = 0; k < W * H; k += 5) { h ^= fb[k]; h *= 16777619u; } cur_fbh = h; }
        {   // white flash of the page-clear colour on stages listed in fills/whitefx.txt: cover the whole frame in white until the next scene's palette is in
            uint16_t c63 = palette[0x3f];
            bool white = (c63 >> 10 & 31) >= 28 && (c63 >> 5 & 31) >= 28 && (c63 & 31) >= 28;
            ring[ring_n % 120] = FrRec{frame, pal_ch, dma_cnt, nb, pal_d, pal_bl[0], pal_bl[1], cur_fbh}; ring_n++; dma_cnt = 0;
            if (evlog && white && c63 != wfx_last63 && !wfx_active) {   // timeline of the frames before the flash (what changed, how many sprites drawn)
                fprintf(evlog, "PRE-FLASH timeline (last 40 frames): frame pal_entries blocks d dmas bl0 bl1 fbhash\n");
                for (int k = 40; k >= 1; k--) { if (ring_n - k < 0) continue; const FrRec &r = ring[(ring_n - k) % 120]; fprintf(evlog, "  %u n=%u nb=%d d=%d dma=%u bl=%llx:%llx fb=%08x\n", r.frame, r.pal_ch, r.nb, r.d, r.dmas, (unsigned long long)r.bl1, (unsigned long long)r.bl0, r.fbh); }
                fflush(evlog);
            }
            if (evlog && c63 != wfx_last63) { fprintf(evlog, "FLASH frame=%u pal[3f]=%04x active=%d\n", frame, c63, (int)wfx_active); fflush(evlog); }
            wfx_last63 = c63;
            if (!wfx_active) {
                if (white && fills.whitefx_match(palette.data())) { wfx_active = true; wfx_timer = 0; wfx_ended = false; wfx_after = 0; }
            } else {
                wfx_timer++;
                if (!white) wfx_ended = true;
                if (wfx_ended && pal_ch >= 100) wfx_after = 4;                 // new scene palette arrived: four more frames for its picture to be drawn
                else if (wfx_after > 0 && --wfx_after == 0) wfx_active = false;
                if (wfx_timer > 90) wfx_active = false;
            }
        }
        if (junk_hold > 0) junk_hold--;
        if (junk_wait > 0) junk_wait = (cur_fbh != last_fbh) ? 0 : junk_wait - 1;   // keep hiding until the picture itself changes (max 3 frames)
        // One fighter down and the other standing: the scene does not change, but when Raiden's lightning (win pose) goes out the whole stage gets its light back in
        // one frame. That is not a new screen: the two rules for "old picture with a new palette" must not black it out.
        const bool beaten = ram[0x601f] == 1 && ((int16_t)ram[0x5e50] > 0) != ((int16_t)ram[0x5e44] > 0);
        // a mid-size palette swap with a big colour jump while the picture itself has not changed = old picture shown with the new palette
        // ... but only when it reaches the picture: the select screen loads the palettes of the two big portraits behind the scenes (252 colours each, 16 frames
        // apart) without touching anything that is on screen, and hiding that gave two black blinks before the versus screen.
        long seen = 0;
        if (pal_ch >= 150) for (int k = 0; k < W * H; k++) { const int c = fb[k] & 0x7fff; seen += pal_game[c] != game_pal[c]; }
        if (ENVON("JUNK_DEBUG") && pal_ch >= 150) fprintf(stderr, "SEEN %u n=%u px=%ld\n", frame, pal_ch, seen);
        if (seen > 0 && !beaten && pal_ch >= 150 && pal_ch < 1000 && nb <= 6 && ((pal_d > 0 && (long)pal_d / (long)pal_ch >= 15) || prev_pal_ch < 50) && last_lum >= 8 * 600 && cur_fbh == last_fbh && !junk_active) {
            junk_wait = 3; hold_pal = shown_pal;
            if (ENVON("JUNK_DEBUG")) fprintf(stderr, "JHOLD2 %u n=%u nb=%d d=%d lum=%ld\n", frame, pal_ch, nb, pal_d, last_lum / 600);
        }
        // palette of the next scene loaded while the screen is dark and VRAM still holds the previous (stale) picture
        if (pal_ch >= 300 && pal_ch < 1000 && nb >= 6 && pal_d > 0 && last_lum < 3 * 600 && !junk_active) {
            if (junk_hold < 4) junk_hold = 4;
            if (ENVON("JUNK_DEBUG")) fprintf(stderr, "JHOLD4 %u n=%u nb=%d d=%d lum=%ld\n", frame, pal_ch, nb, pal_d, last_lum / 600);
        }
        if (!beaten && pal_ch >= 150 && pal_ch < 1000 && nb > 6 && nb <= 12 && pal_d > 0 && prev_pal_ch < 50 && last_lum >= 8 * 600 && !junk_active) {   // wider palette load while the old picture is still up (dragon logo)
            junk_hold = 3;
            if (ENVON("JUNK_DEBUG")) fprintf(stderr, "JHOLD3 %u n=%u nb=%d d=%d lum=%ld\n", frame, pal_ch, nb, pal_d, last_lum / 600);
        }
        if (pal_ch >= 1000 && nb >= 15 && pal_d > 0 && last_lum >= 600 * 3 && !junk_active) {   // whole palette reloaded while the old picture is still up
            junk_hold = 3;
            if (ENVON("JUNK_DEBUG")) fprintf(stderr, "JHOLD %u n=%u lum=%ld\n", frame, pal_ch, last_lum / 600);
        }
        if (!junk_active) {
            if (pal_ch >= 300 && nb >= 8 && pal_d < 0) { junk_armed = true; junk_quiet = 0; }      // global fade-out running
            else if (junk_armed) {
                junk_quiet = pal_ch < 50 ? junk_quiet + 1 : 0;
                bool dark = false;
                if (junk_quiet >= 2) {   // only once the picture really is black (fade finished)
                    long sum = 0; for (int k = 0; k < 600; k++) { uint16_t c = palette[fb[(k * 167) % (W * H)] & 0x7fff]; sum += (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); }
                    dark = sum < 600 * 3;
                }
                if (junk_quiet >= 2 && dark) { junk_active = true; junk_armed = false; junk_timer = 0; }      // screen is black now: hide until the new one is loaded
            }
        } else {
            junk_timer++;
            if ((pal_ch >= 8 && pal_d > 0) || junk_timer > 120) {   // bulk palette load of the new screen
                junk_active = false;
                // a big load (e.g. battle plan -> fight) arrives before the new picture is drawn: keep hiding while it is built (3 frames)
                if (pal_ch >= 300 && pal_d > 0 && junk_hold < 3) junk_hold = 3;
            }
        }
        if (ENVON("JUNK_DEBUG") && pal_ch >= 50) fprintf(stderr, "PALD %u n=%u nb=%d d=%d\n", frame, pal_ch, nb, pal_d);
        { long sum = 0; for (int k = 0; k < 600; k++) { uint16_t c = palette[fb[(k * 167) % (W * H)] & 0x7fff]; sum += (c >> 10 & 31) + (c >> 5 & 31) + (c & 31); } last_lum = sum; }
        last_fbh = cur_fbh;
        prev_pal_ch = pal_ch; pal_ch = 0; pal_d = 0; pal_bl[0] = pal_bl[1] = 0;
    }
    frame++;
}

void TUnit::render_indices(uint16_t *out) { memcpy(out, fb.data(), W * H * sizeof(uint16_t)); }
void TUnit::render(uint16_t *out)
{
    const int a = shadow_alpha < 0 ? 0 : shadow_alpha;
    const uint16_t sc = palette[0x0f];
    for (int i = 0; i < W * H; i++) {
        uint16_t c = palette[fb[i] & 0x7fff];
        if (sfb[i] && a < 100) {
            int r = (c >> 10 & 31) + (((sc >> 10 & 31) - (c >> 10 & 31)) * a) / 100;
            int g = (c >> 5 & 31) + (((sc >> 5 & 31) - (c >> 5 & 31)) * a) / 100;
            int b = (c & 31) + (((sc & 31) - (c & 31)) * a) / 100;
            c = (uint16_t)(r << 10 | g << 5 | b);
        }
        out[i] = c;
    }
}

bool TUnit::load_cmos(const std::string &path)
{
    std::vector<uint8_t> d;
    if (!slurp(path, d) || d.size() != cmos.size() * 2) return false;
    for (size_t i = 0; i < cmos.size(); i++) cmos[i] = d[2 * i] | (d[2 * i + 1] << 8);
    return true;
}
bool TUnit::save_cmos(const std::string &path) const
{
    std::vector<uint8_t> d(cmos.size() * 2);
    for (size_t i = 0; i < cmos.size(); i++) { d[2 * i] = cmos[i] & 0xff; d[2 * i + 1] = cmos[i] >> 8; }
    return Options::write_safe(path, d.data(), d.size());
}

// ---------------- sprite mods / export ----------------
void TUnit::mods_changed()
{
    const int K = mods.max_k;
    if (!K) { ovl.clear(); ofb.clear(); ownv.clear(); ovl.shrink_to_fit(); ofb.shrink_to_fit(); return; }
    ovl.assign((size_t)512 * K * 1024 * K, 0);
    ofb.assign((size_t)W * K * H * K, 0);
    ownv.assign(vram.size(), 0xffff);
}

void TUnit::draw_mod(const ModSprite &m, const DmaState &s, int command)
{
    const int K = mods.max_k;
    if (!K || ovl.empty()) return;
    const bool xf = (command & 0x10) != 0, yf = s.yflip != 0;
    const int cols = (int)(((int64_t)s.width << 8) / s.xstep), rows = (int)(((int64_t)s.height << 8) / s.ystep);
    for (int n = 0; n < cols; n++) {
        int i = (int)(((int64_t)n * s.xstep) >> 8);
        if (i >= s.width - s.endskip || i < s.startskip) continue;
        int x = (xf ? s.xpos - n : s.xpos + n) & 0x3ff;
        if (x < s.leftclip || x > s.rightclip || x >= 512) continue;
        for (int r = 0; r < rows; r++) {
            int j = (int)(((int64_t)r * s.ystep) >> 8);
            if (j >= s.height) continue;
            int y = (yf ? s.ypos - r : s.ypos + r) & 0x1ff;
            if (y < s.topclip || y > s.botclip) continue;
            bool any = false;
            for (int ky = 0; ky < K; ky++) {
                uint32_t *dst = &ovl[((size_t)(y * K + ky)) * 512 * K + (size_t)x * K];
                int sy = j * m.k + ky * m.k / K;
                for (int kx = 0; kx < K; kx++) {
                    int sx = i * m.k + kx * m.k / K;
                    uint32_t c = m.img.px[(size_t)sy * m.img.w + sx];
                    if (c >> 24) { dst[kx] = c; any = true; }
                    else dst[kx] = 0;
                }
            }
            if (any) ownv[(size_t)y * 512 + x] = vram[(size_t)y * 512 + x];
        }
    }
}

void TUnit::export_sprite(const DmaState &s, int bpp, int command, uint32_t off)
{
    if ((int)frame < export_from_frame) return;
    if (s.width <= 0 || s.height <= 0 || s.width > 512 || s.height > 512) return;
    uint64_t key = Mods::key(off, s.width, s.height);
    if (!exp_keys_.insert(key).second) return;
    DmaState e = s;
    e.xpos = 0; e.ypos = 0; e.yflip = 0; e.xstep = e.ystep = 0x100; e.shadow = false;
    e.leftclip = 0; e.rightclip = 511; e.topclip = 0; e.botclip = s.height + 1;
    e.startskip = 0; e.endskip = 0;
    std::vector<uint16_t> tmp((size_t)512 * (s.height + 2), 0xffff);
    int zero = (command & 4) ? PIXEL_COLOR : ((command & 1) ? PIXEL_COPY : PIXEL_SKIP);
    int nonz = (command & 8) ? PIXEL_COLOR : ((command & 2) ? PIXEL_COPY : PIXEL_SKIP);
    dma_draw(e, tmp.data(), bpp, false, (command & 0x80) != 0, false, zero, nonz);
    std::vector<uint8_t> idx((size_t)s.width * s.height, 0);
    bool used0 = false;
    for (int y = 0; y < s.height; y++)
        for (int x = 0; x < s.width; x++) {
            uint16_t v = tmp[(size_t)y * 512 + x];
            if (v == 0xffff) { used0 = true; continue; }      // never drawn -> transparent (index 0)
            idx[(size_t)y * s.width + x] = v & 0xff;
        }
    std::vector<uint32_t> pal(256);
    for (int i = 0; i < 256; i++) {
        uint16_t c = palette[(s.palette + i) & 0x7fff];
        uint32_t r = (c >> 10 & 31), g = (c >> 5 & 31), b = (c & 31);
        pal[i] = 0xff000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2);
    }
    bool t0 = used0 || zero == PIXEL_SKIP;
    char name[64]; snprintf(name, sizeof name, "%08X_%dx%d.png", off, s.width, s.height);
    if (!png_save_indexed(export_dir + "/" + name, s.width, s.height, idx, pal, t0)) return;
    FILE *f = fopen((export_dir + "/pack.txt").c_str(), "a");
    if (f) { fprintf(f, "%08X %dx%d %s\n", off, s.width, s.height, name); fclose(f); }
    FILE *m = fopen((export_dir + "/manifest.txt").c_str(), "a");
    if (m) { fprintf(m, "%s offset=%08X size=%dx%d bpp=%d cmd=%04X palette_block=%04X transparent_index0=%d first_seen_pos=%d,%d\n", name, off, s.width, s.height, bpp, command, s.palette, t0 ? 1 : 0, s.xpos, s.ypos); fclose(m); }
}

void TUnit::render_rgba(uint32_t *out)
{
    const int S = render_scale();
    if (hide_junk && wfx_active) { for (size_t i = 0; i < (size_t)W * S * H * S; i++) out[i] = 0xffffffffu; return; }
    if (hide_junk && junk_wait > 0 && !junk_active && junk_hold <= 0 && hold_pal.size() == palette.size()) {   // hard cut: the old picture stays, with its own colours,
        junk_wait = -junk_wait; palette.swap(hold_pal);                                                         // until the new one is drawn (no black blink)
        render_rgba(out);
        palette.swap(hold_pal); junk_wait = -junk_wait; return;
    }
    if (hide_junk && (junk_active || junk_hold > 0 || junk_wait > 0)) { for (size_t i = 0; i < (size_t)W * S * H * S; i++) out[i] = junk_color; return; }
    const int a = shadow_alpha < 0 ? 0 : shadow_alpha;
    const uint16_t sc = palette[0x0f];
    const bool hasmods = mods.max_k > 0 && !ofb.empty();
    if (S == 1 && !hasmods) {   // common case: a table lookup per pixel (the RGB555 -> RGBA table never changes)
        static uint32_t tab[32768]; static bool tab_ok = false;
        if (!tab_ok) {
            for (uint32_t c = 0; c < 32768; c++) { uint32_t r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31; tab[c] = 0xff000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2); }
            tab_ok = true;
        }
        const uint16_t *pal = palette.data(); const uint16_t *src = fb.data();
        if (a >= 100) {
            for (int i = 0; i < W * H; i++) out[i] = tab[pal[src[i] & 0x7fff] & 0x7fff];
        } else {
            for (int i = 0; i < W * H; i++) {
                uint16_t c = pal[src[i] & 0x7fff];
                if (sfb[i]) {
                    int r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31;
                    r += ((sc >> 10 & 31) - r) * a / 100; g += ((sc >> 5 & 31) - g) * a / 100; b += ((sc & 31) - b) * a / 100;
                    out[i] = 0xff000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2);
                } else out[i] = tab[c & 0x7fff];
            }
        }
        battle_plan_ground(out);
        fills.apply_gaps(fb.data(), out, W, H);
        fills.edge_fight = (ram[0x601f] == 1) ? (edge_nf = 0, true) : (++edge_nf < 40);
        if (fills.has_edges()) fills.apply_edges(fb.data(), out, W, H, palette.data());
        return;
    }
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            uint16_t c = palette[fb[i] & 0x7fff];
            int r = c >> 10 & 31, g = c >> 5 & 31, b = c & 31;
            if (sfb[i] && a < 100) {
                r += ((sc >> 10 & 31) - r) * a / 100; g += ((sc >> 5 & 31) - g) * a / 100; b += ((sc & 31) - b) * a / 100;
            }
            uint32_t base = 0xff000000u | ((b << 3 | b >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (r << 3 | r >> 2);
            for (int ky = 0; ky < S; ky++)
                for (int kx = 0; kx < S; kx++) {
                    uint32_t px = base;
                    if (hasmods) {
                        uint32_t o = ofb[((size_t)(y * S + ky)) * W * S + (size_t)x * S + kx];
                        unsigned al = o >> 24;
                        if (al == 255) px = o;
                        else if (al) {
                            unsigned R = ((o & 255) * al + (base & 255) * (255 - al)) / 255;
                            unsigned G = ((o >> 8 & 255) * al + (base >> 8 & 255) * (255 - al)) / 255;
                            unsigned B = ((o >> 16 & 255) * al + (base >> 16 & 255) * (255 - al)) / 255;
                            px = 0xff000000u | B << 16 | G << 8 | R;
                        }
                    }
                    out[((size_t)(y * S + ky)) * W * S + (size_t)x * S + kx] = px;
                }
        }
    if (S == 1) { battle_plan_ground(out); fills.apply_gaps(fb.data(), out, W, H); }
    fills.edge_fight = (ram[0x601f] == 1) ? (edge_nf = 0, true) : (++edge_nf < 40);
    if (S == 1 && fills.has_edges()) fills.apply_edges(fb.data(), out, W, H, palette.data());
}
