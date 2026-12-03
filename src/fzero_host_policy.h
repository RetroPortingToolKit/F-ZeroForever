#pragma once
#include <stdbool.h>
#include <stdint.h>
bool FzeroHostInputs(uint32_t *inputs);
void FzeroHostRasterDone(void);
void FzeroHostPublishField(uint8_t *field);
