#pragma once
#include "fzero_video.h"
#include "recomp_launcher.h"
/* Actual race presentation; retained for the next visit to Mods. A different
 * requested detail/smoothing setting must not reuse an old runtime result.
 * effective=0 means native fallback; 1 is a real 1x HD sampling setting. */
void FzeroModsNoteHdScale(unsigned requested, unsigned samples, unsigned effective);
const RecompLauncherCModProvider *FzeroModsProvider(FzeroVideoSettings *settings,
                                                   const char *path, bool bundled_music);

/* Plain per-pack preparation notices shown by the existing Mods catalog. */
void FzeroModsNotePreparation(const char *notice);
/* Recordings installed with the packs changed (after a build). */
void FzeroModsNoteBundledMusic(bool available);
/* Desktop: build the included packs derived from the player's image when a
 * Mods choice needs them (CGP preset, Track Pack Loader), on recomp-ui's
 * preparation worker with its progress view. `build` returns false with the
 * real error; `built` is cheap. Set before FzeroModsProvider. Play still
 * prepares anything not yet built. */
void FzeroModsSetIncludedBuild(bool (*build)(const char *image, char *error, size_t error_size),
                               bool (*built)(void));
