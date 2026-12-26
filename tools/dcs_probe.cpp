// Sonda del DCS: arranca el DSP y prueba comandos de sonido uno por uno (rms/pico). Uso: MK2ROMS=dir dcs_probe [vol] [cmd_ini] [cmd_fin]
#include "../src/dcs.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#define DMP(a) d.dbg_dm(a)
static Dcs d;
static void run_ms(double ms){ int n = (int)(ms*1e-3*6.25e6); while(n>0){int s=n>3000?3000:n; d.advance_host_cycles(s); n-=s;} }
static void w(uint8_t b){ d.host_write(0x100|b); run_ms(0.05); }
static void boot(int vol){
  std::string e; if(!d.load_roms(getenv("MK2ROMS")?getenv("MK2ROMS"):".",e)){puts(e.c_str());exit(1);}
  d.reset_line(false); d.reset_line(true); d.host_write(0x1ff); run_ms(60); w(0x02); w(0x21); run_ms(60);
  if (vol>=0){ w(0x55); w(0xAA); w(vol); w(~vol&0xff); run_ms(5);} 
}
int main(int argc,char**argv){
  int vol = argc>1? strtol(argv[1],0,0): 0x64;
  boot(vol); d.pcm().clear();
  int lo=argc>2?strtol(argv[2],0,0):1, hi=argc>3?strtol(argv[3],0,0):1;
  for(int cmd=lo; cmd<=hi; cmd++){
    d.pcm().clear(); w(cmd>>8); w(cmd&0xff); run_ms(400);
    auto &p=d.pcm(); double s=0; int pk=0, clip=0; for(auto x:p){ s+=(double)x*x; if(abs(x)>pk) pk=abs(x); if(abs(x)>=32767) clip++; }
    printf("cmd %04X: n=%zu rms=%.0f peak=%d clip=%d\n", cmd, p.size(), p.empty()?0:sqrt(s/p.size()), pk, clip);
  }
}
