#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Fill source-reference patch data from the validated original, before overlays. */
bool FzeroGameplayPreparePatchData(const uint8_t *original, size_t size);
