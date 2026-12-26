// Midway DCS1 glue. Logic follows MAME's dcs.cpp (BSD-3-Clause, Aaron Giles).
#include "dcs.h"
#include "romset.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <algorithm>

enum { PROG_FLAG_DATA = 5, PROG_FLAG_CONTROL = 6, S1_AUTOBUF = 15, S1_RFSDIV = 16, S1_SCLKDIV = 17, S1_CONTROL = 18,
       TIMER_SCALE = 27, TIMER_COUNT = 28, TIMER_PERIOD = 29, WAITSTATES = 30, SYSCONTROL = 31 };
static const uint32_t SOUND_WORDS = 0x600000;

Dcs::Dcs()
{
    memset(ctrl_, 0, sizeof ctrl_);
    memset(dmram_, 0, sizeof dmram_);
    adsp_bus b{};
    b.dm_read = s_dm_read; b.dm_write = s_dm_write; b.sport_tx = s_sport_tx; b.ctx = this;
    dsp.set_bus(b);
    dsp.timer_fired = s_timer;
    dsp.reset();
    dsp.halted = true;
}

static bool slurp(const std::string &p, std::vector<uint8_t> &v)
{
    FILE *f = fopen(p.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    v.resize(n);
    bool ok = fread(v.data(), 1, n, f) == (size_t)n;
    fclose(f);
    return ok;
}

bool Dcs::load_roms(const std::string &dir, std::string &err)
{
    // Six 512 KB ROMs; each is mapped twice (ROM_RELOAD) into a 0x100000-word slot.
    rom_.assign(6 * 0x80000, 0xff);
    for (int i = 0; i < 6; i++) {
        std::vector<uint8_t> v;
        char name[32]; snprintf(name, sizeof name, "su%d.l1", i + 2);
        if (!slurp(rom_find(dir, name), v) || v.size() != 0x80000) { err = std::string("missing/bad sound ROM ") + name; return false; }
        memcpy(&rom_[i * 0x80000], v.data(), 0x80000);
    }
    return true;
}

uint16_t Dcs::rom_byte(uint32_t bank, uint32_t off) const
{
    uint32_t word = (bank % (SOUND_WORDS / 0x1000)) * 0x1000 + off;
    uint32_t slot = word >> 20;
    return rom_[slot * 0x80000 + (word & 0x7ffff)];
}

int64_t Dcs::cur() const
{
    if (!in_run_) return now_;
    int rem = dsp.remaining();
    if (rem < 0) rem = 0;
    int64_t done = slice_len_ - rem;
    if (done < 0) done = 0;
    return now_ + done;
}

// ---------------------------------------------------------------- boot / reset
void Dcs::dcs_boot()
{
    uint8_t buf[0x1000];
    for (int i = 0; i < 0x1000; i++) buf[i] = (uint8_t)rom_byte(bank_, i);
    dsp.load_boot_data(buf, dsp.pgm_internal());
}

void Dcs::dcs_reset()
{
    bank_ = 0;
    size_ = 0; incs_ = 0; ireg_ = 0;
    memset(ctrl_, 0, sizeof ctrl_);
    dsp.clear_irqs();
    latch_control_ = 0xc00;
    dac_on_ = false; next_dma_ = -1; irq1_clear_at_ = -1;
    dcs_boot();
    timer_ignore_ = false; timer_enable_ = false; timer_scale_ = 1; next_timer_ = -1;
    timer_start_count_ = 0; timer_period_ = 0;
}

void Dcs::reset_line(bool run)
{
    if (!run) {
        dcs_reset();
        dsp.reset();
        dsp.halted = true;
        dsp.abort_slice();
        reset_held_ = true;
    } else if (reset_held_) {
        reset_held_ = false;
        dsp.reset();      // PC = 0, program RAM preserved
        dsp.clear_irqs();
        dsp.halted = false;
    }
}

// ---------------------------------------------------------------- host side
void Dcs::host_write(uint16_t data)
{
    reset_line((data & 0x100) != 0);
    data &= 0xff;
    if (reset_held_) return;
    dsp.set_input_line(2, 1);
    latch_control_ &= ~0x800;
    input_data_ = data;
}

uint16_t Dcs::host_read()
{
    if (latch_control_ & 0x400) eat_cycles += 4444;   // polling an empty latch
    latch_control_ |= 0x400;
    return output_data_ & 0xff;
}

// ---------------------------------------------------------------- DSP data memory
uint16_t Dcs::dm_read(uint32_t a)
{
    a &= 0x3fff;
    if (a < 0x2000) return (uint16_t)(dsp.pgm_external()[a & 0x7ff] >> 8);
    if (a < 0x3000) return 0xff00 | rom_byte(bank_, a - 0x2000);
    if (a >= 0x3400 && a < 0x3800) {
        latch_control_ |= 0x800;
        dsp.set_input_line(2, 0);
        return input_data_;
    }
    if (a >= 0x3800 && a < 0x3a00) return dmram_[a - 0x3800];
    if (a >= 0x3fe0) return adsp_control_r(a - 0x3fe0);
    return 0;
}

void Dcs::dm_write(uint32_t a, uint16_t v)
{
    a &= 0x3fff;
    if (a < 0x2000) {
        uint32_t &w = dsp.pgm_external()[a & 0x7ff];
        w = ((uint32_t)v << 8) | (w & 0xff);
        return;
    }
    if (a >= 0x3000 && a < 0x3400) { bank_ = v & 0x7ff; return; }
    if (a >= 0x3400 && a < 0x3800) { output_data_ = v; latch_control_ &= ~0x400; return; }
    if (a >= 0x3800 && a < 0x3a00) { dmram_[a - 0x3800] = v; return; }
    if (a >= 0x3fe0) { adsp_control_w(a - 0x3fe0, v); return; }
}

// ---------------------------------------------------------------- control registers
uint16_t Dcs::adsp_control_r(int off)
{
    switch (off) {
    case PROG_FLAG_DATA: {
        uint16_t r = (ctrl_[PROG_FLAG_CONTROL] & ctrl_[PROG_FLAG_DATA]) | (progflags_ & ~ctrl_[PROG_FLAG_CONTROL]);
        progflags_ ^= 0x6;
        return r;
    }
    case TIMER_COUNT:
        update_timer_count();
        return ctrl_[off];
    default:
        return ctrl_[off & 31];
    }
}

void Dcs::adsp_control_w(int off, uint16_t data)
{
    ctrl_[off] = data;
    switch (off) {
    case SYSCONTROL:
        if (data & 0x200) {              // reboot
            dsp.reset();
            dsp.abort_slice();
            dsp.clear_irqs();
            dcs_boot();
            ctrl_[SYSCONTROL] = 0;
        }
        if ((data & 0x800) == 0) { dac_on_ = false; next_dma_ = -1; }
        break;
    case S1_AUTOBUF:
        if ((data & 2) == 0) { dac_on_ = false; next_dma_ = -1; }
        break;
    case TIMER_SCALE: {
        uint32_t s = (data & 0xff) + 1;
        if (s != timer_scale_) { update_timer_count(); timer_scale_ = s; reset_timer(); }
        break; }
    case TIMER_COUNT:
        timer_start_count_ = data;
        reset_timer();
        break;
    case TIMER_PERIOD:
        if (data != timer_period_) { update_timer_count(); timer_period_ = data; reset_timer(); }
        break;
    }
}

// ---------------------------------------------------------------- internal timer
void Dcs::update_timer_count()
{
    if (!timer_enable_) return;
    uint64_t elapsed_cycles = (uint64_t)(cur() - timer_start_cycles_);
    uint64_t elapsed_clocks = elapsed_cycles / timer_scale_;
    if (elapsed_clocks < (uint64_t)timer_start_count_ + 1) {
        timer_start_count_ -= (uint32_t)elapsed_clocks;
        ctrl_[TIMER_COUNT] = (uint16_t)timer_start_count_;
    } else {
        elapsed_clocks -= timer_start_count_ + 1;
        uint64_t periods = elapsed_clocks / (timer_period_ + 1);
        elapsed_clocks -= periods * (timer_period_ + 1);
        timer_start_count_ = (uint32_t)(timer_period_ - elapsed_clocks);
        ctrl_[TIMER_COUNT] = (uint16_t)timer_start_count_;
    }
}

void Dcs::reset_timer()
{
    if (!timer_enable_) return;
    timer_start_cycles_ = cur();
    timers_fired_ = 0;
    if (!timer_ignore_) {
        const uint32_t *p = dsp.pgm_external();
        const uint32_t *q = dsp.pgm_internal();
        (void)p;
        if (q[0x18] == 0x0c0030 && q[0x19] == 0x804828 && q[0x1a] == 0x904828 && q[0x1b] == 0x0c0020 && q[0x1c] == 0x0a001f)
            timer_ignore_ = true;
    }
    if (!timer_ignore_) next_timer_ = (double)(timer_start_cycles_ + (int64_t)timer_scale_ * ((int64_t)timer_start_count_ + 1));
    else next_timer_ = -1;
}

void Dcs::timer_enable_cb(int state)
{
    if (state) {
        timer_enable_ = true;
        reset_timer();
    } else {
        update_timer_count();
        timer_enable_ = false;
        next_timer_ = -1;
    }
}

// ---------------------------------------------------------------- SPORT1 autobuffer DAC
void Dcs::recompute_sample_rate()
{
    if (ctrl_[S1_CONTROL] & 0x4000)
        sample_rate_ = 10e6 / (2.0 * (ctrl_[S1_SCLKDIV] + 1)) / 16.0;
    else
        sample_rate_ = 31250.0;
    dac_on_ = true;
    if (incs_) {
        dma_period_ = (double)size_ / (2.0 * incs_) * (10e6 / sample_rate_);
        next_dma_ = (double)cur() + dma_period_;
    } else next_dma_ = -1;
}

void Dcs::sport_tx(int port, uint32_t)
{
    if (port != 1) return;
    if ((ctrl_[SYSCONTROL] & 0x800) && (ctrl_[S1_AUTOBUF] & 2)) {
        ireg_ = (ctrl_[S1_AUTOBUF] >> 9) & 7;
        int mreg = (ctrl_[S1_AUTOBUF] >> 7) & 3;
        mreg |= ireg_ & 4;
        int lreg = ireg_;
        uint32_t source = dsp.get_i(ireg_);
        incs_ = dsp.get_m(mreg);
        size_ = (int)dsp.get_l(lreg);
        source &= ~0xfu;
        dsp.set_i(ireg_, source);
        recompute_sample_rate();
        return;
    }
    dac_on_ = false; next_dma_ = -1;
}

void Dcs::push_pcm(const int16_t *s, int n)
{
    // resample from sample_rate_ to out_rate_ (linear)
    double step = sample_rate_ / out_rate_;
    for (int i = 0; i < n; i++) {
        int16_t cur_s = s[i];
        while (rs_phase_ < 1.0) {
            double v = rs_prev_ + (cur_s - rs_prev_) * rs_phase_;
            pcm_.push_back((int16_t)lrint(v));
            samples_total++;
            rs_phase_ += step;
        }
        rs_phase_ -= 1.0;
        rs_prev_ = cur_s;
    }
}

void Dcs::fire_dma()
{
    uint32_t reg = dsp.get_i(ireg_);
    int count = size_ / (2 * (incs_ ? incs_ : 1));
    if (count > 0x800) count = 0x800;
    int16_t buf[0x800];
    for (int i = 0; i < count; i++) {
        buf[i] = (int16_t)dm_read(reg);
        reg += incs_;
    }
    push_pcm(buf, count);
    uint32_t base = dsp.get_ibase(ireg_);
    if (reg >= base + (uint32_t)size_) {
        reg = base;
        dsp.set_input_line(1, 1);
        irq1_clear_at_ = (double)cur() + 4;
    }
    dsp.set_i(ireg_, reg);
}

// ---------------------------------------------------------------- scheduler
void Dcs::run_dsp_until(double target_d)
{
    int64_t target = (int64_t)target_d;
    while (now_ < target) {
        double ev = (double)target;
        if (dac_on_ && next_dma_ >= 0) ev = std::min(ev, next_dma_);
        if (next_timer_ >= 0) ev = std::min(ev, next_timer_);
        if (irq1_clear_at_ >= 0) ev = std::min(ev, irq1_clear_at_);
        int64_t evi = (int64_t)ceil(ev);
        if (evi > target) evi = target;
        int64_t n = evi - now_;
        if (n > 0) {
            if (!dsp.halted) {
                slice_len_ = n; in_run_ = true;
                dsp.run((int)n);
                in_run_ = false;
                dsp_run_calls++; dsp_cycles_run += n;
            }
            now_ += n;
        }
        // events due
        if (irq1_clear_at_ >= 0 && irq1_clear_at_ <= now_) { dsp.set_input_line(1, 0); irq1_clear_at_ = -1; }
        if (next_timer_ >= 0 && next_timer_ <= now_) {
            timers_fired_++;
            double tgt = (double)(timer_start_cycles_ + (int64_t)timer_scale_ * ((int64_t)timer_start_count_ + 1 + (int64_t)timers_fired_ * ((int64_t)timer_period_ + 1)));
            if (!timer_ignore_ && (timer_period_ > 10 || timer_scale_ > 1)) next_timer_ = std::max(tgt, (double)now_ + 1);
            else next_timer_ = -1;
            dsp.set_input_line(5, 1);
            dsp.set_input_line(5, 0);
        }
        if (dac_on_ && next_dma_ >= 0 && next_dma_ <= now_) {
            next_dma_ += dma_period_;
            fire_dma();
        }
    }
}

void Dcs::advance_host_cycles(int host_cycles)
{
    host_frac_ += host_cycles * 1.6;
    int64_t whole = (int64_t)host_frac_;
    host_frac_ -= whole;
    run_dsp_until((double)(now_ + whole));
}
