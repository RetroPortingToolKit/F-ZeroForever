/* hd_jobs.c reads the engine setting that ppu.c owns; these tools do not link
 * the PPU. Zero is the engine default. */
#include "snes/ppu_brightness.h"

int g_ppu_brightness_truncate = 0;
