#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "fzero_video.h"
struct SnesHostObservation;
const FzeroVideoSettings *FzeroHostVideoSettings(void);
FzeroViewport FzeroHostViewport(void);
unsigned FzeroHostEffectiveScale(void);
const char *FzeroHostDiagnosticsDirectory(void);
int FzeroHostObservationEnabled(void);
void FzeroHostObserve(const struct SnesHostObservation *observation);
void FzeroHostCaptureMetadata(void);
bool FzeroHostInputs(uint32_t *inputs);
void FzeroHostRasterDone(void);
void FzeroHostPublishField(uint8_t *field);
