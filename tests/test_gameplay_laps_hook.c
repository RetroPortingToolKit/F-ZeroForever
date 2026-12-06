/* Entire 26-byte author's lap donor, including both JML exits. Entry contract:
 * native game M=X=1, direct page 0, data bank 0. No cycle-equality assertion. */
#include "fzero_gameplay.h"
#include "cpu_state.h"
#include "sha256.h"
#include "rnet_sha256.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
uint8_t g_ram[0x20000];
bool FzeroDeluxeActive(void) { return false; }
bool FzeroTrackLoaderEnabled(void) { return false; }
bool FzeroVehiclesExtendedMovement(void) { return false; }
void sha256_compute(const uint8_t *p,size_t n,uint8_t hash[32]) { rnet_sha256_compute(p,n,hash); }
extern uint32_t FzeroGameplayNativeHook(CpuState *,uint32_t);
static const uint8_t donor[26]={0xe0,0x00,0xd0,0x0d,0xad,0x00,0x0d,0xf0,0x08,
    0xc5,0xad,0xf0,0x04,0x5c,0xbc,0x99,0x00,0xbd,0x71,0x0b,0xc5,0xae,0x5c,0x6d,0x99,0x00};
static void nz(CpuState *c,unsigned v) { c->_flag_N=(v>>7)&1;c->_flag_Z=v==0; }
static void cmp(CpuState *c,unsigned a,unsigned b) { c->_flag_C=a>=b;nz(c,(a-b)&255); }
static uint32_t reference(CpuState *c) {
  unsigned p=0;
  while(p<sizeof(donor)) {
    unsigned op=donor[p++],a;
    switch(op) {
    case 0xe0:cmp(c,c->X&255,donor[p++]);break;
    case 0xd0:a=donor[p++];if(!c->_flag_Z)p+=a;break;
    case 0xf0:a=donor[p++];if(c->_flag_Z)p+=a;break;
    case 0xad:case 0xbd:
      a=donor[p]|(unsigned)donor[p+1]<<8;p+=2;if(op==0xbd)a+=c->X;
      a=g_ram[a&65535];c->A=(c->A&0xff00)|a;nz(c,a);break;
    case 0xc5:cmp(c,c->A&255,g_ram[donor[p++]]);break;
    case 0x5c:return donor[p]|(uint32_t)donor[p+1]<<8|(uint32_t)donor[p+2]<<16;
    default:fprintf(stderr,"Unexpected donor opcode\n");exit(2);
    }
  }
  exit(3);
}
int main(void) {
  FzeroGameplaySettings settings={.enabled=1u<<FZERO_RULE_LAPS};
  FzeroGameplayConfigure(&settings,false,false);
  const unsigned values[]={0,1,0x7f,0x80,0xff};unsigned cases=0,early=0,normal=0;
  for(unsigned x=0;x<4;++x)for(unsigned v=0;v<5;++v)
    for(unsigned ad=0;ad<5;++ad)for(unsigned a=0;a<5;++a)for(unsigned ae=0;ae<5;++ae)
      for(unsigned flags=0;flags<16;++flags) {
        CpuState expected={0};expected.A=0xa55a;expected.X=(uint16_t)(x?x*4:0);
        expected.Y=0x98;expected.S=0x1fc0;expected.P=0x30;expected.m_flag=expected.x_flag=1;
        expected._flag_C=flags&1;expected._flag_Z=(flags>>1)&1;
        expected._flag_N=(flags>>2)&1;expected._flag_V=(flags>>3)&1;
        g_ram[0xd00]=values[v];g_ram[0xad]=values[ad];g_ram[0xae]=values[ae];
        g_ram[0xb71+expected.X]=values[a];CpuState actual=expected;
        uint32_t want=reference(&expected),got=FzeroGameplayNativeHook(&actual,0x009968);
        if(got!=want || memcmp(&actual,&expected,sizeof(actual))) {
          fprintf(stderr,"Lap donor mismatch x=%u d00=%u ad=%u b71=%u ae=%u flags=%u\n",x,v,ad,a,ae,flags);return 1;
        }
        ++cases;if(got==0x99bc)++early;else++normal;
      }
  printf("26 donor bytes: %u cases, 99BC=%u 996D=%u; registers, flags, stack unchanged apart from donor effects\n",cases,early,normal);
  return 0;
}
