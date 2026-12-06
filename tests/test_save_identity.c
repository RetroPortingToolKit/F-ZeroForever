/* Private original-image inputs; exercises production preparation, never boots. */
#include "fzero_gameplay.h"
#include "fzero_vehicles.h"
#include "fzero_patch_data.h"
#include "content_pack.h"
#include "cpu_state.h"
#include "snes/snes.h"
#include "sha256.h"
#include "rnet_sha256.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t g_ram[0x20000];
Snes *g_snes;
void cpu_select_program(const DispatchEntry *p,unsigned n,const RamRoutineGuard *g,unsigned gn) {(void)p;(void)n;(void)g;(void)gn;}
void interp_bridge_set_scheduler_aot_policy(int policy) {(void)policy;}
bool FzeroDeluxeActive(void) { return true; }
bool FzeroTrackLoaderEnabled(void) { return false; }
bool FzeroMsuApplyConfigured(uint8_t **rom, size_t *size) { (void)rom;(void)size;return true; }
const char *FzeroMsuError(void) { return ""; }
void sha256_compute(const uint8_t *p, size_t n, uint8_t out[32]) { rnet_sha256_compute(p,n,out); }
static uint8_t *read_file(const char *path, size_t *size) {
  FILE *f=fopen(path,"rb"); if(!f)return NULL;
  if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}
  long n=ftell(f); if(n<=0 || fseek(f,0,SEEK_SET)){fclose(f);return NULL;}
  uint8_t *p=malloc((size_t)n);
  if(!p || fread(p,1,(size_t)n,f)!=(size_t)n){free(p);fclose(f);return NULL;}
  fclose(f);*size=(size_t)n;return p;
}
int main(int argc, char **argv) {
  if(argc!=3)return 2;
  size_t stock_size=0,patch_size=0,size=0;
  uint8_t *stock=read_file(argv[1],&stock_size),*patch=read_file(argv[2],&patch_size),*rom=NULL;
  char error[256];
  if(!stock || !patch || !FzeroGameplayPreparePatchData(stock,stock_size))return 3;
  FzeroGameplaySettings s={.enabled=(1u<<FZERO_RULE_LEGEND)|(1u<<FZERO_RULE_MSU),
      .tuning=2,.boost=2,.exhaust=2,.vehicle_packs=7,.stock_rebalance=15};
  FzeroGameplayConfigure(&s,false,false);
  if(!FzeroVehiclesLoad(stock,stock_size,error,sizeof(error)) ||
      !cp_patch_apply(stock,stock_size,patch,patch_size,&rom,&size,error,sizeof(error)) ||
      !FzeroVehiclesPrepare(&rom,&size,error,sizeof(error))) {
    fprintf(stderr,"%s\n",error);return 4;
  }
  char hex[65];cp_hash_format(FzeroGameplaySignature(),hex);puts(hex);
  free(stock);free(patch);free(rom);return 0;
}
