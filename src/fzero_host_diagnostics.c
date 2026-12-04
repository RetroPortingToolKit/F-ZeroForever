/* Adapt shared host observations to the existing game-specific record formats. */
#include "desktop/host_main.h"
#include "desktop/config.h"
#include "host_paths.h"
#include "host_report.h"
#include "snes/ppu.h"
#include "common_rtl.h"
#include "fzero_build.h"
#include "fzero_capture.h"
#include "fzero_host_policy.h"
#include "fzero_runtime.h"
#include "fzero_renderer.h"
#include "fzero_local.h"
#include "fzero_diagnostics.h"
#include <stdlib.h>
#include <string.h>
static FzeroDiagnosticSession session;
static FzeroDiagnosticFrame last;
static int have_session;
static char directory[2048];
const char *FzeroHostDiagnosticsDirectory(void) {
  const char *custom=getenv("FZERO_DIAGNOSTICS_DIR");
  if(custom && *custom)return custom;
  if(!directory[0] && !snesrecomp_exe_dir_path("diagnostics",directory,sizeof(directory)))
    snprintf(directory,sizeof(directory),"diagnostics");
  return directory;
}
int FzeroHostObservationEnabled(void) {return FzeroHostVideoSettings()->diagnostics;}
void FzeroHostCaptureMetadata(void) {
  const char *folder=FzeroCaptureDirectory();
  if(folder && *folder)host_report_set_output_directory(folder);
  if(have_session)FzeroCaptureHost(&session,last.output_width,last.output_height,FzeroHostVideoSettings()->aspect);
}
void FzeroHostObserve(const SnesHostObservation *o) {
  const FzeroVideoSettings *v=FzeroHostVideoSettings();
  if(o->kind==SNES_HOST_SESSION) {
    session=(FzeroDiagnosticSession){.version=SNESRECOMP_BUILD_VERSION,
        .revision=FZERO_SOURCE_REVISION,.framework_revision=FZERO_FRAMEWORK_REVISION,
        .ui_revision=FZERO_UI_REVISION,.build_type=FZERO_BUILD_TYPE,.compiler=FZERO_COMPILER,
        .backend=o->backend,.gpu=o->gpu,.gpu_vendor=o->gpu_vendor,.driver=o->driver,
        .shader=g_config.shader,.shader_loaded=o->shader_loaded,.vsync=o->vsync,.allocated_scale=v->hd_scale,
        .linear_filter=g_config.linear_filtering,.audio_enabled=g_config.enable_audio,
        .rewind_enabled=g_config.rewind_enabled};
    have_session=1;last.output_width=o->width;last.output_height=o->height;
    FzeroHostCaptureMetadata();
    (void)FzeroDiagnosticsStart(v->diagnostics,FzeroHostDiagnosticsDirectory(),&session);
    return;
  }
  if(o->kind==SNES_HOST_EVENT && o->wanted_seconds>=0)return;
  if(o->event)FzeroDiagnosticsEvent(o->event,0);
  if(o->kind==SNES_HOST_PHASE) {
    int phase=-1;
    switch(o->phase) {
      case SNES_HOST_GUEST:phase=FZERO_DIAG_SIMULATION;break;
      case SNES_HOST_RASTER:phase=FZERO_DIAG_PPU;break;
      case SNES_HOST_COMPOSE:phase=FZERO_DIAG_COMPOSITION;break;
      case SNES_HOST_TEXTURE_LOCK:case SNES_HOST_TEXTURE_UNLOCK:phase=FZERO_DIAG_UPLOAD;break;
      case SNES_HOST_ACQUIRE:if(!o->renderer)phase=FZERO_DIAG_UPLOAD;break;
      case SNES_HOST_CLEAR:case SNES_HOST_BLIT:phase=FZERO_DIAG_DRAW;break;
      case SNES_HOST_SWAP:phase=FZERO_DIAG_PRESENT;break;
      case SNES_HOST_PRESENT:
        if(!o->renderer)phase=FZERO_DIAG_PRESENT;
        FzeroDiagnosticsPresented();break;
      case SNES_HOST_WAIT:phase=FZERO_DIAG_WAIT;break;
      default:break;
    }
    if(phase>=0)FzeroDiagnosticsDuration((FzeroDiagnosticStage)phase,o->seconds);
    if(o->hd_gpu)last.hd_gpu=*o->hd_gpu;
  }
  if(o->kind!=SNES_HOST_ITERATION && o->kind!=SNES_HOST_END)return;
  last.simulation=o->frame;last.presentations=o->presentations;last.missed=o->missed_presentations;
  last.settings=*v;last.viewport=FzeroHostViewport();
  last.controller_id=o->controller_id;last.controller_attached=o->controller_attached;
  last.controller_x=o->controller_x;last.controller_y=o->controller_y;last.controller_buttons=o->controller_buttons;
  last.output_width=o->width;last.output_height=o->height;
  last.effective_scale=FzeroHostEffectiveScale();last.source_height=FzeroFrameHeight();
  last.render_workers=FzeroGpuHdGridCount()?FzeroLocalWorkerCount():FzeroRendererWorkerCount();
  last.target_hz=v->fps_enabled?FzeroPresentationHz(v->fps,o->refresh_hz):FZERO_SIMULATION_HZ;
  last.refresh_hz=o->refresh_hz;last.suspended=o->paused;
  last.fullscreen=g_config.fullscreen!=0;
  if(g_ram){last.scene=g_ram[0x54];last.subscene=g_ram[0x55];}
  FzeroDiagnosticsSample(&last,o->kind==SNES_HOST_END);
}
