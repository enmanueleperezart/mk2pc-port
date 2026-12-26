// Midway DCS1 (2K) sound board as used by MK2: ADSP-2105 @ 10 MHz, ROM banking, host latches, SPORT1 DAC output.
// Behaviour follows MAME's dcs.cpp (BSD-3-Clause, Aaron Giles).
#pragma once
#include <stdint.h>
#include <string>
#include <vector>
#include "adsp2105.h"

class Dcs {
public:
    Dcs();
    bool load_roms(const std::string &dir, std::string &err);   // su2.l1 .. su7.l1
    // host side (main CPU)
    void reset_line(bool run);          // false = hold in reset (and reboot state)
    void host_write(uint16_t data);     // bit 8 = run line, bits 0-7 = data
    uint16_t host_status() const { return latch_control_ >> 4; }
    uint16_t host_read();
    // time: advance the DSP by `host_cycles` TMS34010 cycles (6.25 MHz) worth of time
    void advance_host_cycles(int host_cycles);
    // audio: PCM produced so far (mono, at pcm_rate()), consumed by the caller
    std::vector<int16_t> &pcm() { return pcm_; }
    double pcm_rate() const { return sample_rate_; }
    uint64_t samples_total = 0;
    int eat_cycles = 0;                 // host cycles to burn when the host polls an empty output latch
    void set_output_rate(double hz) { out_rate_ = hz; }
    uint64_t dsp_run_calls = 0, dsp_cycles_run = 0;
    uint64_t dsp_cycles() const { return (uint64_t)now_; }
    uint16_t dbg_dm(uint32_t a) { return dm_read(a); }
    bool dac_enabled() const { return dac_on_; }
    adsp2105_device dsp;
private:
    std::vector<uint8_t> rom_;          // 6 x 512 KB
    uint16_t ctrl_[32];
    uint16_t progflags_ = 0;
    uint16_t bank_ = 0;
    uint16_t latch_control_ = 0xc00;
    uint16_t input_data_ = 0, output_data_ = 0;
    // timers / time base (DSP cycles)
    int64_t now_ = 0; double host_frac_ = 0;
    bool timer_enable_ = false, timer_ignore_ = false;
    uint32_t timer_scale_ = 1, timer_period_ = 0, timer_start_count_ = 0;
    int64_t timer_start_cycles_ = 0; uint64_t timers_fired_ = 0; double next_timer_ = -1;
    // autobuffer / DAC
    int size_ = 0, incs_ = 0, ireg_ = 0;
    bool dac_on_ = false; double sample_rate_ = 31250; double next_dma_ = -1, dma_period_ = 0;
    double irq1_clear_at_ = -1;
    std::vector<int16_t> pcm_;
    bool reboot_pending_ = false;
    uint16_t dmram_[0x200];
    double out_rate_ = 44100, rs_phase_ = 0; int16_t rs_prev_ = 0;
    int64_t slice_len_ = 0; bool in_run_ = false;
    int64_t cur() const;
    void push_pcm(const int16_t *s, int n);
    bool reset_held_ = true;
    uint16_t rom_byte(uint32_t bank, uint32_t off) const;
    void dcs_reset();
    void dcs_boot();
    uint16_t dm_read(uint32_t addr);
    void dm_write(uint32_t addr, uint16_t v);
    void sport_tx(int port, uint32_t val);
    void timer_enable_cb(int state);
    void update_timer_count();
    void reset_timer();
    void recompute_sample_rate();
    void fire_dma();
    void adsp_control_w(int off, uint16_t data);
    uint16_t adsp_control_r(int off);
    void run_dsp_until(double target);
    static uint16_t s_dm_read(void *c, uint32_t a) { return ((Dcs *)c)->dm_read(a); }
    static void s_dm_write(void *c, uint32_t a, uint16_t v) { ((Dcs *)c)->dm_write(a, v); }
    static void s_sport_tx(void *c, int p, uint32_t v) { ((Dcs *)c)->sport_tx(p, v); }
    static void s_timer(void *c, int s) { ((Dcs *)c)->timer_enable_cb(s); }
};
