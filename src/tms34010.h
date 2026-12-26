// TMS34010 core, standalone port of MAME's tms34010 (BSD-3-Clause; see third_party/mame/LICENSE).
// Authors of the original: Alex Pasadyn, Zsolt Vasvari, Aaron Giles.
#pragma once
#include <vector>
#include <stdint.h>
#include <stddef.h>
#include "tms34010_regs.h"
typedef uint32_t offs_t;

struct tms_bus {
    // addresses are BIT addresses (as in the 34010); 16-bit aligned accesses
    uint16_t (*read16)(void *ctx, uint32_t bitaddr);
    void     (*write16)(void *ctx, uint32_t bitaddr, uint16_t v);
    void     (*ioreg_write)(void *ctx, int reg, uint16_t v);   // optional, called before an I/O register is written
    void     *ctx;
};

class tms34010_device {
public:
    struct XY { int16_t x; int16_t y; };
    tms34010_device();
    void set_bus(const tms_bus &b) { m_bus = b; }
    const uint16_t *rom16 = nullptr; uint32_t rom_words = 0;   // program ROM words for direct instruction fetch (bit address 0xff800000)
    void reset();
    void run(int cycles);             // executes at least `cycles` CPU cycles (1 cycle = 8 clocks at 50 MHz => 6.25 MHz)
    void set_irq(int line, int state);// line 0 = INT1, 1 = INT2
    void raise_internal(int type);    // TMS34010_DI etc.
    uint16_t io_register_r(uint32_t reg);
    void io_register_w(uint32_t reg, uint16_t data);
    uint32_t pc() const { return m_pc; }
    uint32_t ppc() const { return m_ppc; }
    uint32_t fix_pc = 0; uint16_t *fix_ram = nullptr; int fix_idx = 0;   // quirk hook: when the instruction at fix_pc is reached, ram[fix_idx] is cleared
    std::vector<uint32_t> *pc_log = nullptr;   // debug: when set, every executed instruction address is appended
    uint32_t st() const { return m_st; }
    uint16_t ioreg(int r) const { return m_IOregs[r]; }
    int32_t reg_a(int i) const { return m_regs[i].reg; }
    int32_t reg_b(int i) const { return m_regs[30 - i].reg; }
    uint16_t *shiftreg() { return m_shiftreg; }
    // shift-register callbacks (VRAM <-> shift register transfers)
    void (*to_shiftreg)(void *ctx, uint32_t address, uint16_t *shiftreg) = nullptr;
    void (*from_shiftreg)(void *ctx, uint32_t address, uint16_t *shiftreg) = nullptr;
    long long total_cycles() const { return m_total; }
    void yield() { m_budget -= m_icount; m_icount = 0; }   // end the current run() slice after the instruction in progress
    long long now_cycles() const { return m_executing ? m_total + (m_budget - m_icount) : m_total; }
    int  icount() const { return m_icount; }
    uint32_t unimpl_count = 0;
    void set_vcount(int v) { m_IOregs[29] = (uint16_t)v; }
    void load_dpyadr() { m_IOregs[30] = m_IOregs[9]; }
    void step_dpyadr();
protected:
    tms_bus m_bus{};
    union Reg { int32_t reg; XY xy; };
    Reg m_regs[31];
    uint16_t m_IOregs[64];
    uint16_t m_shiftreg[(8 * 512 * sizeof(uint16_t)) / 2];
    uint32_t m_pc = 0, m_ppc = 0, m_st = 0;
    typedef void (tms34010_device::*pixel_write_func)(offs_t offset, uint32_t data);
    typedef uint32_t (tms34010_device::*pixel_read_func)(offs_t offset);
    typedef uint32_t (tms34010_device::*raster_op_func)(uint32_t newpix, uint32_t oldpix);
    typedef void (tms34010_device::*wfield_func)(offs_t offset, uint32_t data);
    typedef uint32_t (tms34010_device::*rfield_func)(offs_t offset);
    typedef uint32_t (tms34010_device::*pixel_op_func)(uint32_t, uint32_t, uint32_t);
    typedef void (tms34010_device::*pixblt_op_func)(int, int);
    typedef void (tms34010_device::*pixblt_b_op_func)(int);
    typedef void (tms34010_device::*opcode_func)(uint16_t op);
    typedef void (tms34010_device::*word_write_func)(offs_t offset, uint16_t data);
    typedef uint16_t (tms34010_device::*word_read_func)(offs_t offset);
    static const wfield_func s_wfield_functions[32];
    static const rfield_func s_rfield_functions[64];
    static const pixel_op_func s_pixel_op_table[32];
    static const uint8_t s_pixel_op_timing_table[33];
    static const pixblt_op_func s_pixblt_op_table[];
    static const pixblt_op_func s_pixblt_r_op_table[];
    static const pixblt_b_op_func s_pixblt_b_op_table[];
    static const pixblt_b_op_func s_fill_op_table[];
    static const pixel_write_func s_pixel_write_ops[4][6];
    static const pixel_read_func s_pixel_read_ops[6];
    static const raster_op_func s_raster_ops[32];
    static const opcode_func s_opcode_table[65536 >> 4];
    pixel_write_func m_pixel_write = nullptr;
    pixel_read_func m_pixel_read = nullptr;
    raster_op_func m_raster_op = nullptr;
    pixel_op_func m_pixel_op = nullptr;
    uint32_t m_pixel_op_timing = 0, m_convsp = 0, m_convdp = 0, m_convmp = 0;
    int32_t m_gfxcycles = 0;
    uint8_t m_pixelshift = 0;
    bool m_executing = false;
    int m_icount = 0;
    int m_budget = 0;
    long long m_total = 0;
    uint16_t ROPCODE();
    int16_t PARAM_WORD();
    int32_t PARAM_LONG();
    int16_t PARAM_WORD_NO_INC();
    int32_t PARAM_LONG_NO_INC();
    uint32_t TMS34010_RDMEM_WORD(offs_t A);
    uint32_t TMS34010_RDMEM_DWORD(offs_t A);
    void TMS34010_WRMEM_WORD(offs_t A, uint32_t V);
    void TMS34010_WRMEM_DWORD(offs_t A, uint32_t V);
    void execute_op(uint16_t op) { (this->*s_opcode_table[op >> 4])(op); }
#include "class_decl.inc"
};
