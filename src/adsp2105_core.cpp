// Standalone ADSP-2105 derived from MAME's adsp2100 core (BSD-3-Clause, Aaron Giles). See third_party/mame/LICENSE.
#include <stdio.h>
#include <type_traits>
#include <stdlib.h>
#include <string.h>
#include "adsp2105.h"
typedef uint32_t u32;
#if defined(__GNUC__) || defined(__clang__)
static inline int cl0(uint32_t x) { return x ? __builtin_clz(x) : 32; }
#else
static inline int cl0(uint32_t x) { int n = 0; if (!x) return 32; while (!(x & 0x80000000u)) { x <<= 1; n++; } return n; }
#endif
static inline int cl1(uint32_t x) { return cl0(~x); }
#define CLEAR_LINE 0
#define ASSERT_LINE 1
#define STATE_GENPC 1000
#define logerror(...) do{}while(0)
#ifndef LSB_FIRST
#define LSB_FIRST 1
#endif
template <typename T> static inline T BIT(T x, int n) { typedef typename std::make_unsigned<T>::type U; return (T)(((U)x >> n) & 1); }
template <typename T> static inline T BIT(T x, int n, int w) { typedef typename std::make_unsigned<T>::type U; return (T)(((U)x >> n) & (((U)1 << w) - 1)); }
namespace util { static inline int32_t sext(uint32_t v, unsigned b){ return (int32_t)(v << (32 - b)) >> (32 - b); } }


#include "adsp_consts.inc"
#define m_sport_rx_cb(x) 0
#define m_sport_tx_cb(a, b, c) do { if (bus_.sport_tx) bus_.sport_tx(bus_.ctx, (a), (b)); } while (0)
#define m_timer_fired_cb(x) do { if (timer_fired) timer_fired(bus_.ctx, (x)); } while (0)
#define m_dmovlay_cb(x) do {} while (0)

adsp2105_device::adsp2105_device()
{
	m_pc = 0; m_ppc = 0; m_loop = 0; m_loop_condition = 0; m_cntr = 0; m_astat = 0; m_sstat = 0; m_mstat = 0; m_mstat_prev = 0;
	m_astat_clear = 0; m_idle = 0; m_px = 0; m_pmovlay = 0; m_dmovlay = 0; m_pc_sp = 0; m_cntr_sp = 0; m_stat_sp = 0; m_loop_sp = 0;
	m_flagout = 0; m_flagin = 0; m_fl0 = 0; m_fl1 = 0; m_fl2 = 0; m_idma_addr = 0; m_idma_cache = 0; m_idma_offs = 0;
	m_imask = 0; m_icntl = 0; m_ifc = 0; m_icount = 0;
	m_chip_type = CHIP_TYPE_ADSP2105;
	m_mstat_mask = 0x7f;
	m_imask_mask = 0x3f;
	memset(pgm_int_, 0, sizeof(pgm_int_)); memset(pgm_ext_, 0, sizeof(pgm_ext_));
#include "adsp_ctor.inc"
}

#include "adsp_tables.inc"

// program memory: internal RAM 0x0000-0x03ff, external RAM (2K words, mirrored) 0x0800-0x1fff
inline uint32_t adsp2105_device::program_read(uint32_t addr)
{
	addr &= 0x3fff;
	if (addr < 0x400) return pgm_int_[addr];
	if (addr >= 0x800 && addr < 0x2000) return pgm_ext_[addr & 0x7ff];
	return 0;
}
inline void adsp2105_device::program_write(uint32_t addr, uint32_t data)
{
	addr &= 0x3fff; data &= 0xffffff;
	if (addr < 0x400) pgm_int_[addr] = data;
	else if (addr >= 0x800 && addr < 0x2000) pgm_ext_[addr & 0x7ff] = data;
}
inline uint32_t adsp2105_device::opcode_read() { return program_read(m_pc); }
inline uint16_t adsp2105_device::data_read(uint32_t addr) { return bus_.dm_read(bus_.ctx, addr & 0x3fff); }
inline void adsp2105_device::data_write(uint32_t addr, uint16_t data) { bus_.dm_write(bus_.ctx, addr & 0x3fff, data); }
inline uint16_t adsp2105_device::io_read(uint32_t) { return 0; }
inline void adsp2105_device::io_write(uint32_t, uint16_t) {}

#include "adsp_ops.inc"
#include "adsp_irq.inc"
#include "adsp_reset.inc"

void adsp2105_device::load_boot_data(const uint8_t *srcdata, uint32_t *dstdata)
{
	int pagelen = (srcdata[3] + 1) * 8;
	for (int i = 0; i < pagelen; i++)
		dstdata[i] = (srcdata[i*4+0] << 16) | (srcdata[i*4+1] << 8) | srcdata[i*4+2];
}

void adsp2105_device::reset() { device_reset(); total_ = 0; halted = false; }
void adsp2105_device::set_input_line(int line, int state) { execute_set_input(line, state); }

#include "adsp_exec.inc"

void adsp2105_device::dump(char *b, size_t n) const
{
	snprintf(b, n, "ar=%04X ax0=%04X ax1=%04X ay0=%04X ay1=%04X si=%04X sr0=%04X sr1=%04X se=%02X mr0=%04X mr1=%04X mx0=%04X px=%02X i0=%04X i4=%04X",
		m_core.ar.u, m_core.ax0.u, m_core.ax1.u, m_core.ay0.u, m_core.ay1.u, m_core.si.u, m_core.sr.srx.sr0.u, m_core.sr.srx.sr1.u, m_core.se.u & 0xff,
		m_core.mr.mrx.mr0.u, m_core.mr.mrx.mr1.u, m_core.mx0.u, m_px, m_i[0], m_i[4]);
}
