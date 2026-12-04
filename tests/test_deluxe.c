/* Every refused overlay leaves the original in-memory image unchanged. */
#include "fzero_deluxe.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do {if(!(x)){fprintf(stderr,"%d: %s\n",__LINE__,#x);return 1;}} while(0)
int main(int argc,char **argv) {
  const char *path=getenv("FZERO_TEST_ROM");
  if(!path){puts("BS Deluxe fixture: supply FZERO_TEST_ROM for the original image");return 77;}
  CHECK(argc==2);
  FILE *file=fopen(path,"rb");CHECK(file);
  size_t size=0x80000;uint8_t *rom=malloc(size),*original=malloc(size);CHECK(rom && original);
  CHECK(fread(rom,1,size,file)==size && fgetc(file)==EOF);fclose(file);
  memcpy(original,rom,size);
  CHECK(!FzeroDeluxePrepare(&rom,&size,true,"missing-overlay.ips"));
  CHECK(size==0x80000 && !memcmp(rom,original,size) && !FzeroDeluxeActive());
  CHECK(FzeroDeluxePrepare(&rom,&size,true,argv[1]));
  CHECK(size==0x100000 && FzeroDeluxeActive());free(rom);
  rom=malloc(0x80000);size=0x80000;CHECK(rom);memcpy(rom,original,size);rom[0]^=1;
  CHECK(!FzeroDeluxePrepare(&rom,&size,true,argv[1]));
  CHECK(size==0x80000 && rom[0]==(uint8_t)(original[0]^1) && !FzeroDeluxeActive());
  free(rom);free(original);return 0;
}
