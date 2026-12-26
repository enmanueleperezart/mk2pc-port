// ADSP-2105 core (Mortal Kombat II DCS sound CPU), standalone port of MAME's adsp2100 (BSD-3-Clause, Aaron Giles).
#pragma once
#ifndef LSB_FIRST
#define LSB_FIRST 1
#endif
#include <stdint.h>
#include <string.h>

struct adsp_bus {
    uint16_t (*dm_read)(void *ctx, uint32_t addr);
    void     (*dm_write)(void *ctx, uint32_t addr, uint16_t v);
    void     (*sport_tx)(void *ctx, int port, uint32_t val);   // write to TX0/TX1
    void     *ctx;
};

class adsp2105_device {
public:
    adsp2105_device();
    void set_bus(const adsp_bus &b) { bus_ = b; }
    void reset();
    void run(int cycles);                       // runs at least `cycles` instructions' worth (1 cycle each)
    void set_input_line(int line, int state);   // 0 = IRQ0, 1 = IRQ1, 2 = IRQ2, 5 = timer
    void load_boot_data(const uint8_t *src, uint32_t *dst);
    uint32_t *pgm_internal() { return pgm_int_; }
    uint32_t *pgm_external() { return pgm_ext_; }
    uint32_t get_ibase(int i) const { return m_base[i]; }
    uint32_t get_i(int i) const { return m_i[i]; }
    int32_t get_m(int i) const { return m_m[i]; }
    uint32_t get_l(int i) const { return m_l[i]; }
    void set_i(int i, uint32_t v) { m_i[i] = v; }
    uint32_t pc() const { return m_pc; }
    long long total_cycles() const { return total_; }
    bool halted = false;
    void abort_slice() { m_icount = 0; }
    bool idle() const { return m_idle != 0; }
    // bound to the DCS glue
    void (*timer_fired)(void *ctx, int state) = nullptr;
protected:
    adsp_bus bus_{};
    uint32_t pgm_int_[0x400];
    uint32_t pgm_ext_[0x800];
    long long total_ = 0;
    bool generate_irq(int which, int indx = 0);
    void check_irqs();
    void execute_set_input(int inputnum, int state);
    void device_reset();
    void create_tables();
#include "adsp_decl.inc"
public:
    void dump(char *b, size_t n) const;
    int remaining() const { return m_icount; }
    void clear_irqs() { memset(m_irq_state,0,sizeof m_irq_state); memset(m_irq_latch,0,sizeof m_irq_latch); }
};
